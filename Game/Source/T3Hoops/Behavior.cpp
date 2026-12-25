#include "Scouting.h"
#include "PressureSlow.h"
#include "CourtReport.h"
#include "AIAdvantage.h"
#include "DribbleRead.h"
#include "ShotOpenness.h"

namespace
{
FString Ratio(int Count, int Total)
{
    return Total ? FString::Printf(TEXT("%.4f"), float(Count) / Total) : TEXT("NA");
}
FString Seconds(float Value)
{
    return Value >= 0 ? FString::Printf(TEXT("%.3f"), Value) : TEXT("NA");
}
} // namespace

void FBehavior::Event(const FMatch &M, int I, const TCHAR *Kind, const TCHAR *Why, float Actual,
                      float Limit) const
{
    COURT_REPORT(TEXT("AI EVENT seed=%d live=%.3f id=%d actor=%d kind=%s reason=%s actual=%.4f limit=%.4f"), Seed,
           M.Live, M.Id, I, Kind, Why, Actual, Limit);
}
void FBehavior::Skill(int I, int Id)
{
    if (SkillId[I] == Id)
        return;
    SkillId[I] = Id;
    ++Reachable[I];
}
void FBehavior::Legality(FMatch &M, float Dt)
{
    if (!M.LivePlay() || !M.IsPlayer(M.Owner) || M.LegendaryFrozen())
        return;
    // Logging only: count each exposed plain-dribble window once (FRAME STEAL denominators).
    const bool PlainNow = M.Phase == EPlay::Carry && DribbleRead::PlainOpen(M, M.Owner, 0);
    if (PlainNow)
    {
        const int Frame = M.A[M.Owner].ForwardRig ? 1 : 0;
        if (!PlainWasOpen || M.Owner != PlainOwner)
            ++PlainWindows[Frame];
        PlainOpenS[Frame] += Dt;
    }
    PlainWasOpen = PlainNow;
    PlainOwner = M.Owner;
    if (M.Phase == EPlay::Carry)
    {
        const int D = M.A[M.Owner].Mark;
        if (M.IsPlayer(D) && M.TeamOf(D) != M.Team &&
            ((M.Basics || M.LocalTeams) ? M.Cpu[D] : D != M.Selected))
        {
            GuardLiveS += Dt;
            const int BodyIndex = M.A[M.Owner].ForwardRig ? 1 : 0;
            FrameLiveS[BodyIndex] += Dt;
            const auto& Guard = M.A[D];
            const auto& R = M.DefenseRules;
            const double Range = V2::Distance(Guard.P, M.A[M.Owner].P);
            if (Range > R.EngageM) GuardFarS += Dt;
            else if (Guard.Fuel <= 0) GuardEmptyS += Dt;
            else if (!Guard.Free() && !Guard.Reach) GuardHurtS += Dt;
            else if (Guard.Fuel < R.DrainPerS * R.LockReserveS +
                     (Range > R.EnterM ? R.CloseoutCost : 0.f)) GuardLowS += Dt;
            if (M.IsLockedDown(D))
            {
                GuardLockS += Dt;
                FrameLockS[BodyIndex] += Dt;
                GuardGapIntegral += Dt * V2::Distance(M.A[D].P, M.A[M.Owner].P);
            }
        }
    }
    for (int I : M.Players())
    {
        auto &L = UltLegal[I];
        const bool Attack = M.TeamOf(I) == M.Team;
        if ((M.Data[I].UltimatePoints != 0) != Attack)
        {
            L.Was = false;
            continue;
        }
        L.SideS += Dt;
        auto &P = M.A[I];
        const int Meter = P.Meter;
        P.Meter = FMath::Max(Meter, M.ChargeCost(I, true));
        const V2 Aim = (M.Rim(M.Team) - P.P).GetSafeNormal();
        const bool Legal = M.CanUltimate(I, V2::ZeroVector) || (Attack && M.CanUltimate(I, Aim));
        const FString Why = Legal ? FString() : M.UltimateBlocker(I, V2::ZeroVector);
        P.Meter = Meter;
        if (Legal)
        {
            L.LegalS += Dt;
            L.Windows += !L.Was;
        }
        else
            L.Why.FindOrAdd(Why) += Dt;
        L.Was = Legal;
    }
}

void FBehavior::Fired(int I, float Now)
{
    for (auto &C : Charges)
        if (C.Actor == I && C.Fire < 0)
        {
            // A preceding call can open a counter during this same action pass.
            if (C.FirstLegal < 0) C.FirstLegal = Now;
            C.Fire = Now;
            return;
        }
}
// A clamped motion request is distinct from a live athlete outside the court.
// Sample the actor under the same control rule used by Step and Act.
void FBehavior::CourtSample(const FMatch& M, int I, V2 At, bool Projected)
{
    const bool Pad = (M.Basics || M.LocalTeams) ? !M.Cpu[I] : I == M.Selected;
    const bool Handler = I == M.Owner && (M.Phase == EPlay::Carry || M.Phase == EPlay::Tell);
    auto& Row = Pad ? PadBounds : Handler ? HandlerBounds : OffballBounds;
    const bool Outside = !FMath::IsFinite(At.X) || !FMath::IsFinite(At.Y) || At != M.Bound(At);
    if (!Projected) ++Row.Samples;
    if (!Outside)
    {
        if (!Projected && (FMath::Abs(At.X) == M.T.Length*.5 || FMath::Abs(At.Y) == M.T.Width*.5))
            ++Row.Line;
        return;
    }
    if (Projected) ++Row.Projected;
    else ++Row.Exits;
    COURT_REPORT(TEXT("COURT EDGE seed=%d live=%.4f actor=%d owner=%d phase=%d pad=%d handler=%d projected=%d x=%.6f y=%.6f"),
        Seed,M.Live,I,M.Owner,int(M.Phase),int(Pad),int(Handler),int(Projected),At.X,At.Y);
}

void FBehavior::CheckPosition(const FMatch &M, int I)
{
    double Error = V2::Distance(Expected[I], M.A[I].P);
    MaxError = FMath::Max(MaxError, Error);
    if (Error > M.T.Verification.SnapToleranceM)
    {
        ++Snaps;
        Event(M, I, TEXT("MOVE"), TEXT("unexplained"), Error, M.T.Verification.SnapToleranceM);
        Expected[I] = M.A[I].P;
    }
}
void FBehavior::Drive(const FMatch &M, int I, FCommands C, float Dt)
{
    using namespace HoopsAI;
    auto &P = M.A[I];
    if (M.Phase==EPlay::Carry && I==M.Owner)
    {
        EGuardPressure State;
        PressureSlow(M,I,&State);
        const int Band=int(State);
        PressureSeconds[Band]+=Dt;
        PressureMeters[Band]+=P.Velocity.Size()*Dt;
        // A rimward attempt per defender. Freeze the axis and earned state at
        // entry. A win requires forward travel past the defender, even without contact.
        const V2 Axis=Unit(M.Rim(M.Team)-P.P);
        for (int D:M.Opponents(I))
        {
            auto& Probe=PressureProbe[D];
            const V2 Gap=M.A[D].P-P.P;
            if (Probe.Trip!=M.Id || Probe.Handler!=I || Gap.Size()>M.DefenseRules.EngageM)
                Probe={};
            if (Probe.Trip<0 && Gap.Size()<=PressureRangeM() && (Gap|Axis)>0 &&
                FMath::Abs(Gap^Axis)<=M.DefenseRules.LaneM && (P.Velocity|Axis)>=M.T.DriveSpeed)
            {
                const auto Space=ShotOpenness::Earned(M,D);
                const int Group=Space.Until<=M.Live ? 0 : FCString::Stristr(Space.Source,TEXT("screen")) ? 2 : 1;
                Probe={M.Id,I,P.P,Axis,M.Live+PressureDriveWindow(),Group};
                ++PressureDrives[Group];
            }
            if (Probe.Trip>=0 && Probe.Until>=M.Live && (Gap|Probe.Axis)<0 &&
                ((P.P-Probe.Start)|Probe.Axis)>=M.T.Gap)
            {
                ++PressureWins[Probe.Group];
                Probe.Until=-1;
            }
        }
    }
    else for (auto& Probe:PressureProbe) Probe={};
    if (M.Phase != EPlay::Carry || !P.Free() || C.Pass || C.Special || C.Shoot || C.Ultimate ||
        C.Move.IsNearlyZero())
    {
        DriveMask = 0;
        LastCarrier = -1;
        return;
    }
    const V2 Requested = C.Move * M.Speed(I,C.Turbo);
    auto &Watch = AdvantageAudit;
    // The motor may still be turning, or a rotating helper may force a
    // pass before half a metre. Record the first actual rimward input
    // separately so Scout can distinguish a late decision from a late step.
    if (Watch.Id == M.Id && Watch.Owner == I && M.Live <= Watch.WatchUntil &&
        !Watch.Driving && C.Flick.IsNearlyZero() &&
        (Requested | Unit(M.Rim(M.Team) - P.P)) >= M.T.DriveSpeed)
    {
        Watch.Driving = true;
        COURT_REPORT(TEXT("AI ADV drive id=%d live=%.3f actor=%d"), M.Id, M.Live, I);
    }
    V2 To = P.P + M.Motor(I,P.Velocity, Requested, Dt) * Dt;
    int Mask = 0;
    const auto Guards = M.RivalOrder(I);
    for (int K = 0; K < Guards.Num(); ++K)
    {
        const auto &Q = M.Plans[I].Seen[K];
        if (((Q.P - P.P) | C.Move) <= 0)
            continue;
        Mask |= 1 << K;
        if (LastCarrier != I || !(DriveMask & (1 << K)))
            ++Attempts;
        if (Front(M, Q, P.P, To, Dt))
        {
            ++IntoSet;
            Event(M, I, TEXT("DRIVE"), TEXT("setFront"), Gap(P.P, Q.P), M.T.Gap);
        }
        else if (Q.Plant < M.T.PlantTime && Front(M, M.A[Guards[K]], P.P, To, 0))
            ++LatePlants;
    }
    DriveMask = Mask;
    LastCarrier = I;
}
void FBehavior::Decision(const FMatch &M, int I, FCommands C, float Hold)
{
    using namespace HoopsAI;
    FPlanRead Read(M, I);
    auto Pass = Read.Delivery();
    const bool Protect = ProtectLead(M);
    if (Pass.Mandatory && !Protect)
    {
        if (BreakOwner != I)
        {
            ++Chances;
            const bool Feed = C.Special && Read.D.SkillKit() == "ishani_menon" && Pass.Lob &&
                              Read.Delivery(true).Mandatory;
            if ((C.Pass && C.Lob == Pass.Lob) || Feed)
                InFlight = Pass.Receiver;
            else
            {
                ++Missed;
                Event(M, I, TEXT("BREAK"), TEXT("noOutlet"), Pass.Risk, M.T.Pass.MaxRisk);
            }
        }
        BreakOwner = I;
    }
    else
        BreakOwner = -1;
    if (!C.Shoot && !(C.Special && (Read.D.SkillKit() == "val_kovacs" ||
        Read.D.Id == "dani_reyes" || Read.D.SkillKit() == "sina_taufa" || Read.D.Id == "tala_dizon")))
        return;
    if (C.Shoot && Hold > 0 && Hold < M.T.ReadTime)
        return; // Tap, not a field goal attempt.
    auto L = Read.Look(C, Hold);
    ++Shots;
    const float Left = Deadline(M);
    const bool Early = Left > M.T.Shot.DesperationBelowS;
    const bool VeryLow = L.Points == M.T.Outside && L.Probability < M.T.Shot.LateMinThreeP;
    // An open or open-ish ordinary three is a good decision. Preserve
    // the actual attempt in shot mix even when its shooter has low Range.
    if (L.OpenThree) return;
    if (L.Hopeless)
    {
        // Use the same delayed court as the decision. A nominally open
        // player with a blocked lane or no time to release is no escape.
        float BetterEV = 0;
        int To = -1;
        if (Early && VeryLow && L.Contested)
        {
            const int Need = LastTrip(M) && M.Score[1-M.Team]-M.Score[M.Team] == M.T.Outside
                ? M.T.Outside : M.T.Inside;
            for (bool Signature : {false,true})
            {
                const auto Alt = Read.BestShot(Signature);
                if (Alt.Utility > 0 && !Alt.Hopeless && Alt.Points >= Need &&
                    Alt.Release + M.T.Decision.ReleaseMarginS <= Left)
                    BetterEV = FMath::Max(BetterEV,Alt.EV);
            }
            for (int J : M.Teammates(I))
            {
                if (!M.CanReceive(J) || !M.A[J].Free()) continue;
                const auto Feed = Pass.Receiver == J ? Pass : Read.DeliveryTo(J);
                if (Feed.ExchangeLane && !Feed.Unsafe && !Feed.Risk && Feed.Value >= 0 &&
                    Feed.OpenPoints >= Need && Feed.OpenEV > BetterEV)
                {
                    BetterEV = Feed.OpenEV;
                    To = J;
                }
            }
        }
        const bool Avoidable = Early && VeryLow && L.Contested && BetterEV > L.EV;
        COURT_REPORT(TEXT("AI SHOT_REVIEW id=%d live=%.3f actor=%d clock=%.3f deadline=%.3f p=%.4f ev=%.4f alt=%.4f to=%d contested=%d avoidable=%d"),
            M.Id,M.Live,I,M.Clock,Left,L.Probability,L.EV,BetterEV,To,int(L.Contested),int(Avoidable));
        if (Avoidable)
        {
            ++Hopeless;
            Event(M, I, TEXT("SHOT"), TEXT("hopeless"), L.Probability, M.T.Shot.LateMinThreeP);
        }
        // Do not reclassify an unavoidable low-probability three as
        // an early EV failure. Keep the late EV tally descriptive.
        if (VeryLow && Early && !Avoidable) return;
    }
    if (L.EV < Gate(M, Left))
    {
        const bool BelowEarly = VeryLow ? Early : Left >= M.T.Shot.DesperationBelowS;
        if (BelowEarly)
            ++Low;
        else
            ++Late;
        Event(M, I, TEXT("SHOT"),
              BelowEarly         ? TEXT("belowEV")
              : M.Clock < M.Time ? TEXT("shotClock")
                                 : TEXT("gameClock"),
              L.EV, L.Floor);
    }
}
void FBehavior::FieldGoal(const FMatch &M, bool Goal)
{
    if (Goal && BitePossession == M.Id && BiteTeam == M.Team)
        BitePoints += M.Points;
    if (M.Ultimate)
        return;
    TotalBlocks += M.BlockedAttempt;
    // Dunk launches bypass Shoot() and do not update the contest flag.
    if (M.Phase == EPlay::Shot && M.Contested)
    {
        if (M.BlockedAttempt)
            ++ContestedBlocks;
        else if (Goal)
            ++ContestedMakes;
        else
            ++ContestedMisses;
    }
    const auto &T = M.T;
    int Zone = M.Scoop || M.Phase == EPlay::Dunk || M.Distance <= T.Under ? 0
               : M.Distance <= T.Close                                    ? 1
               : !M.BeyondThree(M.Distance, M.Origin.Y)                                      ? 2
               : M.Distance <= T.Shot.OrdinaryThreeMaxM                   ? 3
                                                                          : 4;
    ++FG[M.Team][Zone][0];
    FG[M.Team][Zone][1] += Goal;
}
void FBehavior::ReportShot(const FMatch &M) const
{
    // Dunks skip the jumper/layup release delegate. Grade the actual
    // launch spot on first observation, never the automatic max make %.
    const auto& Call=M.Audit.Set;
    if (M.Harness && M.TeamSize==3 && M.Phase==EPlay::Dunk && Call.Trip==M.Id && Call.AwayTarget==M.Owner)
    {
        const auto Space=ShotOpenness::Read(M,M.Owner,M.A[M.Owner].P,EFinish::Power);
        COURT_REPORT(TEXT("AI AWAY_DUNK id=%d live=%.3f actor=%d ultimate=%d open=%d contest=%.3f"),
            M.Id,M.Live,M.Owner,int(M.Ultimate),int(Space.Band),Space.Team);
    }
    if (M.Phase == EPlay::Dunk && M.A[M.Owner].SigMove == SigMoves::EMove::Dunk)
    {
        const auto *Track = M.DunkTrack();
        COURT_REPORT(TEXT("AI SIG_DUNK id=%d live=%.3f actor=%d slot=%s clip=%s distanceM=%.3f"),
                     M.Id,M.Live,M.Owner,*M.A[M.Owner].SigId.ToString(),
                     Track ? Track->Clip : TEXT("untracked"),M.Distance);
    }
    const TCHAR *Kind = M.Phase == EPlay::Dunk ?
        (M.A[M.Owner].Finish == EFinish::Power ? TEXT("power") : TEXT("dunk")) :
        M.Scoop ? TEXT("lay") : M.Points == M.T.Outside ? TEXT("three") : TEXT("mid");
    COURT_REPORT(TEXT("AI SHOTMIX id=%d live=%.3f actor=%d kind=%s ultimate=%d distanceM=%.4f contested=%d pct=%.2f"),
                 M.Id, M.Live, M.Owner, Kind, int(M.Ultimate), M.TeamSize == 3 && M.Ultimate ? V2::Distance(M.A[M.Owner].P, M.Goal) : M.Distance,
                 int(M.Phase == EPlay::Shot && M.Contested), M.Phase == EPlay::Shot ? M.ChancePct : M.T.MaxMake);
}

void FBehavior::ReportPass(const FMatch &M) const
{
    const bool Oop = M.Phase == EPlay::Dunk;
    COURT_REPORT(TEXT("TRIO PASS id=%d live=%.3f from=%d to=%d oop=%d jump=%d"), M.Id, M.Live,
                 Oop ? M.Passer : M.Owner, Oop ? M.Owner : M.PassReceiver, int(Oop), int(M.JumpFlight));
    if (Oop || M.LobFlight || M.PoweredPass || !M.IsTeammate(M.Owner, M.PassReceiver)) return;
    const int To = M.PassReceiver;
    const auto &Plan = M.Plans[To];
    const auto &Step = Plan.ArcStep;
    if (Plan.Id != M.Id || Plan.Owner != M.Owner || Step.At < 0 ||
        M.TeamOf(Step.Helper) != 1 - M.Team || M.Live - Step.At > M.T.Pass.OutletWindowS) return;
    // Paired throw: price the pre-step spot and the real goal from the
    // same release frame. The counterfactual never enters the simulation.
    const HoopsAI::FPlanRead Driver(M, M.Owner);
    HoopsAI::FOutletProbe Stay{Step.Helper, Step.Start, true}, Actual{Step.Helper, M.Goal, true};
    Driver.DeliveryTo(To, false, &Stay);
    Driver.DeliveryTo(To, false, &Actual);
    if (FMath::Abs(Stay.HelperM) >= UE_BIG_NUMBER || FMath::Abs(Actual.HelperM) >= UE_BIG_NUMBER) return;
    COURT_REPORT(TEXT("AI KICK_CLEAR id=%d live=%.3f from=%d to=%d helper=%d start=%.3f moveM=%.4f stayM=%.4f actualM=%.4f"),
        M.Id, M.Live, M.Owner, To, Step.Helper, Step.At, V2::Distance(Step.Start, M.A[To].P),
        Stay.HelperM, Actual.HelperM);
}

// Grade real progress on the live court independently of planner intent.
// A continuing stumble or trailing hip is one opportunity, not one per tick.
static void ObserveAdvantage(const FMatch &M, FBehavior::FAdvantageAudit &A)
{
    using namespace HoopsAI;
    const int I = M.Owner;
    const auto &P = M.A[I];
    const double Range = Gap(P.P, M.Rim(M.Team));
    const bool Carry = M.Phase == EPlay::Carry;
    const bool NewTouch = A.Id != M.Id || I != A.Owner;
    const bool Dunk = M.Phase == EPlay::Dunk;
    const bool Oop = Dunk && M.Alley.Valid();
    if (A.Id == M.Id && A.HelpTo >= 0 && M.Live - A.HelpAt <= .4f &&
        ((M.Phase == EPlay::Pass && M.PassReceiver == A.HelpTo) ||
         (Oop && I == A.HelpTo)))
        COURT_REPORT(TEXT("AI ADV kick id=%d live=%.3f from=%d to=%d oop=%d"),
                     M.Id, M.Live, A.Owner, A.HelpTo, int(Oop));
    if (NewTouch || !Carry)
    {
        if (!NewTouch && Dunk && M.Live <= A.WatchUntil)
            COURT_REPORT(TEXT("AI ADV attack id=%d live=%.3f actor=%d"), M.Id, M.Live, I);
        A = {};
        if (!Carry)
            return;
        A.Id = M.Id;
        A.Owner = I;
    }
    const auto Read = Advantage(M, I);
    if (Read.Receiver >= 0)
    {
        A.HelpTo = Read.Receiver;
        A.HelpAt = M.Live;
    }
    const bool Beat = Read.Beaten && A.Lost != Read.Defender && !P.Lay && !P.Committed &&
                      !P.Hold && !P.Throw.Left;
    A.Lost = Read.Beaten ? Read.Defender : -1;
    if (Beat || (NewTouch && M.IsTeammate(I, M.Passer)))
    {
        COURT_REPORT(TEXT("AI ADV start id=%d live=%.3f actor=%d guard=%d from=%d"),
                     M.Id, M.Live, I, Beat ? A.Lost : -1, NewTouch ? M.Passer : -1);
        A.Start = Range;
        A.Driving = false;
        A.WatchUntil = M.Live + .5001f;
    }
    if (M.Live <= A.WatchUntil && (P.Lay || P.Committed ||
        (!P.CrossAge && !P.Extra && A.Start - Range >= .5)))
    {
        COURT_REPORT(TEXT("AI ADV attack id=%d live=%.3f actor=%d"), M.Id, M.Live, I);
        A.WatchUntil = -100;
    }
}

// Harness only. First possession control, first frontcourt control and
// first action are separate edges. A pass in flight has no dribbler.
static void ObserveBringUp(const FMatch &M, const FCourtSample *Last, FBehavior::FBringUpAudit &B)
{
    using namespace HoopsAI;
    if (B.Trip != M.Id)
    {
        if (M.Phase != EPlay::Carry) return;
        B = {};
        B.Trip = M.Id;
        // Restart clears the sample history on an inbound. Gain stamps
        // Transition only for a live change of side. The first observation
        // may be a tick after control and cannot rely on float equality.
        B.Inbound = M.Transition < 0;
        B.Start = M.Live;
        COURT_REPORT(TEXT("TRIO START id=%d live=%.3f inbound=%d clock=%.3f"), M.Id, M.Live,
            int(B.Inbound), M.Clock);
    }
    if (B.Done) return;
    if (B.Cross < 0)
    {
        if (Last && Last->Id == M.Id && Last->Phase == EPlay::Carry && M.IsPlayer(Last->Owner))
        {
            const float Dt = M.Live - Last->At;
            B.CarryS += Dt;
            B.PathM += Last->Player[Last->Owner].Velocity.Size() * Dt;
        }
        if (M.Phase != EPlay::Carry || (M.A[M.Owner].P | M.Rim(M.Team)) < 0) return;
        B.Cross = M.Live;
        COURT_REPORT(TEXT("TRIO CROSS id=%d live=%.3f elapsed=%.3f mps=%.3f"), M.Id, M.Live,
            B.Cross - B.Start, B.CarryS > 0 ? B.PathM / B.CarryS : -1.);
    }
    const TCHAR *Kind = nullptr;
    float At = M.Live;
    if (M.Phase == EPlay::Pass) Kind = TEXT("pass");
    else if (M.Phase == EPlay::Shot || M.Phase == EPlay::Dunk) Kind = TEXT("shot");
    else if (M.Phase == EPlay::Tell) Kind = TEXT("tell");
    else if (M.Phase == EPlay::Carry)
    {
        for (int J : M.Teammates(M.Owner))
        {
            const auto &Use = M.Audit.Picks[J];
            if (Use.Active(M.Id) && !Use.Reported && Use.Ball == M.Owner) Kind = TEXT("screen");
        }
        const auto &H = M.A[M.Owner];
        const V2 In = M.Rim(M.Team) - H.P;
        if (In.Size() > M.T.Partner.SetRangeM || (H.Velocity | Unit(In)) < M.T.DriveSpeed)
            B.Drive = -1;
        else if (B.Drive < 0) B.Drive = M.Live;
        else if (M.Live - B.Drive >= .15f) { Kind = TEXT("drive"); At = B.Drive; }
    }
    if (M.Phase != EPlay::Carry) B.Drive = -1;
    if (!Kind) return;
    B.Done = true;
    COURT_REPORT(TEXT("TRIO FIRST id=%d live=%.3f kind=%s elapsed=%.3f afterCross=%.3f"),
        M.Id, At, Kind, At - B.Start, At - B.Cross);
}

void FBehavior::ObserveDribble(const FMatch &M)
{
    ObserveAdvantage(M, AdvantageAudit);
    using namespace HoopsAI;
    if (M.TeamSize == 3)
    {
        const auto *Last = M.Samples.IsEmpty() ? nullptr : &M.Samples.Last();
        ObserveBringUp(M, Last, BringUpAudit);
        const bool NewPlay = !Last || Last->Id != M.Id || Last->Phase != M.Phase || Last->Owner != M.Owner;
        if (NewPlay && M.Phase == EPlay::Dunk && M.Alley.Valid())
            ReportPass(M);
        if (NewPlay && M.Phase == EPlay::Carry)
            COURT_REPORT(TEXT("TRIO CONTROL id=%d live=%.3f actor=%d from=%d"), M.Id, M.Live, M.Owner, M.Passer);
    }
    // Count only live on-ball pressure. Break the sequence on a pass,
    // a mark change or lost position. No audit state influences decisions.
    const int BallOwner = M.Owner;
    const int Guard = M.Phase == EPlay::Carry ? M.A[BallOwner].Mark : -1;
    if (Guard < 0 || !M.IsLockedDown(Guard))
    {
        PressureGuard = -1;
        GuardClip = NAME_None;
        LastDrive = -1;
    }
    else
    {
        const auto &Ball = M.A[BallOwner];
        const V2 In = Unit(M.Rim(M.Team) - Ball.P);
        const auto Offset = M.A[Guard].P - Ball.P;
        const double Wing = FMath::Abs(Ball.P.Y);
        if (PressureId != M.Id || PressureGuard != Guard || PressureOwner != BallOwner)
        {
            PressureId = M.Id;
            PressureGuard = Guard;
            PressureOwner = BallOwner;
            StartWing = Wing;
            LastDrive = -1;
            GuardClip = NAME_None;
        }
        const FName Clip = M.DefenseClip(Guard);
        if (Clip != GuardClip)
        {
            GuardClip = Clip;
            COURT_REPORT(TEXT("AI PRESS id=%d live=%.3f h=%d d=%d gap=%.2f wing=%.2f clip=%s"),
                         M.Id, M.Live, BallOwner, Guard, Offset.Size(), Wing, *Clip.ToString());
        }
        const bool Front = (Offset | In) > 0 && FMath::Abs(Offset ^ In) <= M.DefenseRules.LaneM;
        if (Front && LastSideline != M.Id && Wing >= M.T.Width * .5 - M.T.HandRange &&
            Wing - StartWing >= M.T.Gap && FMath::Abs(M.A[Guard].P.Y) < Wing)
        {
            ++Sidelines;
            LastSideline = M.Id;
        }
        if (Front && (Ball.Velocity | In) >= M.T.DriveSpeed)
            LastDrive = M.Live;
        else if (LastDrive >= 0 && M.Live - LastDrive <= M.T.Decision.MinHoldS &&
                 M.ContainingDefender(BallOwner) == Guard && !Ball.Hold && !Ball.Lay &&
                 (Ball.Velocity | In) <= M.DefenseRules.MotionMps)
        {
            ++DrivesStopped;
            LastDrive = -1;
        }
    }
    const bool Flight = M.Phase == EPlay::Dunk || M.Phase == EPlay::Shot;
    if (Flight && !ShotInFlight && !(M.TeamSize == 3 && M.Ultimate))
        ReportShot(M);
    ShotInFlight = Flight;
    if (Moving >= 0)
    {
        const auto &H = M.A[Moving];
        // The recovery, not the bounce, decides whether this move lost possession.
        if (M.Phase==EPlay::Loose && !M.LooseMove.IsNone() && M.Last==Moving) return;
        MoveLosses += H.Turnovers > BeforeMove;
        if (M.Owner == Moving && M.Phase == EPlay::Carry &&
            ((H.CrossAge && H.LastCross == MoveStart) || H.Extra || (H.Lay && MovingLay)))
            return;
        Moving = -1;
    }
    if (M.Phase != EPlay::Carry)
        return;
    const int I = M.Owner;
    const auto &P = M.A[I];
    // Audit legal, unguarded launch opportunities once per ball handler and possession.
    FCommands Run;
    Run.Move = Unit(M.Rim(M.Team) - P.P);
    Run.Turbo = Run.Shoot = true;
    if (BreakId[I] != M.Id && M.A[I].Free() && M.CanPowerDunk(I, Run) && M.Open(I) &&
        Gap(P.P, M.Rim(M.Team)) < Gap(M.A[ClosestRival(M, I, M.Rim(M.Team))].P, M.Rim(M.Team)))
    {
        BreakId[I] = M.Id;
        COURT_REPORT(TEXT("AI BREAKAWAY id=%d actor=%d live=%.3f"), M.Id, I, M.Live);
    }
    if (LastControl != M.Id)
    {
        ++Possessions;
        LastControl = M.Id;
    }
    const auto &D = M.Data[I];
    auto &Band = SpinBands[D.Handle < M.T.Drive.MoveMinHandle ? 0 : D.Handle < M.T.Drive.EliteHandle ? 1 : 2];
    if (Band.LastId != M.Id)
    {
        Band.LastId = M.Id;
        ++Band.Possessions;
    }
    if (TouchId[I] != M.Id)
    {
        TouchId[I] = M.Id;
        COURT_REPORT(TEXT("AI TOUCH seed=%d id=%d actor=%d handle=%d"), Seed, M.Id, I, M.Data[I].Handle);
    }
    if (LastHalfCourt != M.Id && !Transition(M) && (P.P.X * M.Rim(M.Team).X >= 0))
    {
        COURT_REPORT(TEXT("AI SETTLED seed=%d id=%d"), Seed, M.Id);
        ++HalfCourt;
        LastHalfCourt = M.Id;
        if (HandlerId == M.Id)
        {
            ++HalfCourtHandlers;
            FullPossessionMoves += HandlerMoves;
        }
    }
    const bool Handler = D.Handle >= M.T.Drive.ChainHandle && D.ReplacesMove != "Crossover:StepBack";
    if (Handler && HandlerId != M.Id)
    {
        HandlerId = M.Id;
        HandlerMoves = 0;
        HalfCourtHandlers += LastHalfCourt == M.Id;
    }
    const bool Skilled = LastHalfCourt == M.Id && Handler;
    if (Skilled && SkilledId != M.Id)
    {
        SkilledId = M.Id;
        ++SkilledPoss;
    }
    if (!P.CrossAge && (!P.Lay || P.Finish != EFinish::Lay))
        return;
    // During a planted link the visible clip is the transition. Gameplay
    // has already committed to the destination and its fumble window.
    const FName Clip = P.MoveClip;
    const FString Name = Clip.ToString();
    if (Clip == "OB_Euro_Step")
        ++Euros;
    else if (Name.StartsWith(TEXT("OB_Hesitation")))
        ++Hesitations;
    else if (P.CrossAge && Name.StartsWith(TEXT("OB_Spin_")))
        ++Band.Spins;
    else if (P.CrossAge && !Name.StartsWith(TEXT("OB_Step_Back")))
        ++Crossovers;
    else if (!P.CrossAge)
        return;
    Moving = I;
    MoveStart = P.LastCross;
    MovingLay = P.Lay > 0;
    BeforeMove = P.Turnovers;
    SkilledMoves += Skilled;
    HandlerMoves += Handler;
    FullPossessionMoves += Skilled;
    COURT_REPORT(TEXT("AI DRIBBLE seed=%d id=%d live=%.3f actor=%d handle=%d clip=%s"),
                 Seed, M.Id, M.Live, I, M.Data[I].Handle, *Name);
}

void FBehavior::ReportCourt() const
{
    COURT_REPORT(TEXT("AI COURT seed=%d handlerSamples=%d offballSamples=%d handlerExits=%d offballExits=%d padSamples=%d padExits=%d handlerProjected=%d offballProjected=%d padProjected=%d"),
        Seed,HandlerBounds.Samples,OffballBounds.Samples,HandlerBounds.Exits,OffballBounds.Exits,
        PadBounds.Samples,PadBounds.Exits,HandlerBounds.Projected,OffballBounds.Projected,PadBounds.Projected);
    COURT_REPORT(TEXT("AI COURT_LINE seed=%d handler=%d offball=%d pad=%d"),
        Seed,HandlerBounds.Line,OffballBounds.Line,PadBounds.Line);
}

bool FBehavior::Summary(const FMatch &M) const
{
    const auto &V = M.T.Verification;
    for (int I : M.Players())
        COURT_REPORT(TEXT("AI RISK actor=%d handle=%d range=%d power=%d finish=%d losses=%d chains=%d"),
                     I, M.Data[I].Handle, M.Data[I].Range, M.Data[I].Power, M.Data[I].Finish,
                     M.A[I].SelfLosses, M.A[I].CurtainChains);
    const TCHAR *Bands[] = {TEXT("low"), TEXT("mid"), TEXT("elite")};
    for (int Index = 0; Index < UE_ARRAY_COUNT(SpinBands); ++Index)
    {
        const auto &Band = SpinBands[Index];
        COURT_REPORT(TEXT("AI SPIN seed=%d band=%s possessions=%d spins=%d rate=%s"),
                     Seed, Bands[Index], Band.Possessions, Band.Spins, *Ratio(Band.Spins, Band.Possessions));
    }
    COURT_REPORT(TEXT("AI LOCKFRAME seed=%d guardLive=%.4f guardLocked=%.4f forwardLive=%.4f forwardLocked=%.4f"),
                 Seed, FrameLiveS[0], FrameLockS[0], FrameLiveS[1], FrameLockS[1]);
    COURT_REPORT(TEXT("AI PLAINWIN seed=%d guardWindows=%d guardOpen=%.4f forwardWindows=%d forwardOpen=%.4f"),
                 Seed, PlainWindows[0], PlainOpenS[0], PlainWindows[1], PlainOpenS[1]);
    COURT_REPORT(TEXT("AI LOCKPOOL seed=%d far=%.3f empty=%.3f busy=%.3f low=%.3f"),
                 Seed, GuardFarS, GuardEmptyS, GuardHurtS, GuardLowS);
    ReportCourt();
    const TCHAR* PressureNames[]={TEXT("free"),TEXT("single"),TEXT("lock"),TEXT("double")};
    for (int K=0;K<4;++K)
        COURT_REPORT(TEXT("AI PRESSURE seed=%d state=%s seconds=%.4f meters=%.4f"),
            Seed,PressureNames[K],PressureSeconds[K],PressureMeters[K]);
    COURT_REPORT(TEXT("AI PRESSURE_DRIVE seed=%d normal=%d normalWins=%d bite=%d biteWins=%d screen=%d screenWins=%d"),
        Seed,PressureDrives[0],PressureWins[0],PressureDrives[1],PressureWins[1],PressureDrives[2],PressureWins[2]);
    COURT_REPORT(TEXT("AI LOCKTIME seed=%d live=%.4f locked=%.4f meanGap=%.4f"),
                 Seed, GuardLiveS, GuardLockS, GuardLockS > 0 ? GuardGapIntegral / GuardLockS : 0.);
    COURT_REPORT(TEXT("AI PRESSURE seed=%d sideline=%d stopped=%d possessions=%d points=%d"),
                 Seed, Sidelines, DrivesStopped, Possessions, M.Score[0] + M.Score[1]);
    COURT_REPORT(TEXT("AI HANDLER seed=%d possessions=%d moves=%d"), Seed, HalfCourtHandlers, FullPossessionMoves);
    COURT_REPORT(TEXT("AI SKILLED seed=%d possessions=%d moves=%d"), Seed, SkilledPoss, SkilledMoves);
    COURT_REPORT(TEXT("AI HANDLES seed=%d possessions=%d half=%d crosses=%d hesitation=%d euro=%d losses=%d points=%d"),
                 Seed, Possessions, HalfCourt, Crossovers, Hesitations, Euros, MoveLosses, M.Score[0] + M.Score[1]);
    COURT_REPORT(TEXT("AI PUMPS seed=%d home=%d away=%d bites=%d points=%d"),
                 Seed, Fakes[0], Fakes[1], Bites, BitePoints);
    COURT_REPORT(TEXT("AI POSTERS total=%d humanTeam=%d"), M.Posters, M.Human);
    COURT_REPORT(TEXT("AI DRIVE attempts=%d intoSet=%d baits=%d latePlants=%d"), Attempts,
           IntoSet, Baits, LatePlants);
    COURT_REPORT(TEXT("AI SHOT decisions=%d belowEV=%d lateBelowEV=%d hopeless3=%d automatic=%d"),
           Shots, Low, Late, Hopeless, Automatic);
    COURT_REPORT(TEXT("AI CONTEST makes=%d misses=%d blocks=%d allBlocks=%d"),
                 ContestedMakes, ContestedMisses, ContestedBlocks, TotalBlocks);
    COURT_REPORT(TEXT("AI BREAK chances=%d made=%d failed=%d missed=%d unsafe=%d completion=%s"),
           Chances, Made, Failed, Missed, Unsafe, *Ratio(Made, Chances));
    COURT_REPORT(TEXT("AI MOVE liveSteps=%d snaps=%d maxErrorM=%.7f"), LiveSteps, Snaps,
           MaxError);
    COURT_REPORT(TEXT("AI FALL count=%d suppressed=%d violations=%d guard=%.2f"),M.Falls,M.Guarded,M.Violations,M.Grace);
    int Skills = 0, Possible = 0, Ult[2]{};
    FUltimateAudit Gate;
    // The final accepted team spend closes simultaneous competing charges.
    // Keep their fills visible, along with any earlier missed opportunities.
    auto RetiredAt = [&](const FCharge &C)
    {
        float At = -1;
        if (M.TeamSize == 3 && M.EarnedSpecials() && C.Fire < 0 && !M.TeamUsesLeft(C.Actor, true))
            for (const auto &Other : Charges)
                if (M.IsTeammate(C.Actor, Other.Actor) && Other.Fire >= C.Full)
                    At = FMath::Max(At, Other.Fire);
        return C.FirstSafe >= 0 && C.FirstSafe < At ? -1.f : At;
    };
    for (int I : M.Players())
    {
        int Spent = 0, Filled = 0, Eligible = 0, Unused = 0;
        for (const auto &C : Charges)
            if (C.Actor == I)
            {
                ++Filled;
                if (RetiredAt(C) >= 0) continue;
                Eligible += C.Eligible();
                Unused += C.UnusedSafe();
                if (C.Fire >= 0)
                    Spent += M.Data[I].UltimateCost;
            }
        COURT_REPORT(TEXT("AI OPPORTUNITY actor=%d fills=%d neverFilled=%d eligible=%d unused=%d"),
                     I, Filled, int(!Filled), Eligible, Unused);
        COURT_REPORT(TEXT("AI METER actor=%d earned=%d spent=%d bank=%d"), I,
                     M.A[I].Meter + Spent - int(M.T.Ability.MeterStart), Spent, M.A[I].Meter);
        COURT_REPORT(TEXT("AI ATHLETE id=%s fired=%d actor=%d"), *M.Data[I].Id.ToString(),
                     M.Data[I].UltimateCost ? Spent / M.Data[I].UltimateCost : 0, I);
        Skills += Used[I];
        Possible += Reachable[I];
        COURT_REPORT(TEXT("AI SKILL actor=%d possessions=%d reachable=%d used=%d skipped=%d rate=%s "
                          "busy=%d fuel=%d role=%d feed=%d setup=%d decision=%d"), I, M.Id,
               Reachable[I], Used[I], Reachable[I] - Used[I], *Ratio(Used[I], Reachable[I]),
               SkillReads[I][0], SkillReads[I][1], SkillReads[I][2], SkillReads[I][3], SkillReads[I][4], SkillReads[I][5]);
    }
    TArray<float> Response, Setup, Total;
    int NoWindow = 0, Unobserved = 0;
    for (auto &C : Charges)
    {
        COURT_REPORT(TEXT("AI AVAIL seed=%d hero=%s full=%.3f wait=%s fired=%d"),
            Seed,*M.Data[C.Actor].Id.ToString(),C.Full,*Seconds(C.FirstLegal-C.Full),int(C.Fire>=0));
        const float Retired = RetiredAt(C);
        if (Retired < 0)
        {
            if (C.Fire < 0 || C.FirstSafe >= 0)
                Setup.Add(C.Setup(M.Live));
            NoWindow += C.FirstSafe < 0 && C.Fire < 0;
            Gate.Count(C);
        }
        if (C.Fire >= 0)
        {
            Total.Add(C.Fire - C.Full);
            if (C.Response() >= 0)
                Response.Add(C.Response());
            else
                ++Unobserved;
            ++Ult[M.TeamOf(C.Actor)];
        }
        if(C.Fire<0 && Retired<0)
        {
            const auto& D=M.Data[C.Actor];
            COURT_REPORT(TEXT("AI UNUSED id=%s reason=%s held=%.3f actor=%d possession=%d owner=%d distanceM=%s catchAgeS=%s"),
                         *D.Id.ToString(), C.Missing, M.Live - C.Full, C.Actor, C.Possession, C.Handler,
                         *Seconds(C.Range), *Seconds(C.CatchAge));
        }
        const FString Tail = M.TeamSize == 3 ? FString::Printf(TEXT(" retiredAt=%s"), *Seconds(Retired)) : FString();
        COURT_REPORT(TEXT("AI ULT actor=%d fullAt=%.3f fireAt=%s fullToFireS=%s heldS=%.3f skippedWindows=%d bank=%d "
                          "offRoleReads=%d lockedReads=%d feedReads=%d triggerReads=%d legalReads=%d "
                          "firstSafeAt=%s setupS=%s windowToFireS=%s%s"),
            C.Actor, C.Full, *Seconds(C.Fire), *Seconds(C.Fire - C.Full),
            (C.Fire >= 0 ? C.Fire : Retired >= 0 ? Retired : M.Live) - C.Full, Retired >= 0 ? 0 : C.Skips, M.A[C.Actor].Meter,
            C.OffRole, C.Locked, C.Feed, C.Trigger, C.Legal, *Seconds(C.FirstSafe),
            *Seconds(Retired >= 0 || (C.Fire >= 0 && C.FirstSafe < 0) ? -1.f : C.Setup(M.Live)), *Seconds(C.Response()), *Tail);
    }
    auto Middle = [](TArray<float> &Values)
    {
        Values.Sort();
        const int N = Values.Num();
        return N ? (Values[(N - 1) / 2] + Values[N / 2]) * .5f : -1.f;
    };
    const float Median = Middle(Response), SetupMedian = Middle(Setup), TotalMedian = Middle(Total);
    for (int I : M.Players())
    {
        const auto &L = UltLegal[I];
        TArray<TPair<FString, float>> Top;
        for (const auto &W : L.Why)
            Top.Add({W.Key, W.Value});
        Top.Sort([](const auto &X, const auto &Y) { return X.Value > Y.Value; });
        FString Reasons;
        for (int N = 0; N < FMath::Min(3, Top.Num()); ++N)
            Reasons += FString::Printf(TEXT("%s%s:%.0f%%"), N ? TEXT(",") : TEXT(""), *Top[N].Key.Replace(TEXT(" "), TEXT("_")),
                                       100.f * Top[N].Value / FMath::Max(L.SideS - L.LegalS, 1e-3f));
        COURT_REPORT(TEXT("AI ULTLEGAL id=%s ult=%s side=%s sideS=%.1f legalS=%.1f legalPct=%.1f windows=%d windowsPerMin=%.2f blockers=%s"),
                     *M.Data[I].Id.ToString(), *M.Data[I].UltimateName.Replace(TEXT(" "), TEXT("_")),
                     M.Data[I].UltimatePoints ? TEXT("offense") : TEXT("defense"), L.SideS, L.LegalS,
                     L.SideS > 0 ? 100.f * L.LegalS / L.SideS : 0.f, L.Windows, L.SideS > 0 ? 60.f * L.Windows / L.SideS : 0.f,
                     Reasons.IsEmpty() ? TEXT("-") : *Reasons);
    }
    COURT_REPORT(TEXT("AI WINDOWS noWindow=%d unusedSafe=%d unobserved=%d setupTargetS=%.3f overSoftTarget=%d"),
                 NoWindow, Gate.Unused, Unobserved, V.SoftMedianSetupS, int(SetupMedian > V.SoftMedianSetupS));
    // Keep the retired raw quota as a shadow comparison on identical games.
    COURT_REPORT(TEXT("AI ULTGATE eligible=%d served=%d skipped=%d legacyQuotaMiss=%d"),
                 Gate.Served + Gate.Unused, Gate.Served, Gate.Skips, int(FMath::Min(Ult[0], Ult[1]) < V.MinUltPerTeam));
    const TCHAR *Zones[] = {TEXT("rim"), TEXT("short"), TEXT("mid"), TEXT("arc"), TEXT("deep")};
    for (int Side : {0, 1})
        for (int Z = 0; Z < 5; ++Z)
        {
            auto &Row = FG[Side][Z];
            COURT_REPORT(TEXT("AI FG team=%d zone=%s makes=%d attempts=%d fg=%s"), Side, Zones[Z],
                   Row[1], Row[0], *Ratio(Row[1], Row[0]));
        }
    if (M.TeamSize == 3)
        COURT_REPORT(TEXT("TRIO COVERAGE seed=%d mask=%d possessionS=%.2f boardS=%.2f earned=%d"),
                     Seed, Coverage, M.T.Possession, M.T.SecondChance, int(M.EarnedSpecials()));
    int Margin = FMath::Abs(M.Score[0] - M.Score[1]);
    FString Reasons;
    if(M.Violations) Reasons+=TEXT("knockdown,");
    if (M.OT || M.Phase != EPlay::Final || FMath::Abs(M.Live - V.LengthS) > V.LiveToleranceS)
        Reasons += TEXT("time,");
    if (!Shots || !LiveSteps || Coverage != (1 << M.PlayerCount()) - 1 || Skills > Possible)
        Reasons += TEXT("coverage,");
    if (IntoSet > V.MaxSetDrives)
        Reasons += TEXT("drive,");
    if (Low > V.MaxLowEV || Hopeless > V.MaxHopelessThrees)
        Reasons += TEXT("shot,");
    if (Chances != Made + Failed + Missed || Missed > V.MaxMissedBreaks ||
        Made < Chances * V.MinBreakCompletion)
        Reasons += TEXT("outlet,");
    if (Snaps > V.MaxSnaps)
        Reasons += TEXT("snap,");
    // The former RB action has no legal opportunities in a retired format.
    // Still fail if the planner reports one or spends a retired skill.
    if (M.RBSkills ? Skills < Possible * V.MinSkillRate : (Skills != 0 || Possible != 0))
        Reasons += TEXT("skills,");
    if (Gate.Fails(V.MaxSkippedUltWindows))
        Reasons += TEXT("ultimate,");
    if (FMath::Min(M.Score[0], M.Score[1]) < V.MinTeamPoints || Margin > V.MaxMargin)
        COURT_REPORT(TEXT("AI INFO seed=%d score=%d-%d margin=%d minTeamPoints=%d maxMargin=%d"),
                     Seed, M.Score[0], M.Score[1], Margin, int(V.MinTeamPoints), int(V.MaxMargin));
    if (Median > V.TargetMedianWindowToFireS)
    {
        Reasons += TEXT("median,");
        Event(M, M.Owner, TEXT("ULT"), TEXT("windowToFire"), Median, V.TargetMedianWindowToFireS);
    }
    COURT_REPORT(TEXT("AI MATCH seed=%d live=%.3f games=1 score=%d-%d margin=%d skillRate=%s ultA=%d ultB=%d "
                "medianFullToFireS=%s medianSetupS=%s medianWindowToFireS=%s noWindow=%d snaps=%d result=%s reasons=%s"),
           Seed, M.Live, M.Score[0], M.Score[1], Margin, *Ratio(Skills, Possible), Ult[0], Ult[1],
           *Seconds(TotalMedian), *Seconds(SetupMedian), *Seconds(Median), NoWindow, Snaps, Reasons.IsEmpty() ? TEXT("PASS") : TEXT("FAIL"),
           Reasons.IsEmpty() ? TEXT("none") : *Reasons);
    return Reasons.IsEmpty();
}
