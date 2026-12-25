#include "AIDriveKick.h"
#include "AICourt.h"
#include "AIAdvantage.h"
#include "CourtReport.h"
#include "Scouting.h"

namespace HoopsAI
{
static bool Downhill(const FMatch &M, double Range)
{
    if (M.Phase != EPlay::Carry || !M.IsPlayer(M.Owner)) return false;
    const auto &H = M.A[M.Owner];
    const V2 In = M.Rim(M.Team) - H.P;
    return In.Size() < Range && (H.Velocity | Unit(In)) >= M.T.DriveSpeed;
}

bool Driving(const FMatch &M)
{
    return Downhill(M, M.T.Partner.SetRangeM);
}

bool ClearForDrive(const FMatch &M)
{
    if (M.Phase == EPlay::Pass)
        return M.IsTeammate(M.Owner, M.PassReceiver) &&
            Gap(M.Origin, M.Rim(M.Team)) <= M.T.Partner.SetRangeM;
    if (M.Phase != EPlay::Carry) return false;
    const auto &H = M.A[M.Owner];
    // Carry spacing through the gather and deceleration. A stationary
    // restart after a swat still needs its normal emergency outlet.
    const V2 In = M.Rim(M.Team) - H.P;
    const auto &B = M.T.Partner;
    // Allow one spacing interval to clear before the first downhill step
    // inside the set. A moving shooter cannot recover from the block instantly.
    // When a drive turns sideways, keep two trailing outlets from
    // following each other into the paint on the next step.
    if (!M.BlockedAttempt && In.Size() <= B.SetRangeM &&
        FMath::Abs(H.Velocity ^ Unit(In)) >= M.T.DriveSpeed)
    {
        const auto Outlets = M.Teammates(M.Owner);
        // On a wide drive the ball can gain court length before it gains
        // radial distance. Clear a runner heading straight down the middle
        // before the handler turns the corner.
        const V2 Forward = Unit(M.Rim(M.Team));
        if (FMath::Abs(H.P.Y) >= B.SpaceM && (H.Velocity | Forward) >= M.T.DriveSpeed)
            for (int J : Outlets)
                if (FMath::Abs(M.A[J].P.Y) < B.LaneClearM && (M.A[J].Velocity | Forward) >= M.T.DriveSpeed)
                    return true;
        for (int J : Outlets)
            for (int K : Outlets)
                if (K > J && Gap(M.A[J].P, M.A[K].P) < B.SpaceM &&
                    Gap(M.A[J].P, M.Rim(M.Team)) > In.Size() + B.LaneClearM &&
                    Gap(M.A[K].P, M.Rim(M.Team)) > In.Size() + B.LaneClearM)
                    return true;
    }
    // A driver may stop under the basket to pivot. Do not bring a second
    // body to the block while waiting for the next step or kick. A swat
    // or two failed escapes still calls for the emergency flash.
    const bool AtBlock = In.Size() <= M.T.Defense.HelpInM && !M.BlockedAttempt && M.Plans[M.Owner].Escapes < 2;
    return AtBlock || Downhill(M, B.SetRangeM + B.SpaceM) ||
        (In.Size() <= M.T.Defense.HelpOutM &&
            (H.Lay || H.Committed || H.Hold || H.Velocity.Size() > M.T.SharedReference.MovementSmallDeltaMps));
}

bool OpenOutlet(const FMatch &M, int To)
{
    if (!M.IsTeammate(M.Owner, To) || !M.CanReceive(To)) return false;
    const V2 At = M.A[To].P;
    return Gap(At, M.Rim(M.Team)) > M.T.Defense.HelpInM &&
        Gap(At, M.A[ClosestRival(M, M.Owner, At)].P) >= M.T.Pass.OpenM;
}

bool OpenFinish(const FMatch &M)
{
    const int I = M.Owner;
    return !M.IsContained(I) && Gap(M.A[I].P, M.Rim(M.Team)) <= M.T.DunkRadius && M.Open(I);
}

void TraceKick(const FMatch &G, int To, const TCHAR *Stage, const TCHAR *Reason,
               const FDelivery &Feed, float Keep, float Offer)
{
    if (!G.Harness && !G.Audit.CourtFilm) return;
    const auto &Q = Feed.Read;
    COURT_REPORT(TEXT("AI KICK_READ id=%d live=%.3f actor=%d to=%d stage=%s reason=%s lane=%s rival=%d motion=%d closingMps=%.3f clearM=%.4f risk=%.4f liveLane=%d exchange=%d releaseS=%.3f keep=%.4f offer=%.4f spotEV=%.4f value=%.4f"),
        G.Id,G.Live,G.Owner,To,Stage,Reason,Q.Reason,Q.Rival,Q.Motion,Q.ClosingMps,Q.ClearM,Q.Risk,
        int(Feed.LiveLane),int(Feed.ExchangeLane),Q.ReleaseS,Keep,Offer,Q.SpotEV,Feed.Value);
}

// A help rotation can close the first pass and leave the other shooter.
// Use the delayed court for both. OpenPoints includes projected separation,
// shot pricing and the time to turn, deliver, gather and release.
int ScoringOutlet(const FPlanRead &R, const FDelivery &Outlet, int Vacated, const FMatch *Game)
{
    const auto &M = R.M;
    if (Outlet.Mandatory || M.Breakaway(R.I) || OpenFinish(M) || LastTrip(M))
    {
        if (Game) TraceKick(*Game,Vacated,TEXT("ground"),Outlet.Mandatory ? TEXT("mandatory") :
            M.Breakaway(R.I) ? TEXT("breakaway") : OpenFinish(M) ? TEXT("openFinish") : TEXT("lastTrip"),{},-1,-1);
        return -1;
    }

    int Best = -1;
    float BestEV = 0;
    for (int J : M.Teammates(R.I))
    {
        if (!M.CanReceive(J) || !M.A[J].Free())
        {
            if (Game) TraceKick(*Game,J,TEXT("ground"),TEXT("notFree"),{},-1,0);
            continue;
        }
        const auto Feed = Outlet.Receiver == J ? Outlet : R.DeliveryTo(J);
        const bool Valid = Feed.ExchangeLane && !Feed.Unsafe && Feed.Risk <= R.T.Pass.MaxRisk && Feed.Value >= 0;
        // The three has already paid the turnover cost. A two still needs
        // zero lane risk and an open receiver.
        const bool Two = Feed.OpenPoints > 0 && Feed.OpenPoints != M.T.Outside &&
            !Feed.Risk && OpenOutlet(M,J);
        // A closing hand can remove the immediate three without denying
        // the exchange. Require a priced follow-up and the full pass test.
        const float EV = Feed.KickEV > 0 ? Feed.KickEV : Two ? Feed.OpenEV :
            J == Vacated ? Feed.VacatedValue(M) : 0.f;
        if (Game) TraceKick(*Game,J,TEXT("ground"),!Valid ? Feed.Read.Reason :
            EV <= 0 ? TEXT("noShot") : TEXT("candidate"),Feed,-1,EV);
        if (Valid && EV > 0 && (EV > BestEV || (EV == BestEV && J == Vacated)))
        {
            Best = J;
            BestEV = EV;
        }
    }
    if (Game) TraceKick(*Game,Best,TEXT("groundChoice"),Best < 0 ? TEXT("decline") : TEXT("outlet"),{},-1,BestEV);
    return Best;
}

static bool Separated(const FMatch &M, int Handler, int Receiver, V2 At, V2 Ball)
{
    const auto &B = M.T.Partner;
    if (Gap(At, Ball) < B.SpaceM || LineGap(At, Ball, M.Rim(M.Team)) < B.LaneClearM)
        return false;
    for (int J : M.Teammates(Handler))
        if (J != Receiver && Gap(At, M.A[J].P) < B.SpaceM) return false;
    return true;
}

static V2 DriftSpot(const FPlanRead &R, bool Shooter)
{
    const auto &M = R.M;
    const auto &B = R.T.Partner;
    const int Handler = M.Phase == EPlay::Pass ? M.PassReceiver : M.Owner;
    const auto &Ball = M.Phase == EPlay::Pass ? M.Goal : M.A[Handler].P;
    const auto &Call = M.Audit.Trio;
    // Assign by position, not roster role. The first outlet across the
    // lane gets the corner. The other lifts behind the drive.
    const int Weak = FMath::Abs(Ball.Y) > B.LaneClearM ? (Ball.Y > 0 ? -1 : 1) : Call.Side;
    bool Corner = R.P.P.Y * Weak >= 0;
    for (int J : M.Teammates(Handler))
        if (J != R.I)
        {
            const double Lead = (R.P.P.Y - M.A[J].P.Y) * Weak;
            Corner = Lead > 0 || (Lead == 0 && R.I < J);
        }
    const int Sign = Corner ? Weak : -Weak;
    V2 At = Spot(M, Corner ? B.SpotsMCorner : B.SpotsMWing, Sign);
    if (!Corner && (Gap(At, Ball) < B.SpaceM || LineGap(At, Ball, R.Hoop) < B.LaneClearM))
    {
        const V2 Slot = Spot(M, B.SpotsMTop, Sign);
        if (LineGap(Slot, Ball, R.Hoop) > LineGap(At, Ball, R.Hoop)) At = Slot;
    }

    // Allow the full braking tolerance inside the boundary buffer.
    // Walk the arc in short chords instead of cutting through the paint.
    const double Radius = M.ThreeLine() + R.T.Drive.BoundaryBufferM + R.T.Decision.ArrivalM;
    if (Shooter)
    {
        // Keep the two outlets on distinct sides. If a defender sits in
        // the preferred window, lift or fade on this side of the drive.
        // This ranks destinations only. DeliveryTo still prices the throw.
        const auto ArcSpot = [&](const TArray<float> &Coords) {
            return M.Bound(R.Hoop + Unit(Spot(M, Coords, Sign) - R.Hoop) * Radius);
        };
        const auto Clear = [&](V2 Point) {
            if (!Separated(M, Handler, R.I, Point, Ball)) return false;
            for (int J : M.RivalOrder(Handler))
                if (Gap(Point, M.A[J].P) < R.T.Pass.OpenM ||
                    LineGap(M.A[J].P, Ball, Point) < B.DenyLaneM) return false;
            return true;
        };
        const V2 Wing = ArcSpot(B.SpotsMWing), Deep = ArcSpot(B.SpotsMCorner);
        const V2 First = Corner ? Deep : Wing;
        if (Clear(First)) At = First;
        else if (Corner && Clear(Wing)) At = Wing;
        else if (!Corner && Clear(ArcSpot(B.SpotsMTop))) At = ArcSpot(B.SpotsMTop);
    }
    const V2 Out = R.P.P - R.Hoop;
    V2 Aim = Unit(At - R.Hoop);
    if (Out.Size() > R.T.Decision.ArrivalM && LineGap(R.Hoop, R.P.P, At) < M.ThreeLine())
    {
        // Exit on this side before circling to a new slot. At the baseline
        // the nearest legal exit runs parallel to it, away from the rim.
        const V2 Radial = (Out | R.Hoop) > 0 ?
            V2(0, Out.Y == 0 ? Sign : (Out.Y > 0 ? 1 : -1)) : Unit(Out);
        const double Bend = FMath::Atan2(Radial ^ Aim, Radial | Aim);
        const double Step = FMath::Atan2(double(B.LaneClearM), Radius);
        Aim = Radial.GetRotated(FMath::RadiansToDegrees(FMath::Clamp(Bend, -Step, Step)));
    }
    return M.Bound(R.Hoop + Aim * Radius);
}

// Evaluate a short chord against the limiting hand. Before a trade, only
// leave a presentable slot for a plant that clears the entire exchange.
static bool ArcPlant(const FPlanRead &R, int J, FIntent::FArcStep &Step, V2 &Target, bool BeforeHelp)
{
    const auto &M = R.M;
    const auto &B = R.T.Partner;
    const V2 Ball = M.A[M.Owner].P;
    const V2 Out = R.P.P - R.Hoop;
    const double Radius = Out.Size();
    if (Step.Helper != J || Step.At < 0)
    {
        if (Radius < M.ThreeLine() || Radius > R.T.Shot.OrdinaryThreeMaxM) return false;
        const V2 Axis = Unit(M.A[J].P - Ball);
        const double Offset = (R.P.P - Ball) ^ Axis;
        const FPlanRead Driver(M, M.Owner);
        FOutletProbe Stay{J, R.P.P};
        const auto Current = Driver.DeliveryTo(R.I, false, &Stay);
        if (Stay.HelperM <= -UE_BIG_NUMBER || (BeforeHelp && Current.ExchangeLane)) return false;
        bool Safe = Current.ExchangeLane;
        float Risk = Stay.Risk;
        float Best = Stay.HelperM;
        V2 Plant = R.P.P;
        // Use the existing V-cut distances and timing. Keep the chord
        // outside the arc and evaluate the plant with the passer's sweep.
        const double Ring = FMath::Max(Radius, double(M.ThreeLine() + R.T.Drive.BoundaryBufferM + R.T.Decision.ArrivalM));
        for (double Sign : {-1., 1.})
        for (float Length : {B.VInM, B.LaneClearM, B.VOutM})
        {
            const V2 Ray = Unit(Out).GetRotated(FMath::RadiansToDegrees(Sign * Length / Ring));
            const V2 At = CourtTarget(M, R.Hoop + Ray * Ring);
            const double Shift = Gap(At, R.P.P);
            const double AcrossLine = (At - Ball) ^ Axis;
            if (Shift < B.VOutM - R.T.Decision.ArrivalM || Shift > B.VInM ||
                FMath::Abs(AcrossLine) <= FMath::Abs(Offset) || AcrossLine * Offset < 0 ||
                LineGap(R.Hoop, R.P.P, At) < M.ThreeLine() || !Separated(M, M.Owner, R.I, At, Ball))
                continue;
            if (BeforeHelp && (At.Y * R.P.P.Y < 0 || Gap(At, R.Hoop) > R.T.Shot.OrdinaryThreeMaxM))
                continue;
            FOutletProbe Probe{J, At};
            const auto Lane = Driver.DeliveryTo(R.I, false, &Probe);
            if (BeforeHelp && (!Lane.ExchangeLane || !Lane.Open || Probe.Risk >= Stay.Risk)) continue;
            if ((Safe && !Lane.ExchangeLane) || Probe.HelperM <= Stay.HelperM ||
                Probe.Risk > Stay.Risk || (Safe == Lane.ExchangeLane &&
                (Probe.HelperM < Best || (Probe.HelperM == Best && Probe.Risk >= Risk)))) continue;
            Risk = Probe.Risk;
            Best = Probe.HelperM;
            Safe = Lane.ExchangeLane;
            Plant = At;
        }
        Step = {J, M.Live, R.P.P, Plant};
    }
    if (Step.Start == Step.Plant || M.Live - Step.At > B.VInS ||
        !Separated(M, M.Owner, R.I, Step.Plant, Ball)) return false;
    Target = Step.Plant;
    return true;
}

// One short, latched relocation per help commitment. A new observation
// cannot keep pushing the plant point away from the runner.
static bool StepOffAxis(const FPlanRead &R, FIntent &N, V2 &Target)
{
    const auto &M = R.M;
    const auto &Help = M.Audit.Help;
    const int J = Help.Helper;
    if (Help.Id != M.Id || Help.Handler != M.Owner || Help.Screen >= 0 ||
        M.TeamOf(J) != 1 - M.Team || M.Live >= Help.Until || !R.P.Free())
        return false;
    return ArcPlant(R, J, N.ArcStep, Target, false);
}

bool SpaceDrive(FMatch &G, const FPlanRead &R, const FAdvantage &Edge)
{
    const auto &M = R.M;
    auto &P = G.A[R.I];
    auto &N = G.Plans[R.I];
    const auto &H = M.A[M.Owner];
    const bool Recent = M.Phase == EPlay::Carry && H.Caught < R.T.Pass.ReturnLockS;
    // After a loose ball is recovered above the arc, keep a wide runner
    // on the near side instead of sending her across the low block.
    const auto &Slots = R.T.Partner;
    const double BallRange = Gap(H.P, R.Hoop);
    const double MateRange = Gap(P.P, R.Hoop);
    const bool InSet = M.Phase == EPlay::Carry && !M.BlockedAttempt && !Transition(M) &&
        BallRange <= Slots.SetRangeM + Slots.SpaceM && MateRange < Slots.SpaceM;
    const bool Wide = InSet && Recent && M.Passer < 0 && BallRange > Slots.SetRangeM &&
        FMath::Abs(P.P.Y) >= R.T.Drive.FullSpaceM;
    // Give the guard a lane before the first step off the pick. Keep the
    // short outlet on a failed advance. Live rolls and help cuts run below.
    const bool ClearBlock = InSet && BallRange > R.T.Defense.HelpInM && !NeedAdvanceTarget(M) &&
        M.Plans[M.Owner].Escapes < 2 &&
        (MateRange < R.T.Defense.HelpInM || LineGap(P.P, H.P, R.Hoop) <= Slots.LaneClearM);
    const bool Relocate = Wide || ClearBlock || (M.Phase == EPlay::Carry && R.I == M.Passer &&
        (IsKickCatch(M, M.Owner) || (Recent && Gap(P.P, R.Hoop) <= R.T.Defense.HelpOutM)));
    // Help can outlast the driver's first stop. Don't turn a newly freed
    // shooter into a roll while the handler is looking for the return.
    const bool Shooter = R.D.ArcShot() >= R.T.Defense.ShooterRange || R.D.BestJumper() >= R.D.InsideShot();
    const bool Freed = Shooter && Edge.Receiver == R.I && M.Phase == EPlay::Carry &&
        BallRange <= Slots.SetRangeM && !M.BlockedAttempt && !NeedAdvanceTarget(M);
    if ((!Freed && !Relocate && !ClearForDrive(M)) || (R.I == M.PassReceiver && M.Phase == EPlay::Pass) ||
        N.CalledPick || P.Route == ERoute::Set || (P.Route == ERoute::Approach && !Driving(M) &&
            Gap(M.A[M.Owner].P, R.Hoop) > R.T.Defense.HelpInM)) return false;
    const auto &B = R.T.Partner;
    const auto &Help = M.Audit.Help;
    // Only a released pick has the screen cooldown. A big waiting for
    // a pick is still an outlet, and a pop should stay outside the arc.
    const bool Roll = P.Route == ERoute::Roll && P.RouteTime > 0 && P.Cool > 0;
    bool Cut = !Shooter && Edge.Receiver == R.I && M.IsPlayer(Help.Helper) &&
        Gap(P.P, R.Hoop) < Gap(M.A[Help.Helper].P, R.Hoop) && !NeedAdvanceTarget(M);
    for (int J : M.Teammates(M.Owner))
        if (J != R.I && M.A[J].Route == ERoute::Roll) Cut = false;
    if (Roll || Cut)
    {
        const V2 Side = Across(Unit(R.Hoop - M.A[M.Owner].P));
        const double Sign = ((P.P - R.Hoop) | Side) < 0 ? -1. : 1.;
        P.Destination = M.Bound(R.Hoop + Side * (Sign * B.LaneClearM));
        if (!Roll)
        {
            P.Route = ERoute::Backdoor;
            P.RouteTime = B.CutS;
        }
    }
    else
    {
        const bool Spacing = P.Route == ERoute::Space;
        P.Route = ERoute::Space;
        P.RouteTime = B.HoldS;
        // Show hands on the observed lane while the driver prices recovery.
        // Only the throw needs the full exchange clearance. A fresh help
        // step can still improve the angle before committing to this spot.
        const bool Show = Shooter && (Freed || Driving(M)) &&
            MateRange >= M.ThreeLine() + R.T.Drive.BoundaryBufferM &&
            MateRange <= R.T.Shot.OrdinaryThreeMaxM && OpenOutlet(M, R.I);
        const auto Feed = Show ? FPlanRead(M, M.Owner).DeliveryTo(R.I) : FDelivery{};
        N.FeedFacing = Feed.LiveLane ? Unit(H.P - R.P.P) : V2::ZeroVector;
        if (!Freed || !StepOffAxis(R, N, P.Destination))
        {
            const bool Hold = Feed.LiveLane && Separated(M, M.Owner, R.I, R.P.P, H.P);
            P.Destination = Hold ? R.P.P : DriftSpot(R, Shooter);
            // A coasting lane can still fail the redirect or risk check.
            // Rank spacing only. Never consume the committed help step.
            if (Hold && Spacing && Edge.Receiver < 0 && !Feed.ExchangeLane && Feed.Read.Risk > R.T.Pass.MaxRisk &&
                M.TeamOf(Feed.Read.Rival) == 1 - M.Team && R.P.Free() && N.ArcStep.At < 0 &&
                Help.Screen < 0 && !OpenFinish(M) && ((M.LocalTeams || M.Basics) ? M.Cpu[R.I] : M.Selected != R.I))
            {
                FIntent::FArcStep Preview;
                ArcPlant(R, Feed.Read.Rival, Preview, P.Destination, true);
            }
        }
    }
    N.Target = P.Destination;
    N.Urgent = N.Run = true;
    return true;
}

// Sample the physical floor at the decision cadence. Log the shared help
// read, then join with actual pass, catch and release events in the audit.
void ReportDriveKick(const FMatch &G, const FMatch &View)
{
    if (G.Phase != EPlay::Carry || View.Phase != G.Phase || View.Owner != G.Owner) return;
    const int I = G.Owner;
    const auto &H = G.A[I];
    const auto &T = G.T;
    const V2 Rim = G.Rim(G.Team);
    const bool Drive = Driving(G);
    const int To = Advantage(View, I).Receiver;
    const bool Attack = (H.Velocity | Unit(Rim - H.P)) >= T.DriveSpeed;
    if (!Drive && To < 0 && !(Attack && G.Passer >= 0 && H.Caught <= T.Pass.ReturnLockS)) return;

    int Tight = 0, Exempt = 0, Inside = 0;
    for (int J : G.Teammates(I))
    {
        const auto &P = G.A[J];
        const bool Cut = P.RouteTime > 0 && (P.Route == ERoute::Roll || P.Route == ERoute::Backdoor);
        const bool Paint = Gap(P.P, Rim) <= T.Defense.HelpInM;
        Exempt += Paint && Cut;
        Tight += Paint && !Cut;
        Inside += !Cut && !G.BeyondThree(Gap(P.P, Rim), P.P.Y);
    }
    const bool FreeRim = OpenFinish(G);
    const bool Valid = G.IsTeammate(I, To) && G.CanReceive(To);
    const V2 SpotAt = Valid ? G.A[To].P : Rim;
    const bool Open = OpenOutlet(G, To);
    COURT_REPORT(TEXT("AI DRIVEKICK id=%d live=%.3f actor=%d drive=%d attack=%d paint=%d exempt=%d inside=%d to=%d open=%d arc=%d rim=%d ready=%d"),
        G.Id, G.Live, I, int(Drive), int(Attack), Tight, Exempt, Inside, To, int(Open),
        int(G.BeyondThree(Gap(SpotAt, Rim), SpotAt.Y)), int(FreeRim), int(H.Free()));
}
}
