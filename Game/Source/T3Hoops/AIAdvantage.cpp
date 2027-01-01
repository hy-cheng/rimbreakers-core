#include "AIAdvantage.h"
#include "AIDriveKick.h"
#include "AICourt.h"
#include "AIScreens.h"
#include "AITravel.h"
#include "DriveRead.h"
#include "FirstStep.h"
#include "RimProtection.h"
#include "TrioPlay.h"
#include "CourtReport.h"
#include "ShotOpenness.h"

namespace HoopsAI
{
bool IsKickCatch(const FMatch &M, int I)
{
    const auto &A = M.Audit;
    return A.KickId == M.Id && A.KickTo == I && A.KickFrom == M.Passer &&
        M.IsTeammate(I, M.Passer) && M.A[I].Caught < M.T.Pass.ReturnLockS &&
        M.Live - A.KickAt <= M.T.Pass.OutletWindowS;
}

bool RecentCrossExit(const FMatch &M, int I, float Window)
{
    const auto &H = M.A[I];
    return H.LastCross>=0 && H.LastCross>=M.Live-H.Caught-UE_KINDA_SMALL_NUMBER &&
        H.CrossExitAt>=H.LastCross && M.Live-H.CrossExitAt<=Window;
}

FAdvantage Advantage(const FMatch &M, int I)
{
    FAdvantage Read;
    if (!M.IsPlayer(I) || M.Owner != I || M.Phase != EPlay::Carry)
        return Read;

    const auto &H = M.A[I];
    const V2 Rim = M.Rim(M.Team);
    const V2 In = Unit(Rim - H.P);
    const auto &Help = M.Audit.Help;
    // A pop receiver carrying the ball around the closeout is already
    // attacking. Price the finish or help pass before another pull-up fake.
    Read.Continuation = IsKickCatch(M, I) ||
        (M.Audit.Set.PopCatch(M.Id,I) && M.ThreatState.Move==TripleThreat::EMove::Rip &&
         !M.ThreatState.PopStride.IsNearlyZero());
    Read.Defender = M.TeamOf(H.Mark) == 1 - M.Team ? H.Mark : ClosestRival(M, I, H.P);
    // A pre-contact show has not abandoned the screener yet.
    if (Help.Id == M.Id && Help.Handler == I && Help.Screen < 0 && M.Live < Help.Until)
    {
        if (M.IsTeammate(I, Help.Vacated))
        {
            Read.Receiver = Help.Vacated;
            if (M.TeamOf(Help.Point) == 1 - M.Team) Read.Defender = Help.Point;
        }
        else if (Driving(M) && M.TeamOf(Help.Helper) == 1 - M.Team)
        {
            // HelpRead has committed a runner but has not traded marks yet.
            // Wait for the actual step off the shooter, never a pending call.
            const auto &Q = M.A[Help.Helper];
            if (M.IsTeammate(I, Q.Mark) && Gap(Q.P, M.A[Q.Mark].P) >= M.T.Pass.OpenM &&
                (Q.Velocity | Unit(H.P - Q.P)) >= M.T.DriveSpeed &&
                (Q.Velocity | (Q.P - M.A[Q.Mark].P)) > 0)
                Read.Receiver = Q.Mark;
        }
    }
    if (M.ThreatState.Bit && M.TeamOf(M.ThreatState.Mark) == 1 - M.Team)
    {
        Read.Defender = M.ThreatState.Mark;
        Read.EarnedUntil = ShotOpenness::Earned(M, Read.Defender).Until;
        Read.Beaten = true;
        return Read;
    }
    const auto Contact = ReadScreen(M);
    const bool Exit = H.Free() && !H.DeadDribble && RecentCrossExit(M,I,M.T.Decision.MinHoldS);
    for (int J : M.RivalOrder(I))
    {
        const auto &Q = M.A[J];
        const auto &B = Q.Bowl;
        const V2 Hip = Q.P - H.P;
        const bool Screen = Contact.Won && Contact.Guard == J;
        // A switch can reassign the guard during the stumble.
        const bool Point = J == Read.Defender;
        const bool Close = Hip.Size() <= M.T.TargetRangeM;
        // Another cutter's defender can be down one step away. Only follow
        // a displaced mark if this handler or their pick caused the loss.
        const bool Displaced = Screen || (J == H.TargetMark && H.Read.Won) ||
            (Close && H.Bowl.SlowLeft > 0 && B.StumbleSpan > 0);
        const bool Lost = Q.Broken || Q.Down || Q.Stun || B.StumbleSpan > 0 || Screen ||
            (Q.NormalJump && Q.Air);
        // A trade can put a stationary handler level with a new mark. Require
        // an actual drive past the near hip, using the gameplay drive speed.
        const bool Past = (Hip | In) < -M.T.Decision.ArrivalM &&
            FMath::Abs(Hip ^ In) <= M.T.Drive.HelpCorridorM && (H.Velocity | In) >= M.T.DriveSpeed;
        const bool Burst = H.GuardState.Burst && (H.CrossAge || H.Extra) && H.TargetMark == J &&
            (H.Read.Won || Past);
        // Only the handler's defender or the defender she just beat.
        // A cutter's screen can also have earned space on this sample.
        const float Until = ShotOpenness::Earned(M,J).Until;
        const bool Earned = Until > M.Live && (Screen || (Q.EarnedBite.Source != 4 &&
            (Point || (H.TargetMark == J && H.Read.Won))));
        // A transfer can clear a shoulder at lateral speed before the
        // handler has taken a downhill stride. Read the actual lane after
        // the move. A fresh help defender still gets the usual decision.
        // The original guard may be beyond the usual on-ball gap by
        // the first free step. A rotated helper still counts in HelpInLane.
        const bool Behind = (Hip|In)<-M.T.Decision.ArrivalM && (H.Velocity|In)>=M.T.DriveSpeed &&
            Hip.Size()<=M.T.TargetRangeM+M.T.TravelM;
        const bool Shoulder = Close && (Hip|In)<M.DefenseRules.SpotM &&
            FMath::Abs(Hip^In)>M.T.Gap+M.T.Drive.HipRoomM && (Hip|H.Velocity)<=UE_SMALL_NUMBER &&
            (H.Velocity|In)>=0 && H.Velocity.Size()>=M.T.DriveSpeed;
        const bool HipOpen=Exit && !Q.Down && !Q.Air && !Q.Broken &&
            ((H.TargetMark==J && (Behind || (Point && Shoulder))) ||
             (H.TargetMark<0 && Point && Behind));
        if (Earned || (Lost && (Point || Displaced)) || (Point && Close && Past) || Burst || HipOpen)
        {
            Read.EarnedUntil = Earned ? Until : 0;
            Read.Beaten = true;
            Read.Defender = J;
            break;
        }
    }

    return Read;
}

FCommands AimKick(const FPlanRead &R, int To, bool Lob)
{
    FCommands Pass;
    Pass.Lob = Lob;
    Pass.PassTarget = To;
    Pass.Move = Unit(R.M.A[To].P - R.P.P);
    return Pass;
}

void CommitKick(FMatch &G, int From, FCommands &Pass)
{
    Pass.Pass = true;
    Pass.KickTarget = G.IsTeammate(From,Pass.PassTarget) ? Pass.PassTarget : INDEX_NONE;
}

void AcceptPass(FMatch &G, int From, const FCommands &Pass)
{
    auto &A = G.Audit;
    // An ordinary throw also ends any previous give-and-go on this trip.
    A.KickId = INDEX_NONE;
    if (!Pass.Pass || Pass.KickTarget != G.PassReceiver || Pass.PassTarget != G.PassReceiver ||
        !G.IsTeammate(From,G.PassReceiver)) return;
    A.KickId = G.Id;
    A.KickAt = G.Live;
    A.KickFrom = From;
    A.KickTo = G.PassReceiver;
}

static void Feed(FMatch &G, const FPlanRead &R, int To, bool Lob)
{
    auto &Pass = G.Plans[R.I].Edge;
    Pass = AimKick(R, To, Lob);
    CommitKick(G, R.I, Pass);
}

// Look for a speed mismatch before the handler has earned a blow-by.
// The real game supplies only the runner's own motor and launch cost.
// Opponents, including help, come from the normal delayed court read.
bool RunShoulder(const FMatch &G, const FPlanRead &R, FIntent &N)
{
    const auto &M = R.M;
    const auto &P = R.P;
    const auto &T = R.T;
    const auto &D = T.Decision;
    const V2 In = Unit(R.Hoop - P.P);
    if (M.Phase != EPlay::Carry || M.Owner != R.I || M.Ultimate || !P.Free() ||
        P.Committed || P.Post.Active || P.DeadDribble || P.CrossAge || P.Extra || P.Lay || P.Hold ||
        !P.CanSprint() || P.SprintCommit < 0 || (P.Velocity | In) < 0)
        return false;

    // This is a voluntary race through traffic. Keep the normal breakaway
    // and uncontested finish reads available to every player.
    const auto &Runner = R.D;
    if (Runner.Handle < T.Drive.MoveMinHandle || Runner.InsideShot() < .5f * D.RatingScale ||
        (Runner.Style.Drive < 1.f && Runner.Style.Inside < 1.f))
        return false;

    const int Mark = ClosestRival(M, R.I, P.P);
    const auto &Q = M.A[Mark];
    const V2 Hip = Q.P - P.P;
    const double Pace = M.Speed(R.I, true);
    if (Q.Down || Q.Stun || Q.Air || Q.Broken || Q.LaidOutByScreen() ||
        Hip.Size() > T.Drive.MoveMaxGapM || (Hip | In) < -D.ArrivalM ||
        (Pace - M.Speed(Mark, true)) * D.RolloutS < D.ArrivalM)
        return false;

    // A less secure handler needs a clearer head start. A strong preference
    // for attacking the rim never waives the physical clearance check.
    const double Comfort = FMath::Min(Runner.Handle / FMath::Max(1.f, T.Drive.ChainHandle), Runner.Style.Drive);
    const double Margin = 1. / D.Hz + D.PerceptionS * FMath::Max(0., 1. - Comfort);
    const double Bank = FMath::Max3(D.SprintReserve, N.RimFuel, T.DunkCost);
    const double Age = G.FirstStepReady(R.I, P.Velocity.SizeSquared(), P.Sprinting) ? 0. : G.Live - P.LaunchAt;
    const double Runway = Pace * D.RolloutS + M.StopDistance(R.I, Pace);
    // Try the direct lane first, then bend away from the nearest hip.
    // Aim beyond the crossing so the runner has space to keep accelerating.
    for (float Angle : T.Drive.AnglesDeg)
    {
        const V2 Way = In.GetRotated(Angle);
        const double Entry = P.Velocity | Way;
        if ((Way | In) <= T.Cone || (Way ^ In) * (Hip ^ In) > 0 || Entry < 0 ||
            DriveApproachSpeed(M, N, P.P, Way, Pace) < Pace)
            continue;
        const V2 Target = P.P + Way * FMath::Min(Runway, (R.Hoop - P.P) | Way);
        if (FMath::Abs(Target.X) > T.Length * .5 - T.Drive.BoundaryBufferM ||
            FMath::Abs(Target.Y) > T.Width * .5 - T.Drive.BoundaryBufferM ||
            (FMath::Abs(Target.Y) > T.Width * .5 - T.Pass.OpenM && FMath::Abs(Target.Y) > FMath::Abs(P.P.Y)) ||
            BlockedDrive(R, Target))
            continue;

        const double Step = FMath::Clamp((Hip | Way) + T.Gap, double(T.Gap), double(T.Drive.MoveMaxGapM));
        const V2 Past = P.P + Way * Step;
        const double Turn = M.RunReady(P, Way, P.Velocity) ? 0. :
            FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(P.Face | Way, -1., 1.))) / M.TurnRate(R.I);
        const double Rush = Turn + TravelTime(G, R.I, Entry, Step, UE_BIG_NUMBER);
        const double Burst = FMath::Max(Rush, double(T.Drive.ApproachS));
        const double Paid = G.FirstStepEnabled ? FirstStep::Cost(Age, Burst) : Burst;
        if (!P.Hot && P.Fuel < Bank + Paid * T.SprintCost)
            continue;

        // A defender's current stride continues during recognition. A
        // recovering helper can still meet the dribbler at the crossing.
        bool Clear = true;
        for (int J : M.RivalOrder(R.I))
        {
            const auto &Guard = M.A[J];
            if (Guard.Down || Guard.Stun || Guard.Broken || Guard.LaidOutByScreen()) continue;
            const V2 To = Past - Guard.P - Guard.Velocity * D.PerceptionS;
            const double Cover = D.PerceptionS + TravelTime(M, J, Guard.Velocity | Unit(To), To.Size() - T.Gap, Guard.Fuel);
            if (InDrivePath(R, Guard, Past) || Cover <= Rush + Margin)
            {
                Clear = false;
                break;
            }
        }
        if (!Clear) continue;
        N.Target = Target;
        N.Run = N.Urgent = true;
        N.DriveMark = Mark;
        N.RimRunUntil = FMath::Max(N.RimRunUntil, M.Live + T.Partner.HipTimeS);
        return true;
    }
    return false;
}

// Find the most direct free shoulder, including the actual planted pick.
// Keep a lateral escape available for a square defender at arm's length.
bool TurnCorner(const FPlanRead &R, FIntent &N, bool Attack, int Receiver)
{
    const V2 In = Unit(R.Hoop - R.P.P);
    const int J = ClosestRival(R.M, R.I, R.P.P);
    const V2 Hip = R.M.A[J].P - R.P.P;
    // After a late screen the outside shoulder may disappear when Steer
    // insets the target. Price the actual stride before choosing that side.
    const bool Pinned = R.P.Stationary >= R.T.Decision.MinHoldS &&
        Hip.Size() < R.T.HandRange && FMath::Abs(R.P.P.Y) >= R.T.Width*.5 - R.T.Drive.FullSpaceM;
    const bool Wall = Pinned || (Attack && !LastTrip(R.M) && Deadline(R.M) <= R.T.Shot.BestLookByS &&
        Deadline(R.M) > R.T.ReadTime + R.T.Shot.LastReleaseBufferS + R.T.Decision.PerceptionS &&
        FMath::Abs(R.P.P.Y) >= R.T.Width * .5 - R.T.Gap && Hip.Size() < R.T.HandRange &&
        ReadScreen(R.M).Won);
    double Best = -UE_BIG_NUMBER;
    bool Run = Attack;
    V2 Target{};
    for (int K = 0; K < R.T.Drive.AnglesDeg.Num() + 2; ++K)
    {
        FLane Lane = R.Lane(K, Attack);
        if (Wall && Lane.Index >= 0)
        {
            Lane.Target = CourtTarget(R.M, Lane.Target);
            if (Gap(Lane.Target, R.P.P) < R.T.Decision.ArrivalM)
                continue;
        }
        if (Lane.Index < 0 || BlockedDrive(R, Lane.Target))
            continue;
        const V2 Dir = Unit(Lane.Target - R.P.P);
        const double Forward = Dir | In;
        if (Attack && Forward < -UE_SMALL_NUMBER)
            continue;
        const bool Away = (Dir ^ In) * (Hip ^ In) < 0;
        const double Speed = R.M.Speed(R.I, Attack || Lane.Sprint);
        const double Pace = DriveApproachSpeed(R.M, N, R.P.P, Dir, Speed);
        if (Pace <= (Pinned ? R.T.Decision.ArrivalM/FMath::Max(.01f,R.T.Decision.MinHoldS) : UE_SMALL_NUMBER))
            continue;
        // A nominally forward lane may brake to a standstill at the near
        // hip. Prefer the shoulder that can actually gain ground this tick.
        const double Progress = Forward * Pace / Speed;
        double Score = Progress + (Attack ? 0.f : Lane.Value) + R.T.Drive.ValueScreen * Away;
        if (R.M.IsTeammate(R.I, Receiver))
        {
            // When the help has a hand on the passing line, step to the
            // shoulder that opens the largest lane to the vacated player.
            const V2 End = R.M.Lead(R.M.A[Receiver]);
            double Width = R.T.Pass.OpenM;
            for (int Guard : R.M.RivalOrder(R.I))
                Width = FMath::Min(Width, LineGap(R.M.A[Guard].P, Lane.Target, End));
            Score += R.T.Pass.ValueOpen * Width / R.T.Pass.OpenM;
        }
        if (Score > Best)
        {
            Best = Score;
            Target = Lane.Target;
            Run = Attack || Lane.Sprint;
            N.Angle = K;
        }
    }
    // A sliding guard can invalidate every full rollout, including the
    // braking tail. Take one clear lateral step along the hip and read
    // again. Never steer back through the guard to reach a rollout endpoint.
    if (Best == -UE_BIG_NUMBER)
    {
        const V2 Side = Across(Unit(Hip));
        const double Step = R.T.Gap + R.T.Drive.HipRoomM;
        for (double Sign : {-1., 1.})
        {
            V2 At = R.M.Bound(R.P.P + Side * (Sign * Step));
            // Only after all forward lanes failed, allow a short inboard
            // step even when it briefly costs range. Clear the near hip.
            const bool Inboard = Wall && FMath::Abs(At.Y) + R.T.Decision.ArrivalM < FMath::Abs(R.P.P.Y);
            if (Inboard)
                At -= Unit(Hip) * R.T.Decision.ArrivalM;
            if (Wall)
                At = CourtTarget(R.M, At);
            const V2 Delta = At - R.P.P;
            const double Forward = Delta | In;
            if (Delta.Size() < R.T.Decision.ArrivalM || (Forward < -UE_SMALL_NUMBER && !Inboard) ||
                (Delta | Hip) > UE_SMALL_NUMBER || BlockedDrive(R, At))
                continue;
            const double Pace = DriveApproachSpeed(R.M, N, R.P.P, Unit(Delta), R.M.Speed(R.I, Attack));
            if (Pace > UE_SMALL_NUMBER && Forward > Best)
            {
                Best = Forward;
                Target = At;
                N.Angle = -1;
            }
        }
        if (Best == -UE_BIG_NUMBER)
            return false;
    }
    N.Target = Target;
    N.Arrival = {};
    // Carry the chosen lane's effort into steering. Only an earned attack
    // can spend the urgent reserve, even if a normal rollout priced a sprint.
    N.Run = Run;
    N.Urgent = Attack;
    return true;
}

bool DriveToRim(const FPlanRead &R, FIntent &N, double Wanted)
{
    const auto &M = R.M;
    const double Direct = BlockedDrive(R, R.Hoop) ? 0. :
        DriveApproachSpeed(M, N, R.P.P, Unit(R.Hoop - R.P.P), M.Speed(R.I, true));
    // A slow direct path can leave the runner braking in front of help.
    // Try the open shoulder first, retaining a safe short stride as fallback.
    if (Direct < Wanted && TurnCorner(R, N, true))
        return true;
    if (Direct > UE_SMALL_NUMBER)
    {
        N.Target = R.Hoop;
        N.Urgent = N.Run = true;
        return true;
    }
    return false;
}

// A completely clear lane always wins. Require a real second body
// between the handler and the rim, not a trailing mark within reach.
static bool HelpInLane(const FPlanRead &R, int Mark, bool &SetAtRim)
{
    bool Help = false;
    SetAtRim = false;
    for (int J : R.M.RivalOrder(R.I))
    {
        const auto &D = R.M.A[J];
        if (J == Mark || D.Down || D.Stun || D.Broken || !InDrivePath(R,D,R.Hoop)) continue;
        Help = true;
        SetAtRim |= Gap(D.P,R.Hoop) <= R.T.Defense.HelpInM &&
            D.Velocity.Size() <= R.M.DefenseRules.SetSpeedMps && R.M.Facing(D,R.P.P);
    }
    return Help;
}

// The weak side can open and close during a movement commitment.
// Reconsider the play on a real help step and a clean catch-and-shoot.
// The normal finish vs pass comparison still makes the decision.
bool DriveKickAvailable(const FMatch &M, int I)
{
    if (!ClearForDrive(M) || LastTrip(M) || (M.Audit.Set.Trip == M.Id && M.Audit.Set.Manual))
        return false;
    const auto Edge = Advantage(M, I);
    if (!Driving(M) && Edge.Receiver < 0) return false;
    const FPlanRead R(M, I);
    bool AtRim = false;
    if (!HelpInLane(R, Edge.Defender, AtRim)) return false;
    for (int To : M.Teammates(I))
    {
        if (!M.A[To].Free() || !OpenOutlet(M, To)) continue;
        const auto Feed = R.DeliveryTo(To);
        if (Feed.ExchangeLane && !Feed.Unsafe && Feed.ArcCatch && Feed.KickEV > 0)
            return true;
    }
    return false;
}

// A shooter can stop short of a shading protector. A rim runner needs
// a body directly in the driving lane. Both must clear the normal EV floor.
static bool PaintProtected(const FPlanRead &R)
{
    for (int J : R.M.RivalOrder(R.I))
    {
        const auto &Q = R.M.A[J];
        if (Q.Down || Q.Stun || Q.Broken || Q.Air || Q.Bowl.StumbleSpan > 0 ||
            Gap(Q.P,R.Hoop) > R.T.Defense.HelpInM) continue;
        if (InDrivePath(R,Q,R.Hoop)) return true;
        if (R.D.ArcShot() >= R.T.Defense.ShooterRange &&
            LineGap(Q.P,R.P.P,R.Hoop) <= R.T.Drive.HelpCorridorM) return true;
    }
    return false;
}

static bool PullUpAfterWin(FMatch &G, const FPlanRead &R, int Mark, bool Protected)
{
    const auto& Style=R.D.Style;
    const bool Shooter = (R.D.ArcShot() >= R.T.Defense.ShooterRange && R.D.ArcShot() > R.D.InsideShot()) ||
        Style.Pullup>=1.8f;
    if (!Protected && !Shooter) return false;
    FCommands Press;
    Press.Shoot = true;
    const auto Shot = R.Look(Press);
    if (Shot.Finish != EFinish::Jumper || Shot.Utility <= 0 || Shot.Risk || Shot.Hopeless ||
        Shot.EV < Shot.Floor || Shot.Release + R.T.Decision.ReleaseMarginS > Deadline(R.M) ||
        (!Shooter && Shot.Points != R.T.Inside) ||
        ShotOpenness::Read(R.M,R.I,R.P.P,EFinish::Jumper).Band == ShotOpenness::EBand::Contested)
        return false;
    // One stable draw for this matchup and possession. Rechecking at
    // decision frequency must not turn a minority choice into a certainty.
    const uint32 Key = HashCombineFast(HashCombineFast(uint32(G.Audit.Seed),uint32(R.M.Id)),
        HashCombineFast(uint32(R.I),uint32(Mark)));
    FRandomStream Pick(Key);
    const float Chance = FMath::Min(.92f,((Protected ? .15f : 0.f) + (Shooter ? .2f : 0.f)) *
        (Shot.Points==R.T.Outside ? Style.Arc : Style.Pullup));
    if (Pick.FRand() >= Chance) return false;
    auto &N = G.Plans[R.I];
    N.Edge = Shot.Cmd;
    N.Hold = Shot.Hold;
    return true;
}

// Check the entire lane. Even a power mismatch is not a clear lane
// when a body has stepped into it.
static bool OpenRimLane(const FPlanRead &R)
{
    if (R.M.IsContained(R.I)) return false;
    for (int J : R.M.RivalOrder(R.I))
    {
        const auto &Q = R.M.A[J];
        if (!Q.Down && !Q.Broken && !Q.Stun && InDrivePath(R,Q,R.Hoop)) return false;
    }
    return !BlockedDrive(R,R.Hoop);
}

bool ClearRimRun(const FPlanRead &R)
{
    return !Crowded(R.M, R.I, R.T.Pass.PressureM) && OpenRimLane(R);
}

// A contest from behind still affects the release, but does not put
// a body between the receiver and the basket.
bool OpenPaintStep(const FPlanRead &R)
{
    const auto& M=R.M;
    const auto& P=R.P;
    const double GapM=Gap(P.P,R.Hoop);
    if (GapM>4.5 || GapM<=R.T.Under || P.DeadDribble || P.Committed || P.Lay || P.Hold ||
        P.Post.Active || M.Ultimate || M.HumanControlled(R.I) ||
        !RimFinisher(M,R.I) ||
        R.D.InsideShot()<R.D.MidShot() || ProtectLead(M) || LastTrip(M) ||
        (M.Audit.Set.Trip==M.Id && M.Audit.Set.Manual)) return false;
    return Deadline(M)>R.T.Shot.DesperationBelowS+GapM/M.Speed(R.I,true) && ClearRimRun(R);
}

// Only reconsider a non-scoring reset on a live drive. A trailing pair
// can pressure the finish without blocking the lane. Weaker finishers
// need more space beyond the reach of the particular defender chasing.
bool CanDeclineReset(const FPlanRead &R)
{
    if (R.M.Owner != R.I || R.P.DeadDribble || !Driving(R.M) || !OpenRimLane(R)) return false;
    const double Radius = R.T.Pass.PressureM;
    if (!Crowded(R.M, R.I, Radius)) return true;
    const V2 In = Unit(R.Hoop - R.P.P);
    const double Notice = R.T.Decision.PerceptionS + 1 / R.T.Decision.Hz;
    const double Finish = (R.D.InsideShot() + R.D.Ratings().Contact) / (2. * R.T.Decision.RatingScale);
    const double Cushion = (1. - Finish) * (Radius - R.T.Gap);
    int Nearby = 0;
    bool Threat = false;
    for (int J : R.M.RivalOrder(R.I))
    {
        const auto &Q = R.M.A[J];
        const V2 Hip = Q.P - R.P.P;
        if (Q.Down || Q.Fallen || Q.Stun || Q.Broken || Hip.Size() > Radius) continue;
        const double Lead = -(Hip | In);
        const double Closing = (Q.Velocity - R.P.Velocity) | In;
        const double Next = Lead - Closing * Notice;
        // Keep a body beside the ball. Drop a chaser falling out of
        // range before the handler gets another look.
        if (Lead > R.T.Gap && Next > Radius) continue;
        ++Nearby;
        const double Needed = FMath::Max(double(R.T.Gap), RimProtection::PalmAllowance(R.M, J) + Cushion);
        Threat |= FMath::Min(Lead, Next) <= Needed;
    }
    return Nearby < 2 || !Threat;
}

// A stationary catch can be a free layup without a drive, a trade or a
// breakaway. Take it before a set, an assist or a projected recovery can
// redirect it to the arc. A real rotation still gets the usual help read.
bool TakeOpenPaint(const FPlanRead &R, FCommands &Cmd, float &Hold)
{
    const auto &M = R.M;
    if (!R.P.Free() || R.P.Committed || R.P.Post.Backing() || !OpenFinish(M))
        return false;

    FCommands Press;
    Press.Move = Unit(R.Hoop - R.P.P);
    Press.Shoot = Press.Turbo = true;
    const auto Shot = R.Look(Press);
    // OpenFinish only checks the lane now. A helper can still meet the
    // gather. Let the normal planner compare alternatives before desperation.
    if (Deadline(M) >= M.T.Shot.DesperationBelowS && Shot.EV < Shot.Floor)
        return false;
    if (!Shot.Cmd.Shoot || (Shot.Finish != EFinish::Lay && Shot.Finish != EFinish::Auto &&
        Shot.Finish != EFinish::Power))
        return false;

    Cmd = Shot.Cmd;
    Hold = Shot.Hold;
    return true;
}

bool TurnedGuard(const FMatch& M,int I)
{
    const auto& P=M.A[I];
    const int D=P.Mark;
    if (M.Phase!=EPlay::Carry || M.Owner!=I || !M.IsPlayer(D) || M.TeamOf(D)==M.Team ||
        P.Committed || P.Hold || P.Lay || M.CanSeeShooter(M.A[D])) return false;
    const double Range=Gap(P.P,M.Rim(M.Team));
    return Range>M.T.Close && Range<=M.T.Shot.OrdinaryThreeMaxM &&
        Gap(M.A[D].P,P.P)<=ShotOpenness::WideOpenM;
}

bool PlayAdvantage(FMatch &G, const FPlanRead &R, FAdvantage Edge)
{
    const auto &M = R.M;
    auto &N = G.Plans[R.I];
    const bool Drive = Driving(M);
    const bool Won = Edge.Beaten || (!Edge.Continuation &&
        (M.Live < N.AdvantageUntil || M.Live < N.RimRunUntil));
    bool Protected = false;
    const bool OffMove = RecentCrossExit(M,R.I,R.T.ResetGapS);
    // Help can cross the gather before occupying the driving lane.
    // Read visible motion against the player's time to the basket.
    const double Distance = Gap(R.P.P,R.Hoop);
    const bool Closing = Won && Drive && Distance > R.T.DunkRadius &&
        R.HelpRisk(float(Distance / M.Speed(R.I, true))) > 0;
    const bool Help = (Won || Drive) && HelpInLane(R,Edge.Defender,Protected);
    const bool Doubled = Crowded(M, R.I, R.T.Pass.PressureM);
    const bool Clear = Won && !Doubled && !Help && !M.IsContained(R.I) && !BlockedDrive(R,R.Hoop);
    const bool FinishNow = (Won || Drive || Doubled || Edge.Receiver >= 0) && OpenFinish(M);
    const bool Ordinary = !FinishNow && !Won && !Edge.Continuation && Edge.Receiver < 0;
    // A second body can close a straight drive without a dribble move
    // or a formal switch. Keep the ordinary probe in the half court.
    const bool ReadHelp = !FinishNow && !Clear && (Edge.Receiver >= 0 || Help || Doubled ||
        (Drive && !Edge.Continuation && !Transition(M) && !M.Open(R.I)));
    // An ordinary wide-open two needs no help tag. After winning the hip,
    // keep the downhill read unless a protector has closed the paint.
    // A helper stopping a live drive inside dunk range has already left
    // a teammate. Resolve that rotation before considering a pull-up.
    const bool RimTrade = Drive && Edge.Receiver >= 0 && Gap(R.P.P,R.Hoop) <= R.T.DunkRadius;
    // A guard who ran past the stop may still be inside the wide-open
    // radius. Let the full forecast check recovery and all three hands.
    const bool Turned = TurnedGuard(M,R.I);
    const bool ArcExit = OffMove && Won && R.D.ArcShot()>=R.T.Defense.ShooterRange &&
        Distance<=R.T.Shot.OrdinaryThreeMaxM && M.BeyondThree(Distance,R.P.P.Y) &&
        ShotOpenness::Read(M,R.I,R.P.P,EFinish::Jumper).Band!=ShotOpenness::EBand::Contested;
    const bool PullUp = !FinishNow && !Clear && !RimTrade &&
        (Turned || ArcExit || (R.WideMidrange() && (!Won || PaintProtected(R)))) &&
        !M.Breakaway(R.I) && !OpenFinish(M) && !LastTrip(M) && !R.P.Committed && !(M.Audit.Set.Trip == M.Id &&
            M.Audit.Set.Manual);
    if (Ordinary && !ReadHelp && !PullUp)
        return false;
    if (!R.P.Free() || R.P.Post.Active || Deadline(M) <= R.T.Shot.DesperationBelowS ||
        (M.Time < M.Clock && M.Score[M.Team] > M.Score[1 - M.Team]))
        return false;

    // Check both the shooter and the inside receiver before pulling up.
    // A projected rotation can justify a scoring pass, never a blind reset.
    const auto Outlet = R.Delivery();
    int Scorer = ReadHelp ? ScoringOutlet(R, Outlet, Edge.Receiver, &G) :
        Closing && Clear ? ScoringOutlet(R, Outlet, -1, &G) : -1;
    if (PullUp && Scorer < 0 && !Outlet.Mandatory &&
        !((Turned || ArcExit) && Outlet.OpenPoints > R.T.Inside))
    {
        const auto Shot = R.CatchJumper();
        if (Shot.Finish == EFinish::Jumper && (Shot.Points == R.T.Inside || ((Turned || ArcExit) && Shot.OpenThree)) && !Shot.Contested &&
            !Shot.Risk && Shot.Utility > 0 && Shot.EV >= Shot.Floor &&
            Shot.Release + R.T.Decision.ReleaseMarginS <= Deadline(M))
        {
            N.Edge = Shot.Cmd;
            N.Hold = Shot.Hold;
            N.FollowFake = false;
            N.EscapeUntil = 0;
            return true;
        }
    }
    if (Scorer<0 && !ReadHelp && M.IsTeammate(R.I,Edge.Receiver))
    {
        const int To = Edge.Receiver;
        const auto Wing = Outlet.Receiver == To ? Outlet : R.DeliveryTo(To);
        const bool Priority = FinishNow || M.Breakaway(R.I) || Outlet.Mandatory || LastTrip(M);
        const float Offer = Wing.VacatedValue(M);
        // A help call can outlive the rotation. On a free run, keep
        // the advantage unless the outlet actually creates a shot.
        const bool ScoringCatch = Wing.KickEV>0 || (Wing.Open && Wing.OpenEV>0);
        if (!Priority && Offer>0 && (!OffMove || !Clear || ScoringCatch)) Scorer = To;
        TraceKick(G,To,TEXT("ground"),FinishNow ? TEXT("openFinish") : Priority ? TEXT("priority") :
            Scorer == To ? TEXT("taggedOutlet") : Wing.Read.Reason,Wing,-1,Offer);
    }
    if (Outlet.Mandatory && !FinishNow && Outlet.Receiver != Edge.Receiver) return false;
    if (Ordinary && Scorer < 0) return false;
    // A safe passing lane or a vacated spot alone isn't a better shot.
    // Compare the actual gather with both projected releases before any
    // help read can spend the drive on a speculative swing.
    auto CompareRimAndOutlet = [&]() -> bool
    {
        if (FinishNow || Outlet.Mandatory || LastTrip(M) ||
            Gap(R.P.P, R.Hoop) > R.T.DunkRadius || R.P.Committed) return false;
        FCommands Press;
        Press.Move = Unit(R.Hoop - R.P.P);
        Press.Shoot = true;
        FLook Rim;
        for (bool Turbo : {true, false})
        {
            Press.Turbo = Turbo;
            const auto Shot = R.Look(Press);
            // The normal shot floor assumes we can wait for a better look.
            // Against a speculative pass, keep a timely, unblocked layup.
            const bool SafeLay = Shot.Finish == EFinish::Lay && !Shot.Risk &&
                Shot.Release + R.T.Decision.ReleaseMarginS <= Deadline(M);
            if ((Shot.Finish == EFinish::Lay || Shot.Finish == EFinish::Power ||
                 Shot.Finish == EFinish::Auto) && Shot.Cmd.Shoot && !Shot.Hopeless &&
                (SafeLay || (Shot.Utility > 0 && Shot.EV >= Shot.Floor)) && Shot.EV > Rim.EV &&
                !(Clear && Shot.Finish == EFinish::Lay && M.AttackingRim(R.I,Press) && !M.FinishNow(R.I,Press)))
                Rim = Shot;
        }
        if (Rim.EV <= 0) return false;
        int Receiver = INDEX_NONE;
        float BestEV = Rim.EV;
        for (int J : M.Teammates(R.I))
        {
            if (!M.CanReceive(J) || !M.A[J].Free()) continue;
            const auto Pass = Outlet.Receiver == J ? Outlet : R.DeliveryTo(J);
            if (!Pass.ExchangeLane || Pass.Unsafe || Pass.Risk || Pass.Value < 0) continue;
            // A projected three can still have positive value through a
            // reaching hand. Require a clean catch as well as the shot.
            const float EV = Pass.ArcCatch ? Pass.KickEV :
                Pass.OpenPoints == R.T.Inside && Pass.Open ? Pass.OpenEV : 0.f;
            if (EV > BestEV) { Receiver = J; BestEV = EV; }
        }
        if (Receiver >= 0) Feed(G, R, Receiver, false);
        else
        {
            N.Edge = Rim.Cmd;
            N.Hold = Rim.Hold;
        }
        return true;
    };
    N.FollowFake = false;
    N.EscapeUntil = 0;
    if (Scorer >= 0)
    {
        if (CompareRimAndOutlet()) return true;
        Feed(G, R, Scorer, false);
        return true;
    }
    if (!Clear && !FinishNow && M.IsTeammate(R.I, Edge.Receiver) && M.CanReceive(Edge.Receiver) &&
        M.A[Edge.Receiver].Free())
    {
        const int To = Edge.Receiver;
        const bool Lob = OopValue(R, G.Audit, To) > 0;
        const auto Pass = Outlet.Receiver == To ? Outlet : R.DeliveryTo(To);
        const bool Open = OpenOutlet(M, To);
        // A free roller may have a clear catch without a ranked shot.
        // Keep the return lock and require a clean path for that cut.
        const bool CleanRoll = Open && M.A[To].Route == ERoute::Roll && Pass.Read.Risk == 0 &&
            (M.Passer != To || R.P.Caught >= R.T.Pass.ReturnLockS);
        if (Lob || (Pass.ExchangeLane && Pass.LiveLane && !Pass.Unsafe &&
                    (CleanRoll || (Pass.Value >= 0 && Pass.Risk <= R.T.Pass.MaxRisk))))
        {
            if (!Lob && CompareRimAndOutlet()) return true;
            Feed(G, R, To, Lob);
            G.Outlet = Pass.Mandatory;
            return true;
        }
        // Change the passing angle while the helper occupies the lane.
        // Keep reading the same rotation on the next decision.
        if (Pass.Read.SpotEV > 0 && !Pass.ExchangeLane && !Outlet.Mandatory && !M.Open(R.I) &&
            !R.P.DeadDribble && TurnCorner(R, N, true, To))
            return true;
        if (Open && !Outlet.Mandatory && BlockedDrive(R, R.Hoop) && TurnCorner(R, N, false, To))
            return true;
    }

    if (Outlet.Mandatory && !FinishNow)
        return false;

    // Triple threat handles the instant catch. Also take an open, priced
    // jumper when control returns to the planner after a kick or closeout.
    if (Edge.Continuation && !Edge.Beaten && !FinishNow && !M.Breakaway(R.I) &&
        M.BeyondThree(Gap(R.P.P, R.Hoop), R.P.P.Y) &&
        ShotOpenness::Read(M,R.I,R.P.P,EFinish::Jumper).Band != ShotOpenness::EBand::Contested)
    {
        const auto Catch = R.CatchJumper();
        if (Catch.OpenThree && Catch.EV > 0 && !Catch.Risk && Catch.Hold >= R.T.ReadTime &&
            Catch.Release + R.T.Decision.ReleaseMarginS <= Deadline(M))
        {
            N.Edge = Catch.Cmd;
            N.Hold = Catch.Hold;
            return true;
        }
    }

    FCommands Finish;
    Finish.Move = Unit(R.Hoop - R.P.P);
    Finish.Shoot = true;
    FLook Best;
    bool GuardedPop = false;
    for (bool Turbo : {true, false})
    {
        Finish.Turbo = Turbo;
        const EFinish Kind = M.Choose(R.I, Finish);
        if (Kind != EFinish::Auto && Kind != EFinish::Power && Kind != EFinish::Lay)
            continue;
        if (Clear && Kind == EFinish::Lay && M.AttackingRim(R.I,Finish) && !M.FinishNow(R.I,Finish))
            continue;
        auto Shot = R.Look(Finish);
        // Price the first legal dunk release before a trailing shot blocker
        // can recover. Never shorten an authored lay or waive a certain stop.
        if ((Clear || FinishNow) && Kind != EFinish::Lay && Shot.Hold > R.T.ReadTime)
        {
            const auto Early = R.Look(Finish,R.T.ReadTime);
            if (Early.Utility > 0 && Early.EV >= Early.Floor && Early.Risk <= Shot.Risk &&
                Early.EV >= Shot.EV && Early.Release + R.T.Decision.ReleaseMarginS <= Deadline(M))
                Shot = Early;
        }
        if (Turbo && Kind==EFinish::Power && Shot.Risk>0 && M.Audit.Set.PopCatch(M.Id,R.I))
            GuardedPop = true;
        if (Turbo && G.Harness && G.Audit.Set.Forced>=0 && G.Audit.Set.PopCatch(G.Id,R.I))
            COURT_REPORT(TEXT("AWAY_PRICE live=%.3f range=%.3f launch=%.3f kind=%d risk=%.3f ev=%.3f floor=%.3f utility=%.3f"),
                G.Live,Gap(R.P.P,R.Hoop),Shot.Range,int(Kind),Shot.Risk,Shot.EV,Shot.Floor,Shot.Utility);
        if (Shot.Utility > Best.Utility && Shot.EV >= Shot.Floor)
            Best = Shot;
    }
    if (Best.Utility > 0)
    {
        N.Edge = Best.Cmd;
        N.Hold = Best.Hold;
        return true;
    }
    if (Help && !PullUp && !Edge.Continuation && !R.P.DeadDribble && PullUpAfterWin(G,R,Edge.Defender,Protected))
        return true;
    if (Gap(R.P.P, R.Hoop) <= R.T.Under || R.P.DeadDribble)
        return false;
    // A recovering guard can still block the first gather. Keep the
    // outside stride while it gains ground, then reprice on the next read.
    if (GuardedPop && (R.P.Velocity | Finish.Move) >= R.T.DriveSpeed)
    {
        const V2 Stride = Unit(R.P.Velocity);
        const double Ahead = (R.Hoop - R.P.P) | Stride;
        const V2 At = M.Bound(R.P.P + Stride * Ahead);
        const auto& Guard = M.A[ClosestRival(M,R.I,R.P.P)];
        if (Gap(At,R.Hoop) < Gap(R.P.P,R.Hoop) &&
            LineGap(Guard.P,R.P.P,At) > LineGap(Guard.P,R.P.P,R.Hoop) &&
            !BlockedDrive(R,At) && DriveApproachSpeed(M,N,R.P.P,Stride,M.Speed(R.I,true)) >= R.T.DriveSpeed)
        {
            N.Target = At;
            N.Run = N.Urgent = true;
            return true;
        }
    }
    if (DriveToRim(R, N, R.T.DriveSpeed))
        return true;
    if (Outlet.Open && Outlet.ExchangeLane && !Outlet.Unsafe && Outlet.Value >= 0)
    {
        Feed(G, R, Outlet.Receiver, false);
        return true;
    }
    // A second guard can close both shoulders during the gather. Brake
    // for the next read instead of handing the win back to setup/dribble.
    N.Target = R.P.P;
    N.Arrival = {};
    return true;
}

// Last check for ordinary movement, including setup targets outside Lane().
// Redirect before braking becomes impossible. The next read may see a switch.
void RedirectDrive(FMatch &G, const FPlanRead &R)
{
    auto &N = G.Plans[R.I];
    const auto &C = N.Edge;
    if (C.Pass || C.Shoot || C.Ultimate || !C.Flick.IsNearlyZero() ||
        !R.P.Free())
        return;
    const V2 From = R.P.P;
    // A sideline inset can change a free diagonal into a drive straight
    // at the guard's hip. Read the usable target before waiting again.
    if (!N.Bait && !R.P.DeadDribble && !R.P.Post.Active && !R.P.Committed &&
        R.P.Stationary >= R.T.Decision.MinHoldS && Gap(From,N.Target) > R.T.Decision.ArrivalM &&
        FMath::Abs(From.Y) >= R.T.Width*.5 - R.T.Drive.FullSpaceM)
    {
        const V2 Aim=CourtTarget(R.M,N.Target)-From;
        if ((Aim.Size() < R.T.Decision.ArrivalM ||
            DriveApproachSpeed(R.M,N,From,Unit(Aim),R.M.Speed(R.I,N.Run)) <
                R.T.Decision.ArrivalM/FMath::Max(.01f,R.T.Decision.MinHoldS)) && TurnCorner(R,N,false))
            return;
    }
    if (!BlockedDrive(R,N.Target)) return;
    const V2 Dir = Unit(N.Target - From);
    const double Speed = FMath::Max(0., R.P.Velocity | Dir);
    const double Brake = Speed * Speed / (2 * R.M.Braking(R.I));
    const double Look = Brake + R.M.Speed(R.I, N.Run) * (R.T.Decision.PerceptionS + 1 / R.T.Decision.Hz);
    const V2 To = From + (N.Target - From).GetClampedToMaxSize(Look);
    for (int J : R.M.RivalOrder(R.I))
    {
        const auto &Q = R.M.A[J];
        if (!InDrivePath(R, Q, To))
            continue;
        if (TurnCorner(R, N, R.M.Live <= N.AdvantageUntil))
            return;
        const auto Pass = R.Delivery();
        if (Pass.Open && Pass.Value >= 0 && !Pass.Risk &&
            Deadline(R.M) > Pass.Flight + R.T.Perfect + R.T.Decision.ReleaseMarginS)
        {
            N.Edge.Pass = true;
            N.Edge.PassTarget = Pass.Receiver;
            N.Edge.Move = Unit(Pass.End - From);
        }
        N.Target = From;
        N.Arrival = {};
        N.Run = N.Urgent = false;
        return;
    }
}
} // namespace HoopsAI
