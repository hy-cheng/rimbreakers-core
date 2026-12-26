#include "AITendencies.h"
#include "AITravel.h"
#include "PostEntry.h"
#include "TrioPlay.h"
#include "PassBoundary.h"
#include "AIScreens.h"
#include "AIPower.h"
#include "AIAdvantage.h"
#include "AIHandle.h"
#include "AIShotTiming.h"
#include "AIDriveKick.h"
#include "DriveRead.h"
#include "TrioSkills.h"
#include "SetBook.h"
#include "DribbleRead.h"
#include "CourtReport.h"
#include "ShotOpenness.h"

namespace HoopsAI
{
bool Tired(const FMatch &M, int J)
{
    // Hot covers fuel, not the reduced elevation and longer landing.
    return M.HeavyLegs(J) > 0 || (!M.A[J].Hot && M.A[J].Fuel < M.T.Decision.SprintReserve);
}

FLane FPlanRead::Lane(int Index, bool FirstStep) const
{
    FLane L;
    auto &B = T.Drive;
    auto &R = T.Decision;
    int Pick = M.Teammates(I)[0];
    for (int J : M.Teammates(I))
        if (M.A[J].Route == ERoute::Set)
            Pick = J;
    auto &Partner = M.A[Pick];
    V2 Dir = Unit(Hoop - P.P);
    if (B.AnglesDeg.IsValidIndex(Index))
        Dir = Dir.GetRotated(B.AnglesDeg[Index]);
    else if (Partner.Route == ERoute::Set && Index >= B.AnglesDeg.Num())
        Dir = Unit(Partner.P - P.P + Across(Dir) * T.Gap * (Index % 2 ? 1 : -1));
    else
        return L;
    // After beating the point guard, steer the next stride. Projecting
    // all the way to rest can reject a clean first step because another
    // defender may reach the lane after the next help read.
    if (FirstStep)
    {
        const double Notice=R.PerceptionS+1./R.Hz;
        const bool Sprint=M.CanSprint(I);
        const double Speed=M.Speed(I,Sprint);
        const double Carry=AdvanceM(M,I,P.Velocity|Dir,Speed,Notice,Sprint);
        // This is a through point. Reserve room for the next read even
        // when turning from a standstill, without assuming instant speed.
        const double Room=FMath::Max(Carry,Speed/R.Hz)+M.StopDistance(I,Speed);
        const V2 At=M.Bound(P.P+Dir*FMath::Min(Gap(P.P,Hoop),Room));
        if (Gap(At, P.P) > R.ArrivalM)
        {
            L.Index = Index;
            L.Target = At;
            L.Sprint = true;
        }
        return L;
    }
    auto Self = P;
    const auto Guards = M.RivalOrder(I);
    FHooper Rival[3];
    for (int K = 0; K < Guards.Num(); ++K)
        Rival[K] = M.A[Guards[K]];
    float Range = Gap(P.P, Hoop);
    bool Break = Transition(M);
    for (int J : Guards)
        Break &= Gap(P.P, M.A[J].P) > T.Pass.OpenM;
    float Reserve = Break ? 0 : M.Ready(I) ? M.SignatureTurboCost(I) : R.SprintReserve;
    const float RimFuel = RimReserve(M, I);
    Reserve = FMath::Max(Reserve, RimBank(M, I));
    if (M.Open(I) && (Dir | (Hoop - P.P)) > 0 && P.Fuel >= T.DunkCost)
        Reserve = FMath::Max(Reserve, T.DunkCost);
    L.Sprint = Range > R.SprintBeyondM && (P.Hot || P.Fuel > Reserve + T.SprintCost * R.RolloutS);
    float Time = 0, GapMin = B.FullSpaceM, Guard = 0, Travel = 0;
    const bool TowardRim=(Dir|Unit(Hoop-P.P))>T.Cone && LineGap(Hoop,P.P,P.P+Dir*Range)<T.DunkRadius;
    while (Time < R.RolloutS || !Self.Velocity.IsNearlyZero())
    {
        bool Brake = Time >= R.RolloutS;
        float Dt = 1 / T.Verification.SimulationHz;
        M.Turn(Self,Self.P+Dir,Dt,I);
        const bool Sprint=!Brake && L.Sprint && M.RunReady(Self,Dir,Self.Velocity);
        const V2 Wish=Brake ? V2::ZeroVector : M.FootSpeed(Self.Face,Dir*M.Speed(I,Sprint),I);
        Self.Velocity=M.Motor(I,Self.Velocity,Wish,Dt,Sprint);
        auto Next = Self.P + Self.Velocity * Dt;
        Travel += Gap(Next, Self.P);
        if ((FMath::Abs(Next.X) > T.Length * .5 - B.BoundaryBufferM && Next.X * Self.Velocity.X > 0) ||
            (FMath::Abs(Next.Y) > T.Width * .5 - B.BoundaryBufferM && Next.Y * Self.Velocity.Y > 0))
            return {};
        for (int K = 0; K < Guards.Num(); ++K)
        {
            int J = Guards[K];
            auto &Q = Rival[K];
            V2 Start = Q.P;
            if (Front(M, Q, Self.P, Next, Dt))
                return {};
            Project(M, J, Q, Dt);
            if (Q.Air)
                continue;
            double G = LineGap({}, Self.P - Start, Next - Q.P);
            if (G < T.Gap && Gap(Next, Q.P) < Gap(Self.P, Start) && ((Q.P - Self.P) | Dir) > 0)
                return {};
            if (G < GapMin)
            {
                GapMin = G;
                Guard = M.Data[J].Steal;
            }
            if (Partner.Route == ERoute::Set && LineGap(Partner.P, Q.P, Next) < T.Gap &&
                Gap(Partner.P, Next) < T.Separate)
                L.Screen = true;
        }
        Self.P = Next;
        Time += Dt;
        // A live rim attack needs a legal takeoff, not a parking space
        // behind the backboard. Continue to sweep every step up to it.
        if (TowardRim && Gap(Self.P,Hoop)<=T.DunkRadius && (Self.Velocity|(Hoop-Self.P))>0)
            break;
    }
    float End = Gap(Self.P, Hoop);
    bool Enable =
        M.Ready(I) && ((D.SkillKit() == "val_kovacs" && End <= D.SignatureValue && Range > D.SignatureValue) ||
                       (D.Id == "dani_reyes" && End >= T.CometMin && End <= T.CometMax));
    if (M.Ready(I) && D.Id == "camille_laurent" && End > T.Arc && End < T.Shot.OrdinaryThreeMaxM &&
        GapMin >= T.Pass.OpenM)
        Enable = true;
    if (M.CanAfford(I,true) && D.UltimatePoints && End <= D.UltimateMaxM &&
        End >= D.UltimateMinM && FMath::Abs(Self.P.Y) >= D.UltimateMinLateralM)
        Enable = true;
    bool Finish = End < T.DunkRadius && P.Fuel >= T.DunkCost && GapMin >= T.OpenGap &&
                  T.Inside >= Gate(M, Deadline(M));
    int Nearest = 0;
    for (int K = 0; K < Guards.Num(); ++K)
    {
        Finish &= Gap(Rival[K].P, Hoop) > T.OpenGap;
        if (Gap(Rival[K].P, Hoop) <= Gap(Rival[Nearest].P, Hoop))
            Nearest = K;
    }
    const bool AttackRim = RimFuel > 0 && End < T.DunkRadius && End < Range &&
        (P.Hot || P.Fuel - (L.Sprint ? R.RolloutS * T.SprintCost : 0) >= RimFuel);
    L.Index = Index;
    L.Target = Self.P;
    // Reward a real finish lane against the last defender. A tired guard
    // trailing the play should not affect the preferred approach angle.
    const int Help = Guards[Nearest];
    const bool WeakRim = End < Range && End <= T.DunkRadius &&
        Gap(M.A[Help].P, Hoop) <= T.Defense.HelpInM && Tired(M, Help);
    // Accelerate into the opening after a hesitation or crossover. Only
    // swept lanes reach this point, including the full braking distance.
    const float Progress = FMath::Clamp((Range - End) / FMath::Max(Travel, UE_SMALL_NUMBER), 0.f, 1.f);
    // Advance promptly into the scoring band while either athlete is
    // approaching a charge. Safe lanes still compete on clearance and EV.
    bool Building = false;
    for (int J : M.TeamPlayers(M.TeamOf(I)))
        Building |= M.Charge(J,true) >= M.ChargeCost(J,true) * T.Ability.PrimeFraction;
    const float Burst = M.Live - P.LastCross <= T.ResetGapS ||
                        (Building && Range > T.Shot.OrdinaryThreeMaxM) ? B.MoveProgressWeight : 1.f;
    L.Value = B.ValueBase + (WeakRim ? T.Defense.TiredDriveBonus : 0.f) +
              B.ValueProgress * Progress * Burst +
              B.ValueClearance * GapMin / B.FullSpaceM + B.ValueWeakMark * (1 - Guard / R.RatingScale) +
              B.ValueFinish * (Finish || AttackRim) + B.ValueScreen * L.Screen + B.ValueCreateSkill * Enable;
    return L;
}

FDelivery FPlanRead::Delivery(bool Powered, int MinPoints) const
{
    FDelivery Best;
    for (int J : M.Teammates(I))
    {
        auto Option = DeliveryTo(J, Powered);
        // Reward a seal only after the normal pass-lane checks.
        if (M.A[J].Route==ERoute::PostSeal && Option.ExchangeLane && !Option.Unsafe &&
            Option.Value>=0 && Gap(Option.End,Hoop)<4.5) Option.Value+=T.Pass.ValueCut+T.Pass.ValueOpen;
        // A low tag leaves the weak shooter. When the low defender stays
        // home, prefer the open pocket. Keep the shared swept-lane veto.
        if (Option.Value >= 0 && M.Audit.Trio.Handler == I && M.IsPlayer(M.Audit.Trio.Wing))
        {
            const auto &Call = M.Audit.Trio;
            const V2 Roller = M.A[Call.Roller].P;
            const bool Inside = Gap(Roller, Hoop) <= T.Defense.HelpOutM;
            const bool Tagged = Gap(M.A[ClosestRival(M, I, Roller)].P, Roller) <= T.Pass.OpenM;
            if (Inside && J == (Tagged ? Call.Wing : Call.Roller) &&
                Gap(M.A[ClosestRival(M, I, Option.End)].P, Option.End) > T.Pass.OpenM)
                Option.Value += T.Pass.ValueCut + T.Pass.ValueOpen;
        }
        // With one release left, favor a catch that can finish over a
        // higher-priced setup. Mandatory breaks still take precedence.
        if (MinPoints && !Option.Mandatory && !Best.Mandatory && LastTrip(M) &&
            M.Score[1 - M.Team] - M.Score[M.Team] == T.Inside && Deadline(M) <= T.Shot.BestLookByS &&
            Option.OpenPoints != Best.OpenPoints)
        {
            if (Option.OpenPoints > Best.OpenPoints) Best = Option;
            continue;
        }
        if (MinPoints && Option.Mandatory == Best.Mandatory &&
            (Option.OpenPoints >= MinPoints) != (Best.OpenPoints >= MinPoints))
        {
            if (Option.OpenPoints >= MinPoints) Best = Option;
            continue;
        }
        // At capacity, break close calls with a safe scoring signature.
        // A required outlet or a live Ultimate still has first claim.
        if (!MinPoints && !Best.Mandatory && !Option.Mandatory &&
            !Best.CreatesUltimate && !Option.CreatesUltimate && Option.PowerValue != Best.PowerValue &&
            FMath::Abs(Option.Value - Best.Value) <= T.Pass.ValueOpen)
        {
            if (Option.PowerValue > Best.PowerValue) Best = Option;
            continue;
        }
        // On two comparable, uncontested perimeter catches, reverse the
        // previous feed. Keep the actual catch price for the shot comparison.
        if (ComparableTrioFeeds(*this, Best, Option))
        {
            if (Best.Receiver == M.Audit.Trio.PreviousOutlet)
                Best = Option;
            continue;
        }
        if (Best.Receiver < 0 || Option.Mandatory > Best.Mandatory ||
            (Option.Mandatory == Best.Mandatory && Option.Value > Best.Value))
            Best = Option;
    }
    return Best;
}

static bool FirstScoringFeed(const FMatch& M,int Mate)
{
    if (M.TeamSize!=3 || !M.EarnedSpecials() || !M.IsPlayer(Mate) || M.Economy.Uses[Mate][true]) return false;
    const auto& Play=M.Data[Mate].UltimatePrimary;
    return Play=="SplitLaser" || Play=="ShammgodDunk" || Play=="PartnerMonsterDunk";
}

FDelivery FPlanRead::DeliveryTo(int Mate, bool Powered, FOutletProbe *Probe, float JumpWindupS, bool HighOutlet) const
{
    const auto &B = T.Pass;
    const auto &Q = M.A[Mate];
    FDelivery Best;
    Best.Receiver = Mate;
    if (!Powered && !Probe && !HighOutlet && JumpWindupS<0 && WaitForSeal(M,I,Mate))
        return Best;
    if (Powered && (!M.CanReceive(Mate) || (D.SkillKit() == "ishani_menon" &&
        (Gap(Q.P, Hoop) > D.SignatureRadiusM || (Q.Velocity | Unit(Hoop - Q.P)) < T.DriveSpeed))))
        return Best;
    // Quote the vacated shooter even when the help hand will veto the
    // pass. Keep that opportunity separate from executable delivery EV.
    const auto &Help = M.Audit.Help;
    const bool PerimeterOption = !Powered && HasThreeRange(M, Mate);
    if (PerimeterOption && !Probe && Help.Id == M.Id && Help.Handler == I && Help.Screen < 0 &&
        Help.Vacated == Mate && M.Live < Help.Until && M.IsTeammate(I,Mate) && M.CanReceive(Mate) &&
        Q.Free() && Gap(Q.P,Hoop) <= T.Shot.OrdinaryThreeMaxM && M.BeyondThree(Gap(Q.P,Hoop),Q.P.Y) &&
        ShotOpenness::Read(M,Mate,Q.P,EFinish::Jumper).Band != ShotOpenness::EBand::Contested)
        Best.Read.SpotEV = CatchShotPoints(M,Mate,Q.P);
    const bool Released = Probe && Probe->Released;
    V2 To = Probe ? Probe->Spot : M.Lead(Q), Advance = Hoop - To;
    // Budget the turn before flight, including the help defender's approach.
    const auto &Facing = M.PassFacing;
    const V2 Toward = Unit((Probe ? To : M.TeamSize==3 ? PassBoundary::Target(M,Q.P) : Q.P) - P.P);
    const double Yaw = FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(P.Face ^ Toward, P.Face | Toward)));
    // A jump throw pays its release animation instead of the ground pivot.
    const bool Standing=Released ? M.ReleaseLane.Standing :
        !Powered && JumpWindupS<0 && M.OverheadLane(I,To);
    const float TurnS = JumpWindupS >= 0 ? JumpWindupS : Standing && !Released ? FPassRelease::StandingWindup : Powered || Released || Yaw <= Facing.ToleranceDeg ? 0.f :
        Yaw > Facing.WrapDeg ? Facing.WrapS : Facing.BlendS;
    bool Cut = (Q.Velocity | Unit(Hoop - Q.P)) >= T.DriveSpeed;
    bool Ahead = Gap(Hoop, P.P) >= Advance.Size() + B.AheadM;
    bool Pressure = false, Denied = false;
    float DefenseETA = UE_BIG_NUMBER;
    for (int J : M.RivalOrder(I))
    {
        Pressure |= Gap(P.P, M.A[J].P) <= B.PressureM;
        Denied |= LineGap(M.A[J].P, To, To + Advance.GetClampedToMaxSize(T.Decision.SprintBeyondM)) < T.Gap;
        if (Ahead)
            DefenseETA = FMath::Min(DefenseETA, ETA(M, J, Hoop));
    }
    bool Previous = M.Passer == Mate && P.Caught < B.ReturnLockS;
    // A ready catch-and-shoot guard can give up the ball to reset her own catch window.
    bool Relocate = !Previous && !Transition(M) &&
        ((D.Id == "camille_laurent" && M.Ready(I) && Gap(Hoop, P.P) > D.SignatureRadiusM) ||
         (((M.TeamSize != 3 && D.UltimatePrimary == "ApexThree") || D.UltimatePrimary == "VerticalMonsterDunk") && M.CanAfford(I,true) &&
          P.Caught > D.UltimateCatchS));
    bool SetUp = M.CanAfford(Mate,true) && M.Data[Mate].UltimatePoints &&
                 (M.Data[Mate].UltimatePrimary != "SplitLaser" || M.Live - M.Takeaway < M.Data[Mate].UltimateWindowS);
    for (bool Lob : {false, true})
    {
        if (Powered && Lob != (D.SkillKit() == "ishani_menon"))
            continue;
        // A trap jump throw uses the high arc without starting an alley-oop.
        if (!Powered && Lob != HighOutlet)
            continue;
        // Read the lane from the passer's braking stride. Use only the
        // current velocity and turn budget. The actual throw still sweeps
        // for contact and checks pressure again on the release frame.
        FMatch Catch = M;
        const float Step = 1 / T.Verification.SimulationHz;
        if (!Released && !Powered && JumpWindupS<0 && PassBoundary::MovingPass(Catch,I,P.Velocity))
        {
            auto& Sender=Catch.A[I];
            float Left=TurnS;
            do
            {
                Sender.Velocity=PassBoundary::BrakePass(Catch,I,Sender.Velocity,Step);
                Sender.P=Catch.Bound(Sender.P+Sender.Velocity*Step);
                Left-=Step;
            } while (Left>UE_KINDA_SMALL_NUMBER && !Sender.Velocity.IsNearlyZero());
        }
        const bool Bounce = !Standing && !Powered && !Lob && Catch.IsBouncePass(I,To);
        const bool ScreenEdge = Released ? M.ScreenFlight : ScreenPassBonus(M,Mate,Lob,TurnS);
        const float Rate = Catch.DeliverySpeed(I,To,Lob,Powered,ScreenEdge);
        const auto ReleaseLane = Released ? M.ReleaseLane : Catch.ReadRelease(I,To,Standing,HighOutlet);
        const V2 HandAt = Released ? M.Origin : ReleaseLane.Hand;
        float Flight = FMath::Max(T.SharedReference.PassMinFlightS, float(Gap(HandAt, To)) / Rate);
        if (Released && To == M.Goal) Flight = M.Duration;
        auto &Quote = Best.Read;
        Quote.Reason = TEXT("deadline");
        if (!Released && TurnS + Flight + T.Shot.FinishHoldS + T.Decision.ReleaseMarginS > Deadline(M))
            continue;
        float Clear = UE_BIG_NUMBER;
        // A jump cancellation has the same scoring options as its drive.
        // Also price a settled swing to an open shooter against a contested two.
        const bool ArcOutlet = PerimeterOption && Advance.Size() <= T.Shot.OrdinaryThreeMaxM &&
            M.BeyondThree(Advance.Size(),To.Y) && (JumpWindupS >= 0 || Best.Read.SpotEV > 0 || (!Transition(M) && !LastTrip(M)));
        float Risk = 0;
        bool Open = true;
        if (JumpWindupS >= 0) Catch.Phase = EPlay::Carry;
        Catch.Audit.SampleAge = 0;
        Catch.Passer = I;
        Catch.Live += Flight;
        Catch.Clock -= Flight;
        Catch.Time -= Flight;
        auto &Receiver = Catch.A[Mate];
        if (Probe)
        {
            Receiver.P = Receiver.Prev = To;
            Receiver.Velocity = {};
        }
        // Flight is resolved after a full movement tick, including the final
        // fractional frame. Allow one read interval to pick up the new flight.
        const float Notice = T.Decision.PerceptionS + 1 / T.Decision.Hz;
        for (float At = 0; At < Flight - UE_SMALL_NUMBER; At += Step)
        {
            if (At + UE_SMALL_NUMBER >= Notice && Receiver.Free())
            {
                auto Cmd = Receive(Catch, Mate, Receiver, To, Flight - At, Step);
                Catch.Turn(Receiver,Catch.ReceiveLine(Receiver,Cmd.Move,HandAt,Flight-At),Step,Mate);
                const bool Burn=Cmd.Turbo && Receiver.CanSprint();
                Receiver.Sprinting=Burn && Catch.RunReady(Receiver,Cmd.Move,Receiver.Velocity);
                if (Burn && !Receiver.Sprinting && !Receiver.Hot)
                    Receiver.Fuel=FMath::Max(0.f,Receiver.Fuel-Step*T.SprintCost);
                const V2 Desired=Catch.FootSpeed(Receiver.Face,Cmd.Move*Catch.Speed(Mate,Receiver.Sprinting),Mate);
                Receiver.Velocity=Catch.Motor(Mate,Receiver.Velocity,Desired,Step,Receiver.Sprinting);
            }
            Project(Catch, Mate, Receiver, Step);
        }
        Catch.Owner = Mate;
        Catch.Ball = Receiver.P; // Price half-court eligibility at the projected catch.
        // A receiver may still be finishing her old stride on the final
        // movement tick. Keep one tick of catch radius for that uncertainty.
        const double Slip = Receiver.Velocity.Size() * Step;
        bool Meet = M.PlacementError(I,Gap(Receiver.P, To)+Slip,Lob) <= B.CatchReachM && Receiver.Free();
        // Record the coasting lane independently of the full recovery price.
        bool LiveLane = Meet && !Powered && Deadline(M) > TurnS + Flight + Notice + T.Perfect;
        Receiver.Caught = 0;
        for (int J : M.RivalOrder(I))
        {
            float Hand = UE_BIG_NUMBER;
            int MotionId = -1;
            const auto &Rival = M.A[J];
            // Only an intercept inside the real pick window and facing cone
            // can close the lane. Coasting and redirecting are alternatives.
            for (int Motion : {0, 1})
            {
                const bool Redirect = Motion == 1;
                auto Defender = Rival;
                for (float At = 0; At < Flight - UE_SMALL_NUMBER;)
                {
                    float Dt = FMath::Min(1 / T.Verification.SimulationHz, Flight - At);
                    V2 Last = Defender.P;
                    V2 Ball = FMath::Lerp(HandAt, To, At / Flight);
                    M.Turn(Defender, Ball, Dt);
                    Project(M, J, Defender, Dt, Redirect && At >= T.Decision.PerceptionS ? &To : nullptr);
                    const auto [Eligible, Jump, Swipe, ActiveHand] = M.ReadPassHand(Defender);
                    if (Eligible)
                    {
                        const auto &Windows = M.PickWindows(Lob, Bounce, Jump);
                        for (int W = 0; W < Windows.Num(); W += 2)
                        {
                            float Earliest=ReleaseLane.Earliest(J,M.StealRating(J),ActiveHand,Flight);
                            Earliest=ReleaseLane.StandingWindow(D.CourtInches(),M.Data[J].CourtInches(),Jump,Earliest);
                            if (HighOutlet) Earliest=ReleaseLane.OutletWindow(Jump,Earliest);
                            float A = FMath::Max3(At / Flight, Windows[W], Earliest),
                                  Z = FMath::Min((At + Dt) / Flight, Windows[W + 1]);
                            if (A > Z)
                                continue;
                            auto Offset = [&](float U) {
                                return FMath::Lerp(HandAt, To, U) -
                                       FMath::Lerp(Last, Defender.P, (U * Flight - At) / Dt);
                            };
                            V2 First = Offset(A), LastGap = Offset(Z);
                            if ((Defender.Face | Unit(First)) < T.Cone &&
                                (Defender.Face | Unit(LastGap)) < T.Cone)
                                continue;
                            float Radius =
                                ReleaseLane.Radius(J,M.PickReach(I,J,Swipe,ScreenEdge),ActiveHand);
                            const float Margin = float(LineGap({}, First, LastGap)) - Radius;
                            if (Margin < Hand) MotionId = Motion;
                            Hand = FMath::Min(Hand, Margin);
                            // Keep the coasting-only diagnostic distinct from the full sweep.
                            if (Motion == 0 && Margin <= 0) LiveLane = false;
                        }
                    }
                    At += Dt;
                }
                if (Motion == 0)
                    Catch.A[J] = Defender;
                Open &= Gap(To, Defender.P) >= B.OpenM;
            }
            // Price the closest projected hand with that same rival's
            // momentum. A stale hip is one alternative uncertainty during
            // the unseen interval, never a second defender or a hard stop.
            const double Closing = LaneClosingSpeed(HandAt,To,Rival.P,Rival.Velocity);
            const double Span = TurnS + 1. / T.Decision.Hz;
            const double Travel=AdvanceM(M,J,Closing,M.Speed(J,true),Span,M.CanSprint(J));
            const double Stale = Rival.Free() ? FMath::Clamp(
                LineGap(Rival.Prev,HandAt,To) - LineGap(Rival.P,HandAt,To),0.,Span * M.Speed(J,true)) : 0.;
            const double Reserve = FMath::Max(double(UE_SMALL_NUMBER),B.RiskBufferM + FMath::Max(Travel,Stale));
            const float Price = Hand == UE_BIG_NUMBER ? 0.f :
                FMath::Clamp(1.f - Hand / float(Reserve),0.f,1.f);
            if (Price > Risk || (Price == Risk && Hand < Clear))
            {
                Quote.Rival = J;
                Quote.Motion = MotionId;
                Quote.ClosingMps = float(Closing);
                Quote.ClearM = Hand;
            }
            Clear = FMath::Min(Clear,Hand);
            Risk = FMath::Max(Risk,Price);
            if (Probe && J == Probe->Helper) Probe->HelperM = Hand;
        }
        // A tip also fails the intended exchange. Preserve the hand veto,
        // and price one independent error roll for the whole delivery.
        Risk += (1.f-Risk)*ReleaseLane.ErrorChance;
        Best.LiveLane = LiveLane;
        bool Break = Ahead && Open &&
                     ((TurnS + Flight + ETA(Catch, Mate, Hoop) + B.BreakAdvantageS <= DefenseETA) ||
                      (Transition(M) && !Denied));
        Quote.Risk = Risk;
        // A tight feed needs space even if help redirects toward the
        // target. The shot grade alone only sees coasting defenders.
        Quote.OpenAtCatch = Open && LiveLane && Clear > 0 && Risk > B.MaxRisk &&
            ShotOpenness::Read(Catch,Mate,Receiver.P,EFinish::Jumper).Band != ShotOpenness::EBand::Contested;
        Quote.Reason = !Meet ? TEXT("noCatch") : Clear <= 0 ? TEXT("contact") :
            Risk > B.MaxRisk ? TEXT("riskCap") : TEXT("ok");
        if (Probe) Probe->Risk = Risk;
        if (!Meet || Clear <= 0 || Risk > B.MaxRisk)
        {
            Best.Unsafe |= Break;
            continue;
        }
        // A cut or help rotation can justify a pass without a priced shot.
        // Preserve the physical veto even when the receiver looks open now.
        Best.ExchangeLane = LiveLane;
        if (!LiveLane) Quote.Reason = TEXT("lateCatch");
        if (HighOutlet)
        {
            // A reset need not create a shot, but the catch and swept
            // interception windows must both be clear.
            Best.Open=Open;
            Best.End=To;
            Best.Flight=Flight;
            Best.Risk=Risk;
            Best.Value=Open && LiveLane ? 1.f-Risk-Flight*B.ValueFlightPerS : -1.f;
            return Best;
        }
        // A smaller mark behind the receiver can contest a shot without
        // having a hand in the entry lane. Price that catch independently.
        if (!Probe && !Powered && !Previous && Best.ExchangeLane && ForwardSeal(*this, Mate, To, Risk))
        {
            Best.Value=B.ValueOpen+B.ValueCut-Risk;
            Best.End=To;
            Best.Risk=Risk;
            Best.Flight=Flight;
            Best.Unsafe=false;
            return Best;
        }
        if (Probe)
        {
            Best.Open = Open;
            return Best;
        }
        // A hand reaching the throw still vetoes it above. At the far end
        // use the actual facing, earned space and release forecast instead
        // of requiring every hypothetical chase to stay outside OpenM.
        FLook Pocket;
        if (PerimeterOption && Best.ExchangeLane && (!Risk || ArcOutlet) && Advance.Size() <= T.Shot.OrdinaryThreeMaxM &&
            M.BeyondThree(Advance.Size(),To.Y) && M.IsTeammate(I,Mate) && Q.Free() &&
            ShotOpenness::Read(Catch,Mate,Receiver.P,EFinish::Jumper).Band != ShotOpenness::EBand::Contested)
        {
            const float Arrival = Catch.Live;
            Catch.Live += TurnS;
            Pocket = FPlanRead(Catch,Mate).CatchJumper();
            Catch.Live = Arrival;
        }
        if (Pocket.Release > 0) Quote.ReleaseS = TurnS + Flight + Notice + Pocket.Release;
        const bool ReadyThree = Pocket.OpenThree && !Pocket.Risk && Pocket.EV > 0 &&
            Deadline(Catch) > TurnS + Notice + Pocket.Release + T.Decision.ReleaseMarginS;
        const bool ArcCatch = ReadyThree && !Risk;
        const float KickEV = ReadyThree ? FMath::Max(0.f,
            (1 - Risk) * Pocket.EV - Risk * T.Drive.MoveLossCost) : 0.f;
        // The helper can recover during a normal jumper. The catch can
        // still beat the rotation and leave a live dribble. Price that
        // continuation separately from a guaranteed catch-and-shoot.
        const bool Freed = Quote.SpotEV > 0 && Best.ExchangeLane && !LastTrip(M) &&
            Pocket.Release > 0 && Deadline(Catch) > TurnS + Notice + Pocket.Release + T.Decision.ReleaseMarginS;
        // Set up a first finish only when a safe pass creates the actual trigger.
        const bool Relay = !Powered && !Risk && FirstScoringFeed(M,Mate) && Catch.CanUltimate(Mate,{});
        bool Mandatory = Break || (M.Selected == Mate && Open && Cut && !Denied);
        // A running big is not a fast break if the catch still leaves
        // the slowest dribbler bringing the ball through the backcourt.
        if (!Probe && !Powered && !SetUp && !Relay && !Pressure && !P.DeadDribble &&
            !M.InFrontcourt(P.P) && !M.InFrontcourt(To) && !LastTrip(M) &&
            D.Handle>=M.Data[Mate].Handle+15 && M.Data[Mate].Pace<60 && InsideFirst(M,Mate))
            continue;
        // Avoid stranding a post player outside. Keep mandatory outlets,
        // transition runs, double-team escapes and charged finishing plays.
        if (!Mandatory && !Powered && !SetUp && !Relay && InsideFirst(M,Mate) &&
            M.InFrontcourt(P.P) && M.BeyondThree(Advance.Size(),To.Y) &&
            !Crowded(M,I,T.Pass.PressureM) && !P.DeadDribble &&
            !(Cut && Ahead && !Denied && Open) && !(M.Audit.Set.Trip==M.Id && M.Audit.Set.Manual))
            continue;
        // A runner is not a new cut just because she is still heading upcourt.
        bool NewCut = Cut && !Denied && Ahead && Open;
        bool Trapped =
            Pressure && Crowded(M, I, T.HandRange);
        // An uncontested scoring catch is a real return play. Still reject
        // ping-pong passes when the projected catch misses the trigger.
        if (Best.ExchangeLane) Quote.Reason = TEXT("returnLock");
        if (!Mandatory && Previous && !Trapped && !NewCut &&
            !((Open || ArcCatch) && !Risk && Advantage(M, I).Receiver == Mate) &&
            !(KickEV > 0 && (JumpWindupS >= 0 || Advantage(M,I).Receiver == Mate)) &&
            !(SetUp && Open && Risk == 0 && FPlanRead(Catch, Mate).Ultimate()))
            continue;
        if (!Mandatory && Best.Mandatory)
            continue;
        if (Mandatory && Best.Mandatory &&
            (Risk > Best.Risk || (Risk == Best.Risk && Flight >= Best.Flight)))
            continue;
        if (Best.ExchangeLane) Quote.Reason = TEXT("followUp");
        FPlanRead Read(Catch, Mate);
        auto Shot = ReadyThree ? Pocket : Read.BestShot();
        auto Skill = Read.BestShot(true);
        bool Charged = Relay || Read.Ultimate();
        bool Margin = Catch.Data[Mate].Id == "camille_laurent" && Skill.Utility > 0 && !Skill.Risk;
        bool Trigger = Skill.Utility > 0 || Charged;
        // A forward pass can still cost the last shot. Compare both
        // runners at the scoring line, including the wrap and catch read.
        // A pressured handler can spend extra time to escape, but the
        // receiver still needs a possible release before the deadline.
        const float Line = T.Shot.OrdinaryThreeMaxM;
        const int Need = M.Score[1 - M.Team] - M.Score[M.Team];
        const bool LastChance = LastTrip(M) && Need > 0 && Need <= T.Outside &&
            Deadline(M) <= T.Shot.LateGameS;
        float SavedM = 0;
        if (!Powered && !Mandatory && !Trigger && Gap(P.P, Hoop) > Line && Gap(Receiver.P, Hoop) > Line)
        {
            // Include the run to the arc when deciding whether this is
            // the last exchange. A deep wrap can cost the entire gather.
            const float Sprint = ETA(M, I, Hoop, Line);
            if (LastChance || Deadline(M) <= T.Shot.BestLookByS + Sprint)
            {
                const float ViaPass = TurnS + Flight + Notice + ETA(Catch, Mate, Hoop, Line);
                // A quicker ball handler can already be ahead before the
                // first step. Price the time saved inside the arc after
                // paying for the turn, flight, catch and acceleration.
                if (LastChance && Need < T.Outside && Ahead && !Previous && LiveLane &&
                    (Cut || Catch.Speed(Mate, true) > M.Speed(I, true)))
                {
                    const float Inside = M.ThreeLine() - T.Decision.ArrivalM;
                    const float Carry = ETA(M, I, Hoop, Inside);
                    const float RelayTime = TurnS + Flight + Notice + ETA(Catch, Mate, Hoop, Inside);
                    if (Carry + T.Perfect >= Deadline(M) && RelayTime + B.BreakAdvantageS < Carry &&
                        RelayTime + T.ReadTime + T.Shot.LastReleaseBufferS < Deadline(M))
                        SavedM = float((Carry - RelayTime) * M.Speed(I, true));
                }
                if (LastChance && SavedM <= 0 && (!Ahead || !Open || Denied || BlockedDrive(Read, Hoop) ||
                                   ViaPass + B.BreakAdvantageS >= Sprint))
                    continue;
                if (ViaPass + T.ReadTime + T.Shot.LastReleaseBufferS >= Deadline(M) ||
                    (!Pressure && !BlockedDrive(*this, Hoop) && ViaPass >= Sprint))
                    continue;
            }
        }
        float Follow = FMath::Max3(Shot.Utility, Skill.Utility, T.Drive.ValueReset);
        if (Shot.Utility < 0 && Skill.Utility < 0)
            for (int K = 0; K < T.Drive.AnglesDeg.Num(); ++K)
                Follow = FMath::Max(Follow, Read.Lane(K).Value);
        // Apply the normal turnover cost below, including on the first outlet.
        if (SavedM > 0)
            Follow = FMath::Max(Follow, T.Drive.ValueReset + T.Drive.MovePointsPerM * SavedM);
        // The catch already includes the value of the legal special.
        // Do not pay a second creation bonus for a banked meter.
        if (Charged)
            Follow = FMath::Max(Follow, float(Catch.Data[Mate].UltimatePoints));
        // Swing out of pressure to a spaced teammate with room for a
        // second action. No first-touch bonus on immediate return passes.
        const bool Swing = !Previous &&
            Gap(To, P.P) >= T.Partner.LaneClearM && Deadline(M) > Flight + B.ReturnLockS + T.Perfect &&
            (Open || (Risk == 0 && !Denied && (Pressure || Ahead || Shot.Utility > 0)));
        // A last catch can end in a jumper without another dribble or
        // return pass. Keep the actual return lock and swept-lane checks.
        const bool KickOut = LastChance && Need < T.Outside && !Previous && (Pressure || M.IsContained(I)) &&
            LiveLane && !Risk && OpenOutlet(M, Mate) &&
            Advance.Size() <= Line && Gap(Receiver.P, Hoop) <= Line;
        if (SavedM <= 0 && !KickOut && !Freed && !Swing && !Mandatory && !Trapped && !NewCut && !Trigger && !Relocate && !SetUp &&
            !M.BlockedAttempt && M.Plans[I].Escapes < 2 && Shot.Utility < 0 &&
            (!Ahead || D.Handle > Catch.Data[Mate].Handle || Advance.Size() > T.Shot.OrdinaryThreeMaxM))
            continue;
        if (SavedM <= 0 && !KickOut && !Freed && !Mandatory && !Swing && !Trigger && Shot.Utility < 0 && !Open && !NewCut && !Trapped &&
            Gap(Q.P, P.P) < T.Partner.SpaceM)
            continue;
        float Value = (1 - Risk) * Follow * T.Drive.PassWeight - Risk * T.Drive.MoveLossCost + B.ValueOpen * Open + B.ValuePressure * Pressure +
                      B.ValueCut * (Cut && !Denied) + B.ValueCreateSkill * (Trigger && !M.EarnedSpecials()) -
                      B.ValueFlightPerS * Flight;
        // Vision affects the value of spotting a clean opening, never the
        // physics of delivery or a forced end-of-clock decision.
        if (!Mandatory && !LastChance && !Denied && (Open || Cut))
            Value += .075f * FHiddenRatings::Edge(D.Ratings().Vision) * (1.f-Risk);
        // A graded shot already includes the loss on this delivery. A
        // generic setup price cannot erase it before the shot comparison.
        if (KickEV > 0) Value = FMath::Max(Value,KickEV);
        if (Freed)
        {
            const float Create = FMath::Min(Quote.SpotEV,Follow);
            Value = FMath::Max(Value,(1 - Risk) * Create - Risk * T.Drive.MoveLossCost - B.ValueFlightPerS * Flight);
        }
        // A scoring setup must never displace a mandatory breakaway outlet.
        if (Relay) Value += Catch.Data[Mate].UltimatePoints;
        if (Swing && (M.Passer < 0 || (Open && Shot.Utility > 0 && !Shot.Risk)))
            Value += B.ValueOpen;
        if (Margin && Open && Risk == 0 && !M.EarnedSpecials())
            Value += B.ValueCreateSkill;
        if (Relocate && D.Ratings().ArcTarget() && Open && Risk == 0)
        {
            // Value a safe give-and-go by the arc attempt it creates, only
            // if there is time for the partner to receive and feed it back.
            auto Wing = Spot(M, T.Partner.SpotsMWing, P.P.Y > 0 ? 1 : -1);
            float ReturnTime =
                FMath::Max(ETA(M, I, Wing), Flight + B.ReturnLockS) + Gap(To, Wing) / M.DeliverySpeed(Mate,Wing);
            if (ReturnTime + T.Perfect + T.Decision.ReleaseMarginS < Deadline(M) &&
                Gap(Wing, To) > T.Partner.SpaceM && Gap(P.P, Q.P) > T.Pass.OpenM)
            {
                const float Potential = CatchShotPoints(M, I, Wing);
                Value = FMath::Max(Value, Potential - B.ValueFlightPerS * ReturnTime);
                Value += B.ValueCreateSkill;
            }
        }
        if (!Mandatory && !M.EarnedSpecials() && Best.CreatesUltimate && !Charged)
            continue;
        if (Best.ExchangeLane) Quote.Reason = TEXT("value");
        if (!Mandatory && Value <= Best.Value && (M.EarnedSpecials() || Best.CreatesUltimate || !Charged))
            continue;
        // Catch already accounts for flight. Leave the passer time to turn
        // and the receiver a full read before the projected release.
        const bool Timely = (Open || ArcCatch) && !Risk && Shot.Utility > 0 && !Shot.Risk &&
            Deadline(Catch) > TurnS + Notice + Shot.Release + T.Decision.ReleaseMarginS;
        if (Best.ExchangeLane) Quote.Reason = Value < 0 ? TEXT("value") : TEXT("priced");
        Best = {Risk, Flight, Value, Lob, Mandatory, false, Open, Cut, To, Charged, Mate,
                Timely ? Shot.Points : 0, 0, LiveLane, Best.ExchangeLane, Timely ? Shot.EV : 0.f, ArcCatch, KickEV, Quote};
        if (!Powered && Open && !Risk && Value >= 0 && PowerAtRisk(M, M.Team) &&
            Catch.CanSpendPower(Mate) && PowerShot(Skill, Shot) &&
            Deadline(Catch) > TurnS + Notice + Skill.Release + T.Decision.ReleaseMarginS)
            Best.PowerValue = Skill.Utility - B.ValueFlightPerS * (Flight + TurnS);
    }
    return Best;
}

// After creating separation the first viable three can still be a metre
// behind the line. Price one more decision interval, then read the floor
// again. A shorter shot must pay for the delay and remain worth three.
bool FPlanRead::ShortenThree(const FLook &Shot, V2 &Target) const
{
    const float Step = 1 / T.Decision.Hz;
    const double Range = Gap(P.P, Hoop);
    const double Line = ThreeTargetRange(M);
    if (Shot.Points != T.Outside || Shot.Utility <= 0 || Shot.Cmd.Special || !Shot.Cmd.Move.IsNearlyZero() ||
        Range <= Line || P.Exposed || P.DeadDribble || P.ReadTimer ||
        Deadline(M) <= Step + Shot.Release + T.Shot.LastReleaseBufferS + T.Decision.PerceptionS)
        return false;

    const V2 Dir = Unit(Hoop - P.P);
    FMatch End = M;
    auto &H = End.A[I];
    const float Tick = 1 / T.Verification.SimulationHz;
    for (float Left = Step; Left > UE_SMALL_NUMBER;)
    {
        const float Dt = FMath::Min(Left, Tick);
        H.Velocity = End.Motor(I, H.Velocity, Dir * End.Speed(I), Dt);
        const V2 Next = End.Bound(H.P + H.Velocity * Dt);
        for (int J : M.RivalOrder(I))
        {
            auto &Q = End.A[J];
            const V2 Start = Q.P;
            if (Front(End, Q, H.P, Next, Dt))
                return false;
            Project(End, J, Q, Dt);
            if (!Q.Air && LineGap({}, H.P - Start, Next - Q.P) < T.Gap + T.Drive.PlantBufferM)
                return false;
        }
        H.P = Next;
        Left -= Dt;
    }
    if (Gap(H.P, Hoop) < Line || Gap(H.P, Hoop) >= Range)
        return false;
    End.Clock -= Step;
    End.Time -= Step;
    End.Live += Step;
    const auto Pull = FPlanRead(End, I).Look(Shot.Cmd, Shot.Hold);
    if (Pull.Points != T.Outside || Pull.Risk > Shot.Risk ||
        Pull.Utility <= Shot.Utility + T.Drive.DriveTimeCost * Step)
        return false;
    Target = Hoop - Dir * Line;
    return true;
}

// A longer ordinary launch can pre-empt an instant signature. Compare
// the next legal decision with the time the normal gather would consume.
// Even the short fallback dunk must not be quicker than the proposed play.
static bool DriveToSignature(const FPlanRead &R, const FLook &Shot, FIntent &Plan)
{
    const auto &M = R.M;
    const auto &T = R.T;
    const int I = R.I;
    if (R.D.SkillKit() != "val_kovacs" || !M.Ready(I) || Shot.Cmd.Special || !Shot.Cmd.Turbo ||
        M.Choose(I, Shot.Cmd) != EFinish::Power || Gap(R.P.P, R.Hoop) <= R.D.SignatureValue)
        return false;
    const float Tick = 1 / T.Verification.SimulationHz;
    const float Beat = 1 / T.Decision.Hz;
    const float Budget = FMath::Min(Shot.Release, Deadline(M) - T.Decision.ReleaseMarginS);
    FMatch End = M;
    auto &H = End.A[I];
    const V2 Dir = Unit(R.Hoop - H.P);
    const bool Sprint = H.Hot || H.Fuel >= M.SignatureTurboCost(I) + Budget * T.SprintCost;
    float Next = Beat;
    for (float At = Tick; At <= Budget + UE_KINDA_SMALL_NUMBER; At += Tick)
    {
        H.Velocity = End.Motor(I, H.Velocity, Dir * End.Speed(I, Sprint), Tick);
        const V2 To = H.P + H.Velocity * Tick;
        for (int J : M.RivalOrder(I))
        {
            auto &Q = End.A[J];
            const V2 Before = Q.P;
            if (Front(End, Q, H.P, To, Tick))
                return false;
            Project(End, J, Q, Tick);
            if (!Q.Air && LineGap({}, H.P - Before, To - Q.P) < T.Gap + T.Drive.PlantBufferM)
                return false;
        }
        H.P = To;
        if (Sprint && !H.Hot)
            H.Fuel -= T.SprintCost * Tick;
        if (At + UE_KINDA_SMALL_NUMBER < Next)
            continue;
        Next += Beat;
        if (!End.CanDunk(I, Shot.Cmd, R.D.SignatureValue, M.SignatureTurboCost(I)))
            continue;
        End.Live += At;
        End.Time -= At;
        End.Clock -= At;
        const auto Skill = FPlanRead(End, I).BestShot(true);
        if (Skill.Utility <= 0 || Skill.Risk || Skill.EV < Shot.EV ||
            At + R.D.SignatureFlightS > Shot.Release + T.DunkTime)
            return false;
        Plan.Target = R.Hoop;
        Plan.Run = Sprint;
        return true;
    }
    return false;
}

// Turbo drive rule (design/live/CONTROLS.md, 18 Dec). With no defender between the handler
// and the rim, attack it and finish with a dunk or a layup. Runs after the normal plan and
// keeps a verified advance, an ultimate, a rim skill, a dunk or layup press, or a drive.
// The finish and its timing come from the same FMatch rules as a player's press.
bool AttackBreakaway(FMatch &G, const FPlanRead &R)
{
    const auto &M = R.M;
    const int I = R.I;
    const auto &P = R.P;
    if (M.Phase != EPlay::Carry || M.Owner != I || !P.Free() || R.Ultimate() || !M.Breakaway(I))
        return false;
    auto &N = G.Plans[I];
    const V2 Dir = Unit(R.Hoop - P.P);
    const FCommands &Plan = N.Edge;
    auto RimKind = [](EFinish K) { return K == EFinish::Lay || K == EFinish::Auto || K == EFinish::Power; };
    if (Plan.Ultimate)
        return false;
    // The gather radius governs shot selection. A runner can still beat
    // the dribble to the rim inside it. Recheck the actual planned target.
    if (Plan.Pass && M.IsTeammate(I, Plan.PassTarget) && R.DeliveryTo(Plan.PassTarget).Mandatory)
        return false;
    // An equipped long gather can open before the ordinary takeoff.
    // Keep legal feeds and special presses, including a kick off help.
    FCommands Paid;
    Paid.Move = Dir;
    Paid.Turbo = true;
    if (!Plan.Special && !Plan.Pass && R.SignatureDunk(Paid))
    {
        const auto Take = R.Look(Paid);
        if (Take.Utility > 0 && !Take.Risk)
        {
            N.Edge = Take.Cmd;
            N.Hold = Take.Hold;
            return true;
        }
    }
    // A clear lane earns a drive, but a long gather can still be a
    // poor shot. Price both an existing press and the replacement at
    // the decision clock, before the Euro step commits the dribble.
    const float Left = Deadline(M);
    const float Floor = M.TeamSize == 3 && Left >= M.T.Shot.DesperationBelowS ? Gate(M, Left) : 0.f;
    if (Plan.Special || Plan.Shoot)
    {
        // A skill or press is kept only when the shared evaluator says it finishes at the rim.
        const FLook Planned = R.Look(Plan, N.Hold);
        if (RimKind(Plan.Special ? Planned.Finish : M.Choose(I, Plan)) && Planned.EV >= Floor &&
            (!Plan.Special || Planned.Utility > 0))
            return false;
    }
    else if (!Plan.Pass && !Plan.Jump && !Plan.Post && !Plan.Spin && Plan.Flick.IsNearlyZero())
    {
        const V2 Way = N.Target - P.P;
        if (Way.Size() > M.T.Decision.ArrivalM && (Unit(Way) | Dir) >= .6f)
            return false;
    }
    const TCHAR *Replaced = Plan.Pass ? TEXT("pass") : Plan.Special ? TEXT("skill") : Plan.Shoot ? TEXT("pullUp") : TEXT("hold");
    FCommands Go;
    Go.Move = Dir;
    Go.Turbo = P.Fuel > 0;
    // Take a dunk the moment the shared picker grants one. A layup waits for the layup
    // point, so the AI never lays up from the edge of the paint while it can still drive.
    const EFinish Kind = M.Choose(I, Go);
    const bool Dunk = Kind == EFinish::Power || Kind == EFinish::Auto;
    const bool Lay = Kind == EFinish::Lay && M.AttackingRim(I, Go) && M.FinishNow(I, Go) &&
                     (M.MidRangeDrive(I,Go)!=EMidDrive::None ||
                      Gap(P.P,R.Hoop)<=LayReach(M,I,P.Velocity,M.LayTiming.ShortS)+.6);
    Go.Shoot = Dunk || Lay;
    const float EV = Go.Shoot ? R.Look(Go, M.T.ReadTime).EV : 0.f;
    N.Edge = {};
    if (G.Harness)
        G.Audit.Event(G, I, TEXT("RIMATTACK"), Go.Shoot && EV < Floor ? TEXT("driveCloser") :
                      Dunk ? TEXT("dunk") : Lay ? TEXT("lay") : Replaced,
                      Gap(P.P, R.Hoop), M.DunkLimits.RimAttackM);
    // A trailing defender may still have a guaranteed answer to the
    // gather. Move the advantage to the shooter the helper abandoned.
    if (Go.Shoot && Left > M.T.Shot.DesperationBelowS && EV <= 0)
    {
        const int To = Advantage(M, I).Receiver;
        if (OpenOutlet(M, To) && R.DeliveryTo(To).ExchangeLane)
        {
            N.Edge = AimKick(R, To);
            CommitKick(G, I, N.Edge);
            return true;
        }
        if (TurnCorner(R, N, false, To))
            return true;
    }
    if (Go.Shoot && EV >= Floor)
    {
        N.Edge = Go;
        N.Hold = M.T.ReadTime;
        return true;
    }
    N.Hold = 0;
    N.Target = R.Hoop;
    N.Urgent = N.Run = Go.Turbo;
    return true;
}

FPlainPressure PlainPressure(const FMatch &G, const FPlanRead &R)
{
    if (!G.Dribbling || !R.P.Free() || R.P.DeadDribble || R.P.Post.Active)
        return {};
    const int J = DribbleRead::PlainGuard(R.M,R.I);
    if (J < 0) return {};
    // Only the handler knows the current bounce. Keep all defender poses
    // delayed and never read the opponent's planned poke or random roll.
    FMatch Floor = R.M;
    Floor.Dribbling = G.Dribbling;
    Floor.DribbleBeat = G.DribbleBeat;
    for (float Ahead : {0.f, 1.f/R.T.Decision.Hz})
        if (DribbleRead::PlainOpen(Floor,R.I,Ahead) && Floor.CanPoke(J,R.P.P,Ahead))
            return {J,DribbleRead::PlainStripChance(Floor,R.I,J)};
    return {};
}

// Start the cut while the point defender is still closing. Waiting for
// contact spends the last sprint in a redirect animation. Aim past one
// shoulder and keep the lateral momentum until the rim lane opens.
static bool ClearPress(const FPlanRead &R, FIntent &N, V2 Guard, bool GetInside)
{
    const auto &M = R.M;
    const auto &T = R.T;
    const V2 In = Unit(R.Hoop - R.P.P);
    const V2 Side = Across(In);
    const double Lead = Guard | In;
    const double Width = T.Gap + T.Drive.HipRoomM;
    const double Pace = M.Speed(R.I, true);
    const double Notice = T.Decision.PerceptionS + 1 / T.Decision.Hz;
    // A faster guard can run back across a won hip. Stay downhill,
    // but clear the relative sweep before turning back toward the rim.
    if (GetInside && !R.P.DeadDribble && Lead < Width && (R.P.Velocity | In) >= T.DriveSpeed)
    {
        const auto &Mark = M.A[ClosestRival(M, R.I, R.P.P)];
        const double Horizon = T.Decision.RolloutS;
        auto Clearance = [&](V2 Dir) {
            return LineGap({}, Guard, Guard + (Mark.Velocity - Dir * Pace) * Horizon);
        };
        if ((Mark.Velocity | In) > Pace && Clearance(In) < Width)
        {
            double Best = T.Decision.ArrivalM;
            for (float Angle : T.Drive.AnglesDeg)
            {
                const V2 At = M.Bound(R.P.P + In.GetRotated(Angle) * (Pace * Horizon));
                const V2 Dir = Unit(At - R.P.P);
                const double Progress = (At - R.P.P) | In;
                if (Progress <= Best || Clearance(Dir) < FMath::Min(Width, Guard.Size()) ||
                    BlockedDrive(R, At) || DriveApproachSpeed(M, N, R.P.P, Dir, Pace) < Pace)
                    continue;
                Best = Progress;
                N.Target = At;
            }
            if (Best > T.Decision.ArrivalM)
            {
                N.Run = N.Urgent = true;
                return true;
            }
        }
    }
    if (Lead <= 0 || Lead > M.DefenseRules.StopRangeM + Pace * Notice ||
        FMath::Abs(Guard | Side) >= Width || R.P.DeadDribble ||
        (!BlockedDrive(R, R.Hoop) && DriveApproachSpeed(M, N, R.P.P, In, Pace) >= Pace))
        return false;

    // Cross the front of the press only after clearing the hip. Try the
    // opposite flank if help or the sideline takes away the first choice.
    const double Lateral = R.P.Velocity | Side;
    const double Away = FMath::Abs(Lateral) > T.DriveSpeed ? Lateral : -(Guard | Side);
    const double First = Away < 0 ? -1. : 1.;
    const double Forward = FMath::Max(0., Lead - M.DefenseRules.RedirectM);
    for (double Sign : {First, -First})
    {
        const V2 At = M.Bound(R.P.P + In * Forward + Side * (Sign * (Width + T.Partner.LaneClearM)));
        const V2 Delta = At - R.P.P;
        if (Sign * (Delta | Side) < Width || (Delta | In) < -UE_KINDA_SMALL_NUMBER || BlockedDrive(R, At) ||
            DriveApproachSpeed(M, N, R.P.P, Unit(Delta), Pace) < Pace)
            continue;
        N.Target = At;
        N.Run = N.Urgent = true;
        return true;
    }
    return false;
}

// Look through both lanes even after the first outlet. A better-priced
// trailing receiver must not hide the runner ahead of the press.
bool PassAheadUnderPressure(const FPlanRead &R, FCommands &Command)
{
    const auto &M = R.M;
    const double Range = Gap(R.P.P, R.Hoop);
    if (Range <= R.T.Partner.SetRangeM || LastTrip(M) || Deadline(M) <= R.T.Shot.BestLookByS ||
        M.Breakaway(R.I) || (!M.IsContained(R.I) &&
        Gap(R.P.P, M.A[ClosestRival(M, R.I, R.P.P)].P) > R.T.HandRange))
        return false;

    FDelivery Best;
    for (int J : M.Teammates(R.I))
    {
        if (!M.CanReceive(J) || !M.A[J].Free() || M.A[J].Route == ERoute::Set ||
            Gap(M.A[J].P, R.Hoop) + R.T.Pass.AheadM >= Range)
            continue;
        const auto Feed = R.DeliveryTo(J);
        if (!Feed.Open || !Feed.LiveLane || Feed.Unsafe || Feed.Risk || Feed.Value < 0 ||
            Gap(Feed.End, R.Hoop) + R.T.Pass.AheadM >= Range ||
            Deadline(M) <= Feed.Flight + R.T.Perfect + R.T.Decision.PerceptionS + R.T.Decision.ReleaseMarginS)
            continue;
        if (Feed.Value > Best.Value)
            Best = Feed;
    }
    if (Best.Receiver < 0)
        return false;
    Command = AimKick(R, Best.Receiver);
    Command.Pass = true;
    return true;
}

void Attack(FMatch &G, const FPlanRead &R, float PlainRisk)
{
    auto &M = R.M;
    int I = R.I;
    auto &N = G.Plans[I];
    auto &A = G.Audit;
    auto &P = R.P;
    auto &T = M.T;
    auto &D = R.D;
    auto &B = T.Drive;
    auto &S = T.Shot;
    V2 Dir = Unit(R.Hoop - P.P);
    float Time = Deadline(M);
    const auto &Call = M.Audit.Trio;
    const bool Planned = Call.Handler == I && Call.Id == M.Id;
    const int Roller = Planned && M.IsTeammate(I, Call.Roller) ? Call.Roller : M.Teammates(I)[0];
    const auto &Roll = M.A[Roller];
    const auto Contact = ReadScreen(M);
    const bool Pick = Roll.Route == ERoute::Set && !Contact.Attached();
    const float Age = Planned ? M.Live - Call.Started : FMath::Max(0.f, T.Possession - M.Clock);
    const bool Moved = Planned && Call.Passes;
    const int Need = M.Score[1 - M.Team] - M.Score[M.Team];
    const bool Protect = ProtectLead(M);
    const bool Push = LastTrip(M) && Need > 0 && Time <= S.LateGameS;
    const bool NeedThree = Push && Need == T.Outside;
    const bool DownTwo = Push && Need == T.Inside && Time <= S.BestLookByS;
    const double Range = Gap(P.P, R.Hoop);
    // Reserve the distance still needed to reach an ordinary release.
    // Late pressure can otherwise trap a reversal well outside the arc.
    const double Recovery = FMath::Max(0., Range - T.Partner.SetRangeM) / M.Speed(I, false);
    const bool Hurry = Time <= S.BestLookByS + Recovery ||
        (ChasingMultipleScores(M) && T.Possession - M.Clock >= 7.f);
    const V2 Guard = M.A[ClosestRival(M, I, P.P)].P - P.P;
    const bool Pressure = Guard.Size() < T.HandRange;
    const V2 SideDir = Across(Dir);
    const double Shade = Guard | SideDir;
    const double Away = FMath::Abs(Shade) > T.Decision.ArrivalM ? -Shade : ((Roll.P - P.P) | SideDir);
    const bool Turn = Pick && Guard.Size() <= T.Partner.SpaceM && (Guard | Dir) > 0;
    if (Protect && Time <= S.BestLookByS && !R.Ultimate())
    {
        N.Target = P.P;
        return;
    }
    if (N.ProgressAt < 0 || Range < N.BestRange - T.Pass.AheadM * .5)
    {
        N.ProgressAt = M.Live;
        N.BestRange = Range;
        N.Escapes = N.Repeats = 0;
        N.EscapeUntil = 0;
    }
    const bool Stalled = M.Live - N.ProgressAt >=
        (Pressure || N.Repeats / T.Decision.Hz >= T.Decision.MinHoldS ? T.Partner.VInS : T.Partner.HoldS);
    const float Reserve = T.Perfect + S.LastReleaseBufferS + T.Decision.PerceptionS;
    const bool ResetPlay = M.BlockedAttempt || N.Escapes >= 2;
    auto Shot = R.BestShot();
    auto Skill = R.BestShot(true);
    const int MinPoints = DownTwo && (Shot.Utility > 0 || Skill.Utility > 0) ? T.Outside :
        Hurry && !Protect && Shot.Utility <= 0 && Skill.Utility <= 0 ? (NeedThree ? T.Outside : T.Inside) : 0;
    auto Pass = R.Delivery(false, MinPoints);
    const bool Sealed = BlockedDrive(R, R.Hoop);
    const bool Contained = M.IsContained(I);
    const bool FreeRim = OpenFinish(M);
    const bool Trap = Crowded(M, I, T.Pass.PressureM);
    const bool Ahead = Gap(Pass.End, R.Hoop) + T.Pass.AheadM < Range;
    const bool Deep = Range > S.OrdinaryThreeMaxM && Shot.Utility <= 0 && Skill.Utility <= 0;
    const bool Probe = Age >= T.Partner.ProbeS;
    const bool Relief = Sealed && (Pick || Moved || Probe || (Range > T.Partner.SetRangeM && Ahead));
    const bool Kick = Pass.Open && (Trap || Relief || (Contained && Probe) || Range < T.Defense.HelpInM);
    const bool Swing = !Moved || (P.Caught >= T.Partner.SwingS && (Kick || Pass.Cut || Pass.Open));
    const bool Advance = Ahead && ((Pass.Open && (Push || (Deep && !Pass.Risk && (Hurry || (Probe && Swing))))) ||
                                   (Push && Deep && !Pass.Risk && Pass.Value >= 0 && Pass.Cut));
    const float Quick = S.FinishHoldS + T.Decision.PerceptionS + T.Decision.ReleaseMarginS;
    const bool InTime = Time > Pass.Flight + (Advance || Pass.Mandatory ? Quick : Reserve);
    const bool ResetOutlet = ResetPlay && Pass.Open && !Pass.Risk &&
        (Shot.Utility < 0 || Pass.Value > Shot.Utility ||
         (M.BlockedAttempt && Range <= T.Close && Gap(Pass.End, R.Hoop) > T.Close));
    // A clean catch in scoring range can close before the next probe.
    // Price the release now, still comparing against the open lane.
    const bool CatchLook = Moved && P.Caught < T.Pass.ReturnLockS && Shot.Utility > 0 &&
        !Shot.Risk && !Contained && Guard.Size() >= T.Pass.OpenM;
    const bool Rhythm = Probe && (Pick || Moved) && !Contained && !Shot.Risk &&
        (Guard.Size() >= T.Pass.OpenM || Range <= T.Defense.HelpInM);
    const bool Chase = ChasingMultipleScores(M);
    const bool Shooting = FreeRim || (!Protect &&
        (Chase || CatchLook || Age >= T.Partner.AttackS || Push || Hurry || ResetPlay || Rhythm));
    const bool Window = Skill.Utility > 0 && !Skill.Risk &&
        Skill.Utility + T.Ability.SkillLossToleranceEV >= Shot.Utility;
    // Keep the raw pass value, sweep and return lock intact. Only compare
    // preferences after the handler has checked the uncontested release.
    const auto Bias = FPlayerTendency::Read(M,I);
    const bool Discretion = !Hurry && !FreeRim && !Transition(M) && !CatchLook && !Pass.Mandatory &&
        Range <= T.Partner.SetRangeM && (Shot.Utility <= 0 || Shot.Contested || Shot.Risk);
    const bool Creative=Bias.Hero && !FreeRim && !Hurry && !Pass.Mandatory && !Pass.Risk &&
        !Pass.Unsafe && Pass.ExchangeLane && Pass.Value>0 && (Pass.OpenPoints || Pass.Cut || Pass.ArcCatch);
    const float Price = Pass.Value * (Creative ? Bias.Hero->Feed : 1.f) +
        (Kick ? T.Pass.ValuePressure : !Moved && !Window ? T.Pass.ValueOpen : 0.f) +
        (Discretion ? Bias.FeedBonus(M,Pass) : 0.f);
    // Move the first clean catch before the shell can close. A planted
    // screen still belongs to the roller, so skip only to a free teammate.
    // With no pressure, advance while the wings run into scoring range.
    // An early exchange between two deep players spends the pass before
    // either player can finish. Breaks and help reads stay available.
    const bool Forming = Deep && Gap(Pass.End, R.Hoop) > S.OrdinaryThreeMaxM &&
        !Probe && !Transition(M) && !Chase &&
        !Pressure && !Sealed && !Contained && !Trap;
    const bool FirstLook = !Moved && !Forming && !Pass.Risk && !Push && !Hurry &&
        (Pass.Open || (Pressure && Ahead)) && (Ahead || Pressure || Pass.Cut || Sealed);
    // Reverse a stalled side to the other receiver. Keep a clean cut or
    // gather, and never throw straight back to the original passer.
    const bool EscapeSwing = (Contact.Attached() || (Pick && Sealed && Stalled)) &&
        Pass.Receiver != Roller && Pass.Receiver != Contact.Screener &&
        Gap(Pass.End, P.P) >= T.Partner.LaneClearM;
    const bool Reverse = !Push && !Hurry && !Protect && !Window && !CatchLook && !FreeRim &&
        Pass.Receiver != M.Passer && Pass.Open && !Pass.Risk &&
        (EscapeSwing || (Moved && !Probe && P.Caught >= T.Partner.SwingS &&
                         (Sealed || Contained || Pressure || Pass.Cut)));
    const bool Set = (Reverse || (Swing && (Probe || FirstLook))) &&
        (!Pick || Trap || Pass.Cut || (Pass.Open && Pass.Receiver != Roller));
    const double RetreatM = Gap(Pass.End, R.Hoop) - FMath::Max(Range, double(S.OrdinaryThreeMaxM));
    // A lone closeout can make a trailing runner look free just before
    // half court. Keep advancing unless the lead actually gains ground.
    // A trap, stalled dribble or urgent clock can still require an escape.
    const bool BackwardRelay = Deep && (P.P | R.Hoop) < 0 && (Pass.End | R.Hoop) < 0 &&
        RetreatM > 0 && !Probe && !Stalled && !P.DeadDribble && !Hurry && !LastTrip(M) && !Transition(M);
    const bool ReturnDeep = !Trap && !Pass.CreatesUltimate &&
        (BackwardRelay || (RetreatM > T.Pass.AheadM && !Pressure));
    const bool HalfCourt = Planned && !Chase && !Push && !ResetPlay && !Transition(M) &&
        !Trap && !Pass.OpenPoints && !Pass.PowerValue && Range > T.Defense.HelpInM;
    // Once the ball has swung, work the new angle instead of immediately
    // recycling it. A cut, pressure, a stalled lane or a scoring feed wins.
    const bool AfterSwing = HalfCourt && Call.Passes > 1 && !Pressure && !Kick && !Pass.CreatesUltimate;
    const bool Recycle = AfterSwing && !Reverse && !Pass.Cut && !Stalled && Age < T.Partner.AttackS;
    const bool CanPass = InTime && Pass.Value >= 0 && (Advance || Pass.Mandatory ||
        (!Hurry && !ReturnDeep && !Recycle));
    auto Send = [&]() {
        N.Edge.Pass = true;
        N.Edge.PassTarget = Pass.Receiver;
        N.Edge.Move = Unit(Pass.End - P.P);
        G.Outlet = Pass.Mandatory;
        if (G.Harness && G.Outlet)
            COURT_REPORT(TEXT("T3 outlet %.3f from=%d flight=%.3f risk=%.3f"), M.Live, I, Pass.Flight, Pass.Risk);
    };
    if (!Protect && !NeedThree && !Window && !FreeRim && !Trap && CanPass &&
        M.IsPlayer(Pass.Receiver) && M.A[Pass.Receiver].Route==ERoute::PostSeal &&
        Pass.ExchangeLane && !Pass.Unsafe && Pass.Risk<=T.Pass.MaxRisk*.5f && Range>4.5 &&
        !P.Hold && !P.Lay && !P.Committed && !R.Ultimate())
    {
        Send();
        return;
    }
    // Do not milk a perimeter mismatch until the emergency shot timer.
    // Prefer a clear drive against a small guard or a safe pass to a creator.
    if (InsideFirst(M,I) && M.InFrontcourt(P.P) && Range>4.5 && !Protect && !NeedThree &&
        !Pass.Mandatory && !Pass.CreatesUltimate && !Window && !Trap && !FreeRim &&
        Time>S.DesperationBelowS && !P.Hold && !P.Lay && !P.Committed && !R.Ultimate())
    {
        const auto& Mark=M.Data[ClosestRival(M,I,P.P)];
        if (!P.DeadDribble && D.CourtInches()-Mark.CourtInches()>=8 && !Sealed &&
            DriveToRim(R,N,T.DriveSpeed)) return;
        FDelivery Outlet;
        bool CoveredOutlet=false;
        float Best=-UE_BIG_NUMBER;
        for (int J:M.Teammates(I))
        {
            if (!M.CanReceive(J) || (J==M.Passer && P.Caught<T.Pass.ReturnLockS)) continue;
            const auto& Mate=M.Data[J];
            if (Mate.Handle<D.Handle+15 && !HasThreeRange(M,J) && Gap(M.A[J].P,R.Hoop)>4.5) continue;
            const auto Feed=R.DeliveryTo(J);
            // A reset is optional. A high handle rating cannot make a covered
            // receiver safe, even when their projected shot is valuable.
            const bool ResetLane=Feed.Open && Feed.Risk==0 && Mate.Handle>=D.Handle+15;
            if ((Feed.Value<0 && !ResetLane) || Feed.Unsafe || !Feed.ExchangeLane || !M.InFrontcourt(Feed.End) ||
                Time<=Feed.Flight+Reserve) continue;
            if (!Feed.Open || Feed.Risk>T.Pass.MaxRisk*.5f)
            {
                CoveredOutlet=true;
                continue;
            }
            const float Value=Feed.Value+.01f*Mate.Handle+Feed.OpenPoints;
            if (Value>Best) { Best=Value; Outlet=Feed; }
        }
        if (Best>-UE_BIG_NUMBER) { Pass=Outlet; Send(); return; }
        // Give the guard's return cut one catch-relative window. Recheck
        // the lanes every read without picking up the dribble.
        if (CoveredOutlet && !Hurry && !Push && !P.DeadDribble && !CatchLook && !Transition(M) &&
            Guard.Size()>T.Pass.PressureM && P.Caught<T.Partner.HoldS &&
            Time>S.BestLookByS+(T.Partner.HoldS-P.Caught) && !ClearRimRun(R))
        {
            N.Target=P.P;
            return;
        }
        if (!P.DeadDribble && DriveToRim(R,N,T.DriveSpeed)) return;
    }
    // The same target query serves a neutral rolling feed and an aimed cut.
    // Price only the receiver who will actually jump.
    if (!FreeRim && !Hurry && !Protect && !NeedThree && Roll.Free() && Gap(Roll.P, R.Hoop) < T.Partner.SetRangeM)
    {
        const V2 Aim = Unit(Roll.P - P.P);
        const int To = M.AlleyOopTarget(I, Roll.Route == ERoute::Roll ? V2::ZeroVector : Aim);
        // Price only a legal lob. Multiplying the rejection value (-1) by
        // a low lob tendency can otherwise beat two unavailable shots.
        const float Lob = To == Roller ? OopValue(R, A, To) : -1.f;
        if (Lob > 0 && Lob * Bias.LobScale() > FMath::Max(Shot.Utility, Skill.Utility))
        {
            N.Edge.Pass = N.Edge.Lob = true;
            N.Edge.PassTarget = To;
            N.Edge.Move = Aim;
            return;
        }
    }
    if (CanPass && !Protect && !NeedThree && !Pass.Mandatory && Pass.CreatesUltimate &&
        !Pass.Risk && FirstScoringFeed(M,Pass.Receiver))
    {
        Send();
        return;
    }
    if (Pass.Mandatory && !Protect && InTime)
    {
        if (Pass.Lob && M.Ready(I) && D.SkillKit() == "ishani_menon")
        {
            const auto Feed = R.DeliveryTo(Pass.Receiver, true);
            if (Feed.Mandatory && Feed.Risk <= Pass.Risk && Feed.Flight <= Pass.Flight)
            {
                N.Edge.Special = G.Outlet = true;
                N.Edge.PassTarget = Feed.Receiver;
                N.Edge.Move = Unit(Feed.End - P.P);
                return;
            }
        }
        Send();
        return;
    }
    if (R.Ultimate())
    {
        N.Edge.Ultimate = true;
        N.Edge.Move = Dir;
        return;
    }
    if (!FreeRim && Shot.Utility <= 0 && Skill.Utility <= 0 && PassAheadUnderPressure(R, N.Edge))
        return;
    // With the game clock first, take a reachable winner or tie now.
    // If neither is ready, keep looking for an outlet or an inside lane.
    if (DownTwo)
    {
        const bool PreferSkill = Skill.Utility > 0 && (Shot.Utility <= 0 || Skill.Points > Shot.Points ||
            (Skill.Points == Shot.Points && Skill.Utility > Shot.Utility));
        const auto &Look = PreferSkill ? Skill : Shot;
        if (Pass.OpenPoints > (Look.Utility > 0 ? Look.Points : 0) && Pass.Value >= 0 &&
            Pass.LiveLane && !Pass.Unsafe)
        {
            Send();
            return;
        }
        if (Look.Utility > 0)
        {
            N.Edge = Look.Cmd;
            N.Hold = Look.Hold;
            return;
        }
    }
    // When the shot clock covers regulation, keep the ball in space.
    // Preserve clean finishes and mandatory feeds, but do not initiate a
    // new scoring sequence by sending a safe handler back into traffic.
    if (Protect && !FreeRim && !Window && !Pressure && !Contained && !Trap)
    {
        N.Target = P.P;
        return;
    }
    // A lateral kick-out can beat the clock even when it gains no ground.
    // DeliveryTo applies the return lock and reserves the catch and release.
    const bool LateKick = MinPoints && !FreeRim && Pass.Value >= 0 && Pass.OpenPoints >= MinPoints;
    const bool Better = Price > FMath::Max(Shot.Utility, Skill.Utility);
    const bool Create = Pass.CreatesUltimate && (!M.EarnedSpecials() || Better);
    // Draw the point guard onto the arriving screen. Keep a live dribble
    // across the top, leaving room to turn the corner when the roller plants.
    // A trap, scoring feed or short clock always beats the setup.
    // Charge only the decision to keep bouncing. A shot, a legal move and
    // a released pass have their own risks. A worse passing lane is never
    // promoted by the defender's strip chance.
    const bool Exposed = PlainRisk > 0 && !Protect && !Hurry && !Push && !FreeRim;
    const bool Pickup = Exposed && CanPass && Pass.Open && Pass.LiveLane && !Pass.Risk &&
        !Pass.Unsafe && !Window && !CatchLook &&
        Pass.Value >= FMath::Max(Shot.Utility,Skill.Utility) &&
        Price >= (1-PlainRisk)*B.ValueReset;
    if (Pickup)
    {
        Send();
        return;
    }
    const bool Build = !Exposed && HalfCourt && !Hurry && !Protect && !FreeRim && !Window && !CatchLook && !Create &&
        Range <= T.Partner.SetRangeM + T.Partner.SpaceM &&
        Age < T.Partner.AttackS && M.Live > N.AdvantageUntil;
    if (Build && Roll.Route == ERoute::Approach && Roll.RouteTime > 0 && Contact.Guard < 0 &&
        Guard.Size() <= T.Partner.SpaceM && (Guard | Dir) > 0 && (Sealed || Contained || Pressure))
    {
        const double Hip = (Roll.P - P.P) | SideDir;
        const V2 At = M.Bound(P.P + SideDir * FMath::Sign(Hip) * T.Partner.ScreenSideM -
                              Dir * FMath::Max(0., T.Pass.PressureM - Guard.Size()));
        if (Gap(At, P.P) > T.Decision.ArrivalM && !BlockedDrive(R, At))
        {
            N.Target = At;
            return;
        }
    }
    // After an entry and a swing, a short pause alone is no reason to
    // pass again. Keep probing unless pressure or a scoring read changes.
    const bool KeepProbing = AfterSwing && !Probe;
    const bool Distribute = !FreeRim && (Set || (Kick && Swing) || (Stalled && Pass.Open && !KeepProbing)) &&
        ((!Shooting && !Window) || Better);
    if (LateKick || (CanPass && (Advance || ResetOutlet || Create || Distribute)))
    {
        Send();
        return;
    }
    // Get across half court before probing laterally for a set. Keep
    // the ordinary swept shoulder and braking reads against an early press.
    // Routine pace must yield to a final-possession sprint or an escape.
    // Keep the new angle through its hold even after progress resumes.
    if (!Protect && !Hurry && !Push && !Stalled && N.EscapeUntil <= M.Live &&
        !FreeRim && !P.DeadDribble && (P.P | R.Hoop) < 0 &&
        Shot.Utility <= 0 && Skill.Utility <= 0 && !Transition(M))
    {
        if (!Sealed && DriveApproachSpeed(M, N, P.P, Dir, M.Speed(I, false)) >= T.DriveSpeed)
        {
            N.Target = R.Hoop;
            return;
        }
        if (DriveToRim(R, N, T.DriveSpeed))
            return;
    }
    // Escape pressure before a final-clock gather. A covered teammate
    // can still catch safely inside scoring range. Keep the swept-hand,
    // return-lock and turn + flight + read + release checks in DeliveryTo.
    const bool NoLook = Shot.Utility <= 0 && Skill.Utility <= 0;
    const bool Outside = M.BeyondThree(Range, P.P.Y);
    const float LastRead = T.ReadTime + S.LastReleaseBufferS + T.Decision.PerceptionS;
    const bool FinalAdvance = LastTrip(M) && Need >= 0 && Need <= T.Outside && Deep && Hurry;
    const bool Pressed = !NeedThree && (Pressure || Contained || Sealed) && (Hurry || (Probe && Stalled));
    // PlayAdvantage yields at desperation. Keep the safe outlet read
    // through that handoff while the sideline screen still holds.
    const bool ScreenExit = !LastTrip(M) && Contact.Won && Time <= S.DesperationBelowS &&
        FMath::Abs(P.P.Y) >= T.Width * .5 - T.Gap;
    const bool LastKick = (Push || ScreenExit) && !NeedThree && Outside && Time > LastRead && (Pressure || Contained);
    if (!Protect && !FreeRim && NoLook && ((Pressed && Time > S.DesperationBelowS) || FinalAdvance || LastKick))
    {
        auto ReliefPass = [&](const FDelivery &Feed) {
            if (Feed.Value < 0 || !Feed.LiveLane || Feed.Unsafe)
                return false;
            const double EndRange = Gap(Feed.End, R.Hoop);
            // DeliveryTo also prices a running relay when the carrier
            // cannot get inside in time. Never settle for a two down three.
            if (EndRange > S.OrdinaryThreeMaxM)
                return FinalAdvance && Push && !NeedThree && Feed.Risk <= T.Pass.MaxRisk &&
                    EndRange + T.Pass.AheadM < Range;
            if (NeedThree && !M.BeyondThree(EndRange, Feed.End.Y))
                return false;
            if (!FinalAdvance && Time <= S.DesperationBelowS && !OpenOutlet(M, Feed.Receiver))
                return false;
            // DeliveryTo has already screened the catch and every swept
            // interception. Spend the normal pass budget only on an advance.
            return !Feed.Risk || (FinalAdvance && EndRange + T.Pass.AheadM < Range && Feed.Risk <= T.Pass.MaxRisk);
        };
        if (!ReliefPass(Pass))
            for (int J : M.Teammates(I))
                if (J != Pass.Receiver)
                {
                    const auto Other = R.DeliveryTo(J);
                    if (ReliefPass(Other))
                    {
                        Pass = Other;
                        break;
                    }
                }
        if (ReliefPass(Pass))
        {
            Send();
            return;
        }
        const bool GetInside = Push && !NeedThree;
        if (FinalAdvance && Time > (GetInside ? LastRead : S.DesperationBelowS) &&
            ClearPress(R, N, Guard, GetInside))
            return;
        if (!FinalAdvance && Outside && !P.DeadDribble && DriveToRim(R, N, M.Speed(I, true)))
            return;
    }
    // Change the passing angle against a set shell. Keep making progress
    // under a high press while the second outlet moves into space.
    if (!Exposed && !Probe && !Chase && !Push && !Hurry && !ResetPlay && !FreeRim && !Pick && !Transition(M) &&
        !Window && !CatchLook && !Reverse)
    {
        const bool Packed = Planned && !Pressure && !Trap && Range > T.Defense.HelpInM &&
            Range <= S.OrdinaryThreeMaxM && (Sealed || Contained || !M.Open(I));
        const bool Press = Range > T.Partner.SetRangeM && (Pressure || Sealed);
        if (Packed || Press)
        {
            const V2 Base = Packed ? R.Hoop - Dir * T.Partner.SetRangeM : P.P + Dir * T.Pass.AheadM;
            const V2 At = M.Bound(Base + SideDir * FMath::Sign(Away) * T.Partner.LaneClearM);
            if (Gap(At, P.P) > T.Decision.ArrivalM && !BlockedDrive(R, At))
            {
                N.Target = At;
                return;
            }
        }
    }
    // Use the last available strides to get into range on either clock.
    // RedirectDrive steers around a set hip and can still find a safe outlet.
    // On a live dribble the next decision takes one tick. The clock
    // already accounts for perception, and there is no catch to wait for.
    if (NeedThree && NoLook && !P.DeadDribble && Time <= S.DesperationBelowS && Time > LastRead &&
        Range > ThreeTargetRange(M) && Range <= S.OrdinaryThreeMaxM)
    {
        FCommands Press;
        Press.Shoot = true;
        const auto Pull = R.Look(Press);
        if (Pull.Hopeless && Time > Pull.Release + T.Decision.ReleaseMarginS + 1 / T.Decision.Hz)
        {
            const V2 Arc = R.Hoop - Dir * ThreeTargetRange(M);
            const double Side = Shade > 0 ? -1. : 1.;
            for (double Offset : {0., Side, -Side})
            {
                const V2 At = M.Bound(Arc + SideDir * (Offset * T.Partner.LaneClearM));
                if (Gap(At, R.Hoop) >= Range || !M.BeyondThree(Gap(At, R.Hoop), At.Y) ||
                    Gap(At, P.P) <= T.Decision.ArrivalM || BlockedDrive(R, At))
                    continue;
                N.Target = At;
                N.Run = N.Urgent = true;
                return;
            }
        }
    }
    // Crossing the maximum three-point radius does not make a jumper
    // viable. Keep attacking while the clock still permits a short release.
    // The handler knows her own stride now. An existing downhill dribble
    // needs one more decision interval, not another catch perception delay.
    // Keep the entire shot input and release buffer on the next read.
    const float NextPress = T.ReadTime + S.LastReleaseBufferS + 1.f / T.Decision.Hz;
    if (!LastTrip(M) && Time <= LastRead && Time >= NextPress && Outside && NoLook &&
        !P.DeadDribble && (P.Velocity | Dir) >= T.DriveSpeed &&
        Range <= S.OrdinaryThreeMaxM && DriveToRim(R, N, M.Speed(I, true)))
        return;
    const bool DeniedJumper = !NeedThree && Time <= S.DesperationBelowS && Time > LastRead &&
        Outside && NoLook;
    // Advance out of the backcourt in a tie or down multiple scores.
    // A failed down-two search must not fall through to a forced heave.
    const bool ChaseToHorn = Deep && LastTrip(M) && (Need > T.Outside || Need == 0);
    // By the last read the scoring pass and downhill stride have had
    // priority. A non-shooter can now beat either horn from the arc.
    const bool LastHeave = Outside && NoLook && !HasThreeRange(M,I) &&
        Time < S.DesperationBelowS && Time <= LastRead;
    const bool KeepBall = DownTwo && Time <= S.DesperationBelowS && !LastHeave;
    if (KeepBall || DeniedJumper || (ChaseToHorn && !LastHeave) || (Deep && (Push || Hurry) && Time > LastRead))
    {
        // Race the closing guard before braking uses up the final stride.
        if ((KeepBall && P.DeadDribble) || !DriveToRim(R, N, M.Speed(I, true)))
            N.Target = P.P;
        return;
    }
    if (Time <= S.DesperationBelowS)
    {
        // Prefer the best priced press, including a shorter gather when
        // the neutral lay would miss the deadline.
        // On a recovered ball under the basket, keep the short neutral
        // gather if the alternative is a below-floor retreat. A long Euro
        // that cannot finish still yields to the priced step-back.
        if (M.BlockedAttempt && Range < T.Under && Time < S.DesperationBelowS &&
            Shot.Finish == EFinish::StepBack && Shot.EV < Shot.Floor && Skill.Utility <= 0)
        {
            FCommands Press;
            Press.Shoot = true;
            const auto Lay = R.Look(Press);
            if (Lay.Cmd.Shoot && Lay.Finish == EFinish::Lay && !Lay.Hopeless && Lay.EV > 0 &&
                Lay.Release + T.Decision.ReleaseMarginS <= Time)
            {
                N.Edge = Lay.Cmd;
                N.Hold = Lay.Hold;
                return;
            }
        }
        const bool PreferSkill = Skill.Utility > 0 && (Shot.Utility <= 0 ||
            (NeedThree && Shot.Points != Skill.Points ? Skill.Points > Shot.Points :
             Skill.Utility > Shot.Utility));
        const auto &Look = PreferSkill ? Skill : Shot;
        if (Look.Utility > 0 && !Look.Hopeless && Look.Release + T.Decision.ReleaseMarginS <= Time)
        {
            N.Edge = Look.Cmd;
            N.Hold = Look.Hold;
        }
        else
        {
            // The possession clock also permits a last press beyond the
            // ordinary distance or probability limit for any shooter.
            if (LastHeave || ((M.Clock < M.Time) && Time <= LastRead))
            {
                FCommands Press;
                Press.Shoot = true;
                const auto Last = R.Look(Press, T.ReadTime);
                if (Last.Cmd.Shoot && Last.Points > 0 &&
                    Last.Release + T.Decision.ReleaseMarginS <= Time)
                {
                    N.Edge = Last.Cmd;
                    N.Hold = Last.Hold;
                    return;
                }
            }
            if (P.DeadDribble || !DriveToRim(R, N, M.Speed(I, true)))
                N.Target = P.P;
        }
        return;
    }
    FLane Best, Old, Opening, Escape, Pop, LaunchLane, RimLane, EuroLane;
    const float RimFuel = RimReserve(M, I);
    // Vary comparable entries against set pressure, never a transition
    // outlet. Keep the actual EV for the shot and pass comparison.
    const bool Reroute = !Transition(M) && A.EntryId[I] != M.Id && Range <= T.Shot.OrdinaryThreeMaxM &&
        (Stalled || (Pressure && M.Charge(I,true) >= M.ChargeCost(I,true) * T.Ability.PrimeFraction));
    auto EntryValue = [&](const FLane &Lane) {
        const bool Repeat = Reroute && A.EntrySide[I] * Lane.Target.Y > T.Decision.ArrivalM;
        const bool Flank = !Turn && !Hurry && !Transition(M) && !M.Audit.Help.HelpedDrive &&
            Range <= T.Partner.SetRangeM && Gap(Lane.Target,R.Hoop) <= M.DunkLimits.RimAttackM &&
            Book::KeepsFlank(P.P-R.Hoop,Lane.Target-R.Hoop);
        return Lane.Value - (Repeat ? T.Decision.SwitchGain : 0.f) + (Flank ? Book::EntryTie : 0.f);
    };
    for (int K = 0; K < B.AnglesDeg.Num() + 2; ++K)
    {
        auto L = R.Lane(K);
        if (L.Index < 0 || BlockedDrive(R, L.Target))
            continue;
        const V2 Direction = Unit(L.Target - P.P);
        const double Speed = M.Speed(I, L.Sprint);
        const double Pace = DriveApproachSpeed(M, N, P.P, Direction, Speed);
        if (Pace <= UE_SMALL_NUMBER)
            continue;
        L.Value -= B.ValueProgress * (1. - Pace / Speed);
        if (Turn)
        {
            if ((Direction | Dir) > 0 && (Direction | SideDir) * Away > 0)
                L.Value += B.ValueScreen;
            else if (L.Screen)
                L.Value -= B.ValueScreen;
        }
        if (K == N.Angle)
            Old = L;
        if (Best.Index < 0 || EntryValue(L) > EntryValue(Best))
            Best = L;
        if (L.Value > EuroLane.Value && EuroApproach(R, L, Shot))
            EuroLane = L;
        // Evaluate both gathers on the same clock, sprint cost and moving help.
        const double GatherRange = Gap(L.Target, R.Hoop);
        const bool InBand = (D.SkillKit() == "val_kovacs" && GatherRange <= D.SignatureValue) ||
                            (D.Id == "tala_dizon" && Range > 5 && GatherRange >= 2.5 && GatherRange <= 5) ||
                            (D.SkillKit() == "sina_taufa" && Range > 4.5 && GatherRange <= 4.5);
        const bool PriceSkill = InBand && M.Ready(I) && Skill.Utility < 0 && L.Value > LaunchLane.Value;
        const bool PriceDunk = GatherRange <= T.DunkRadius &&
            GatherRange + T.Decision.ArrivalM < Range &&
            (Range > T.DunkRadius || (!Shot.Cmd.Turbo && Shot.Utility < T.Inside));
        if (PriceDunk || PriceSkill)
        {
            FMatch End = M;
            End.A[I].P = L.Target;
            End.A[I].Velocity = Unit(L.Target - P.P) * Speed;
            if (L.Sprint && !P.Hot)
                End.A[I].Fuel -= T.Decision.RolloutS * T.SprintCost;
            End.Clock -= T.Decision.RolloutS;
            End.Time -= T.Decision.RolloutS;
            for (int J : M.RivalOrder(I))
                for (float Left = T.Decision.RolloutS; Left > UE_SMALL_NUMBER;)
                {
                    const float Dt = FMath::Min(Left, 1 / T.Verification.SimulationHz);
                    Project(End, J, End.A[J], Dt);
                    Left -= Dt;
                }
            if (PriceDunk)
            {
                FCommands Gather;
                Gather.Move = Unit(R.Hoop - L.Target);
                Gather.Shoot = Gather.Turbo = true;
                const auto Kind = End.Choose(I, Gather);
                auto Finish = FPlanRead(End, I).Look(Gather);
                Finish.Utility -= B.DriveTimeCost * T.Decision.RolloutS;
                if (Kind != EFinish::Auto && Kind != EFinish::Power)
                    Finish.Utility = -1;
                if ((Kind == EFinish::Auto || End.A[I].Hot || End.A[I].Fuel >= RimFuel) &&
                    Finish.Utility > 0 && !Finish.Risk &&
                    Finish.Utility > RimLane.Value && Finish.Utility >= FMath::Max3(Shot.Utility, Skill.Utility, Pass.Value))
                {
                    RimLane = L;
                    RimLane.Value = Finish.Utility;
                }
            }
            if (PriceSkill)
            {
                auto Finish = FPlanRead(End, I).BestShot(true);
                if (Finish.Utility > 0 && !Finish.Risk && Finish.EV + T.Ability.SkillLossToleranceEV >= Shot.EV)
                    LaunchLane = L;
            }
        }
        // Escape along a swept lane, away from the defender who stopped progress.
        if (Stalled && !ResetPlay && L.Index >= 0 && Gap(L.Target, N.LastLane) > T.Pass.AheadM &&
            (!N.Escapes || Gap(L.Target, N.Tried[0]) > T.Pass.AheadM) &&
            Gap(L.Target, R.Hoop) <= N.BestRange + B.FullSpaceM)
        {
            float Space = Gap(L.Target, M.A[ClosestRival(M, I, L.Target)].P);
            L.Value = FMath::Min(Space, B.FullSpaceM) + FMath::Abs(Unit(L.Target - P.P) | Across(Dir));
            if (L.Value > Escape.Value)
                Escape = L;
        }
        // Do not take a second run at the same help. A lateral retreat
        // towards the arc can create a short release or a feed to the cut.
        if (M.BlockedAttempt && L.Index >= 0 && Range < T.Arc && Time > Reserve + T.Decision.RolloutS)
        {
            const double End = Gap(L.Target, R.Hoop);
            const double Space = Gap(L.Target, M.A[ClosestRival(M, I, L.Target)].P);
            const double Gain = FMath::Min(End, double(T.Arc)) - Range;
            if (Gain > 0 && End <= S.OrdinaryThreeMaxM)
            {
                auto Option = L;
                Option.Value = Gain + FMath::Min(Space, double(B.FullSpaceM));
                if (Option.Value > Pop.Value)
                    Pop = Option;
            }
        }
        // Check every legal angle for a viable charged approach, including
        // a second-best ordinary lane which avoids a visible strip.
        if (L.Index >= 0 && L.Value > Opening.Value && M.CanAfford(I,true) && D.UltimatePrimary == "PartnerMonsterDunk" &&
            Gap(L.Target, R.Hoop) >= D.UltimateMinM && Gap(L.Target, R.Hoop) <= D.UltimateMaxM)
        {
            FMatch End = M;
            End.Audit.SampleAge = 0;
            End.A[I].P = L.Target;
            if (FPlanRead(End, I).Ultimate())
                Opening = L;
        }
    }
    if (Best.Index >= 0)
    {
        N.Repeats = Gap(N.LastLane, Best.Target) < T.Decision.ArrivalM ? N.Repeats + 1 : 0;
        N.LastLane = Best.Target;
    }
    // Left Margin is a reposition, not a forced shot. A closing defender
    // can make the step useful even when the follow-up needs another read.
    bool ReadStep = false;
    if (D.Id == "camille_laurent" && M.Ready(I) && Range > T.Arc && Range <= D.SignatureRadiusM &&
        Time > S.DesperationBelowS && !P.Exposed && Shot.Utility < 0 && !P.ReadTimer)
    {
        V2 End = P.P - Unit(P.Face + Across(P.Face)) * .8;
        auto Nearest = [&](V2 At) {
            return Gap(At, M.A[ClosestRival(M, I, At)].P);
        };
        ReadStep = End == M.Bound(End) && Nearest(P.P) <= T.Partner.SpaceM &&
                   Nearest(End) > Nearest(P.P) + T.Decision.ArrivalM &&
                   Gap(End, R.Hoop) <= S.OrdinaryThreeMaxM;
        for (int J : M.RivalOrder(I))
            ReadStep &= LineGap(M.A[J].P, P.P, End) > T.Gap;
    }
    bool Exit = D.Id == "ji_yeon_park" && M.Ready(I) && Best.Index >= 0 &&
                Gap(P.P, M.A[P.Mark].P) < T.TargetRangeM &&
                FMath::Abs(Unit(Best.Target - P.P) | Across(P.Face)) >= T.InputMin;
    bool NewWindow = M.TeamSize != 3 && G.Harness && A.SkillId[I] != M.Id &&
                     (Skill.Cmd.Special || Exit || ReadStep ||
                      (D.SkillKit() == "val_kovacs" && M.Ready(I) && Best.Index >= 0 &&
                       Gap(Best.Target, R.Hoop) <= D.SignatureValue));
    if (G.Harness)
    {
        if (NewWindow)
            A.Skill(I, M.Id);
        if (Pass.Unsafe && A.UnsafeOwner != I)
            ++A.Unsafe;
        A.UnsafeOwner = Pass.Unsafe ? I : -1;
    }
    auto Take = [&](const FLook &L) {
        if (!ResetPlay && !Stalled && DriveToSignature(R, L, N))
            return;
        N.Edge = L.Cmd;
        N.Hold = L.Hold;
    };
    // A possession already covers the horn. Keep an uncontested finish
    // but avoid giving the opponent a return trip for a contested jumper.
    if (Protect && !FreeRim && !Window && !Exit)
    {
        if (Pressure && Pass.Open && !Pass.Risk && InTime && Pass.Value >= 0)
            Send();
        else if (Pressure && Escape.Index >= 0)
            N.Target = Escape.Target;
        else
            N.Target = P.P;
        return;
    }
    if (Window && !NeedThree && (!Protect || FreeRim))
    {
        Take(Skill);
        return;
    }
    // A threatened closeout can be worth selling once per pull-up.
    if (!ResetPlay && !P.Exposed && N.FakeMark < 0 && !Protect && !Pick && !Hurry)
    {
        const int J = PumpTarget(M);
        // A new pull-up after creating separation is a separate look even if
        // the on-ball defender stayed attached throughout the move.
        const bool NewCloseout = N.LastPressure < 0 || M.Live - N.LastPressure > T.Decision.MinHoldS ||
            Gap(P.P, N.PullUpSpot) >= T.Separate;
        if (J >= 0)
            N.LastPressure = M.Live;
        if (J >= 0 && NewCloseout && CanChallenge(M, J))
        {
            N.PullUpSpot = P.P;
            const auto &Bite = T.Defense;
            const bool Fresh = M.Data[J].Power >= Bite.FakePower && M.A[J].Fuel >= Bite.FakeFreshFuel;
            // After a recent swat the next jump already incurs a stack.
            // Prefer exploiting that recovery to spending time on another fake.
            const bool Winded = Tired(M, J) || M.A[J].Blocks.Next(M.Live, M.Legs) > 0;
            const float Chance = (Bite.FakeChance + (Fresh ? Bite.FakePowerBonus : 0.f)) *
                                 (Winded ? Bite.FakeTiredScale : 1.f);
            if (PumpRoll(G, I, Chance))
            {
                N.Edge.Shoot = N.FollowFake = true;
                N.Edge.ContextFamily = SigMoves::EFamily::PumpFake;
                N.FakeMark = J;
                N.Hold = Bite.FakeHoldS;
                // Both players need their perception interval, and the defender
                // can start her jump on the following decision tick.
                N.ReadBiteAt = M.Live + N.Hold + 2 * T.Decision.PerceptionS + 1 / T.Decision.Hz;
                return;
            }
        }
    }
    if (N.FollowFake && P.Free())
    {
        N.FollowFake = false;
        if (Time > Reserve)
        {
            const bool Jumped = M.A[N.FakeMark].Air > 0;
            if (Jumped && Range > T.DunkRadius && Best.Index >= 0 && Gap(Best.Target, R.Hoop) < Range)
            {
                N.Target = Best.Target;
                N.Run = N.FollowFake = true;
                return;
            }
            if ((!Jumped && M.Live < N.ReadBiteAt) || (Jumped && !Shot.Cmd.Turbo && Range > T.BigRadius))
            {
                N.FollowFake = true;
                return;
            }
            if (Shot.Utility > 0 && !Shot.Risk)
            {
                Take(Shot);
                return;
            }
        }
    }
    // Compare legal alternatives in expected points. An approach keeps
    // possession, so a move contributes its incremental value over that lane.
    FIntent Move = N;
    float MoveEV = -1;
    const float PassEV = CanPass && Swing && Probe ? Price : -1.f;
    // A clean signature creates space and meter. Keep its setup value
    // bounded by the same skill budget as the late-clock planner.
    const float SkillEV = Skill.Utility > 0 && !Skill.Risk ?
        Skill.Utility + T.Ability.SkillLossToleranceEV : Skill.Utility;
    const float KeepEV = FMath::Max3(Shot.Utility, SkillEV, PassEV);
    // An open shooting lane can be worth keeping through a pull-up.
    // Weight the approach by the ratings that can convert it into points.
    const float DriveFit = (B.FinishWeight * (D.InsideShot() - D.BestJumper()) +
                            B.PowerWeight * FMath::Max(0, D.Power - D.BestJumper())) / T.Decision.RatingScale +
        (!Hurry && !FreeRim && !Pass.Mandatory && Best.Index >= 0 && Gap(Best.Target,R.Hoop) < Range ?
            Bias.DriveBias(Sealed || Contained || Trap) : 0.f);
    const float LaneEV = FMath::Max3(B.ValueReset, Best.Value * (1 + DriveFit), RimLane.Value);
    const bool FreeChoice = !Protect && !NeedThree && !N.FollowFake && !ResetPlay && Time > Reserve;
    if (FreeChoice && !Pick && !Hurry && !FreeRim && !CatchLook && !Pass.Mandatory &&
        (!Stalled || KeepEV < 0 || (P.Stationary >= T.Decision.MinHoldS && !Pass.Open && !N.Crosses)))
    {
        FLane Approach = Best;
        Approach.Value *= 1 + DriveFit;
        if (Dribble(R, Move, Shot, Approach, &MoveEV) && MoveEV > 0)
            MoveEV *= Bias.MoveScale();
    }
    if (Exit && !NeedThree && (Protect || (!Pass.CreatesUltimate && Shot.Utility < 0)) &&
        Time > Reserve + T.CrossTime && (Protect || Pressure || Contained || Stalled) &&
        TrioSkills::ResolveTarget(M, {TrioSkills::EEvent::FalseExit, I, P.Mark, M.Team, M.Id}) == P.Mark)
    {
        N.Edge.Special = true;
        N.Edge.Move = Unit(Best.Target - P.P);
    }
    else if (FreeChoice && MoveEV > FMath::Max(KeepEV, LaneEV))
        N = Move;
    else if (FreeChoice && Shooting && !Stalled && KeepEV >= LaneEV && KeepEV > 0)
    {
        if (PassEV > FMath::Max(Shot.Utility, SkillEV))
            Send();
        else if (SkillEV > Shot.Utility)
            Take(Skill);
        else if (Hurry || !R.ShortenThree(Shot, N.Target))
            Take(Shot);
    }
    else if (EuroLane.Index >= 0 && !Protect && !NeedThree && !Stalled && !N.FollowFake &&
             !Pass.CreatesUltimate && !Pass.Open && Skill.Utility <= 0 && Shot.Utility <= 0)
    {
        N.Target = EuroLane.Target;
        N.Run = EuroLane.Sprint;
        N.Angle = EuroLane.Index;
    }
    else if (RimLane.Index >= 0 && !Pass.CreatesUltimate && !NeedThree && !Stalled && !ResetPlay &&
             Time > T.Decision.RolloutS + Reserve)
    {
        N.Target = RimLane.Target;
        N.Run = RimLane.Sprint;
    }
    else if (ReadStep && !Pass.CreatesUltimate && Time > Reserve + T.Decision.MinHoldS)
        N.Edge.Special = true;
    else if (RimFuel > 0 && Range <= T.DunkRadius && Shot.Cmd.Turbo && Shot.Utility > 0 &&
             !Shot.Risk && !NeedThree && !Pass.CreatesUltimate && Shot.Utility >= Skill.Utility)
        Take(Shot);
    else if (D.SkillKit()=="val_kovacs" && Skill.Utility>0 && Skill.Risk==0 && !NeedThree)
        Take(Skill);
    else if (LaunchLane.Index >= 0 && !NeedThree && !Stalled && !Pass.CreatesUltimate &&
             Time > T.Decision.RolloutS + Reserve && !M.BlockedAttempt)
    {
        N.Target = LaunchLane.Target;
        N.Run = LaunchLane.Sprint;
    }
    else if (Shooting && Stalled && Shot.Utility > 0 && !Shot.Risk && !NeedThree)
        Take(Shot);
    else if (M.BlockedAttempt && Pop.Index >= 0 && Shot.Utility < 0 && Skill.Utility < 0)
    {
        N.Target = Pop.Target;
        N.Run = true;
    }
    // Use the clear lateral lane before retreating. Gameplay binds the
    // facing mark on press. Never spend on a fallen or switched-away guard.
    else if (Exit && !NeedThree && !ResetPlay && !Pass.CreatesUltimate &&
             Shot.Utility < 0 && Skill.Utility <= 0 && Time > Reserve + T.CrossTime &&
             TrioSkills::ResolveTarget(M, {TrioSkills::EEvent::FalseExit, I, P.Mark, M.Team, M.Id}) == P.Mark)
    {
        N.Edge.Special = true;
        N.Edge.Move = Unit(Best.Target - P.P);
    }
    else if (N.EscapeUntil > M.Live && Time > S.DesperationBelowS &&
             Gap(P.P, N.Escape) > T.Decision.ArrivalM && Shot.Utility < 0 && !Pick && !BlockedDrive(R, N.Escape))
    {
        N.Target = N.Escape;
        // A lateral escape can skim the pull-up limit. Carry the quick
        // release inside the arc-distance gate by a steering margin.
        if (P.ReadTimer && Range > S.OrdinaryThreeMaxM &&
            Range <= S.OrdinaryThreeMaxM + T.Decision.ArrivalM)
            N.Target = M.Bound(N.Target + Dir * T.Decision.ArrivalM);
        N.Run = true;
    }
    else if (Stalled && !Pick && !ResetPlay && Time > S.DesperationBelowS + Reserve && Shot.Utility < 0)
    {
        // Retain the best range and both failed targets for this touch.
        // A blocked search also consumes a try, so it cannot loop forever.
        N.Tried[N.Escapes++] = Escape.Index >= 0 ? Escape.Target : P.P;
        if (Escape.Index >= 0)
        {
            N.Target = N.Escape = Escape.Target;
            N.EscapeUntil = M.Live + T.Decision.MinHoldS;
            N.Angle = Escape.Index;
            N.Run = true;
        }
        // Support reads the escape count. Keep all route changes there.
        if (G.Harness)
            A.Event(M, I, TEXT("STALL"), Pressure ? TEXT("pressure") : TEXT("reset"), Range, Time);
    }
    else if (Opening.Index >= 0 && Time > D.UltimateTellS + T.Decision.RolloutS && !NeedThree)
    {
        N.Target = Opening.Target;
        N.Run = Opening.Sprint;
    }
    else if (M.TeamSize != 3 && M.CanAfford(I,true) && D.UltimatePrimary == "ApexThree" && P.Caught > D.UltimateCatchS && CanPass && Pass.Open &&
             Pass.Risk == 0 && Time > D.UltimateTellS + Pass.Flight * 2 + T.Pass.ReturnLockS &&
             Gap(P.P, R.Hoop) <= D.SignatureRadiusM + T.Partner.SpaceM && Shot.Utility < 0)
        Send();
    else if (Shooting && Skill.Utility > 0 && Skill.EV + T.Ability.SkillLossToleranceEV >= Shot.EV &&
             (!NeedThree || Skill.Points == T.Outside || Time < S.DesperationBelowS))
        Take(Skill);
    else
    {
        bool Tie = LastTrip(M) && Time <= S.LateGameS && !Need && M.Time > Shot.Release + S.LastReleaseBufferS &&
                   Shot.Risk == 0;
        bool Urgent = Hurry || (Push && Need > T.Outside);
        bool Attempt =
            Shooting && Shot.Utility >= 0 && (!NeedThree || Shot.Points == T.Outside || Time < S.DesperationBelowS);
        const float Drive = LaneEV;
        const bool Clean = !Shot.Risk && !Pass.CreatesUltimate &&
                           (Shot.Utility >= Drive || Best.Index < 0 || Stalled);
        if (Attempt && (!Tie || ResetPlay) && (Urgent || Clean || ResetPlay ||
            (Shot.Utility >= Drive && Shot.Utility >= Pass.Value)))
            Take(Shot);
        else if (PassEV > Drive && (Pass.Open || Pass.Cut || PassEV > Shot.Utility) && !Tie)
            Send();
        else if (Attempt && Tie && Gap(P.P, M.A[P.Mark].P) > T.HandRange)
            N.Target = P.P;
        else
        {
            if (!Exposed && !Hurry && !Push && !Chase && !Probe && !Pick && !FreeRim && Range > T.Defense.HelpInM)
            {
                const V2 Slot = R.Hoop - Unit(R.Hoop) * (T.Partner.SetRangeM - T.Decision.ArrivalM) -
                                V2(0, Call.Side * T.Partner.ScreenSideM);
                if (!BlockedDrive(R, Slot) && (Gap(Slot, P.P) <= T.Decision.ArrivalM ||
                    DriveApproachSpeed(M, N, P.P, Unit(Slot - P.P), T.DriveSpeed) >= T.DriveSpeed))
                {
                    N.Target = Slot;
                    return;
                }
            }
            if (!Turn && Old.Value >= B.ValueReset &&
                (M.Live - N.Since < T.Decision.MinHoldS || Best.Value <= Old.Value + T.Decision.SwitchGain) &&
                !Urgent)
                Best = Old;
            if (Best.Index != N.Angle)
            {
                N.Angle = Best.Index;
                N.Since = M.Live;
            }
            // A full rollout can fail in traffic. Give RedirectDrive the
            // intended direction so it can try the short shoulder step.
            N.Target = Best.Index >= 0 ? Best.Target : Sealed ? R.Hoop : P.P;
            N.Run = Best.Sprint;
            N.Urgent = Transition(M) || Urgent;
            if (!Pick && !Urgent && !Push && Contained && Range > T.Partner.SetRangeM &&
                Best.Index >= 0 && ((Best.Target - P.P) | Dir) <= UE_KINDA_SMALL_NUMBER)
            {
                N.Escape = Best.Target;
                N.EscapeUntil = M.Live + T.Decision.RolloutS;
            }
            auto &Q = M.A[P.Mark];
            G.Evading = Q.Plant >= T.PlantTime && LineGap(Q.P, P.P, R.Hoop) < T.Gap + B.PlantBufferM &&
                        Best.Index > 0;
            float Chance = 0, StepLength = 0;
            const bool StepKit = D.ReplacesMove == "Crossover:StepBack" && Range > 3. &&
                P.MoveLedger.Last != SigMoves::FMoveLedger::Key(SigMoves::EFamily::Dribble, SigMoves::ETake::Back) &&
                HandleSpot(R).Spot == SigMoves::ESpot::Perimeter;
            float StepLoss = 0;
            if (StepKit)
            {
                FMatch Step = M;
                Step.StartCross(I, -Dir, false, true);
                Chance = Step.Odds;
                StepLength = Step.A[I].TravelM;
                StepLoss = DribbleRead::CrossLossPct(Step,I) / T.Decision.RatingScale;
            }
            if (StepKit && M.Live >= N.NextSizeUp && D.Handle >= B.MoveMinHandle &&
                Time > Reserve + B.BaitMaxS + M.MoveTiming(NextCross(M, I)).BreakResolveS + T.BonusStepS && Chance >= B.CrossMinPct && Q.Free() && M.Facing(Q, P.P) && Gap(P.P, Q.P) <= T.TargetRangeM &&
                N.Crosses < B.CrossMaxPerTouch && (N.Crosses == 0 || D.Handle >= B.ChainHandle) && M.Live - P.LastCross > FMath::Max(T.ResetGapS, T.CooldownS))
            {
                bool Back = D.ReplacesMove == "Crossover:StepBack";
                for (int Side : {-1, 1})
                {
                    V2 Flick = Back ? -Dir : Across(Dir) * Side;
                    float Length = StepLength;
                    V2 End = P.P + Flick * (Length + T.BonusStepM);
                    bool Clear = End == M.Bound(End);
                    for (int J : M.RivalOrder(I))
                        Clear &= LineGap(M.A[J].P, P.P, End) > T.Gap + B.PlantBufferM;
                    if (!Clear)
                        continue;
                    FMatch After = M;
                    float Expected = 0;
                    for (bool Success : {false, true})
                    {
                        After.A[I].P = P.P + Flick * (Length + (Success ? T.BonusStepM : 0));
                        if (Success)
                            After.PreviewBite(I, P.Mark, Flick);
                        FPlanRead Test(After, I);
                        float Value = FMath::Max(B.ValueReset, Test.Lane(0).Value);
                        if (Back)
                            Value = FMath::Max(Value, Test.BestShot().Utility);
                        Expected += Value * (Success ? Chance : T.Decision.RatingScale - Chance) /
                                    T.Decision.RatingScale;
                    }
                    if (Expected * (1 - StepLoss) - StepLoss * B.MoveLossCost <= Drive)
                        continue;
                    if (!N.Bait && Gap(P.P, Q.P) > B.BaitStopM)
                    {
                        N.Bait = true;
                        N.BaitUntil = M.Live + B.BaitMaxS;
                        N.Target = P.P;
                        ++A.Baits;
                    }
                    else if (!N.Bait || M.Live >= N.BaitUntil || P.Velocity.Size() < T.PlantSpeed)
                    {
                        auto Rolls = HandleRolls(R);
                        const auto Choice = SigMoves::Choose(M, I, HandleSpot(R), Rolls,
                            [](const SigMoves::FOption &O)
                            {
                                return O.Family == SigMoves::EFamily::Dribble && O.Take == SigMoves::ETake::Back;
                            });
                        if (!Choice.IsSet()) break;
                        SigMoves::Apply(Choice.GetValue(), N.Edge);
                        N.Edge.Move = N.Edge.Flick = Flick;
                        ++N.Crosses;
                        N.Bait = false;
                    }
                    else
                        N.Target = P.P;
                    break;
                }
            }
        }
    }
    if (NewWindow && !N.Edge.Special)
    {
        const TCHAR *Why = N.Edge.Ultimate          ? TEXT("ultimate")
                           : Pass.Mandatory         ? TEXT("outlet")
                           : Protect                ? TEXT("protect")
                           : !Skill.Cmd.Special     ? TEXT("approach")
                           : Skill.Risk             ? TEXT("counter")
                           : Skill.EV < Skill.Floor ? TEXT("gate")
                                                    : TEXT("betterPlay");
        A.Event(M, I, TEXT("SKILL"), Why, Skill.EV,
                FMath::Max(Skill.Floor, Shot.EV - T.Ability.SkillLossToleranceEV));
    }
}
} // namespace HoopsAI
