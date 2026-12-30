#include "AICourt.h"
#include "AITravel.h"
#include "DriveRead.h"
#include "PostEntry.h"
#include "SetBook.h"
#include "QuickSets.h"
#include "HeroStyle.h"
#include "ShotOpenness.h"
#include "Scouting.h"
#include "LooseRace.h"
#include "LatePress.h"
#include "AIScreens.h"
#include "TrioPlay.h"
#include "AIAdvantage.h"
#include "AIHandle.h"
#include "AIDriveKick.h"
#include "CourtReport.h"

namespace HoopsAI
{
// Only copy things that can be read from the floor, animation or HUD.
static FHooper PublicPose(const FHooper &P)
{
    FHooper Q;
    Q.P = P.P;
    Q.Pose = P.Pose;
    Q.MoveClip = P.MoveClip;
    Q.SpinClearanceM = P.SpinClearanceM;
    Q.Bite = P.Bite;
    Q.EarnedBite = P.EarnedBite; // Visible loss, delayed with the same defender pose.
    // Only resolved contact is public. Never copy held inputs or screen calls.
    Q.Bowl.ScreenResult = P.Bowl.ScreenResult;
    Q.Bowl.ScreenBy = P.Bowl.ScreenBy;
    Q.Bowl.ScreenId = P.Bowl.ScreenId;
    Q.Bowl.ScreenLeft = P.Bowl.ScreenLeft;
    Q.Bowl.StumbleSpan = P.Bowl.StumbleSpan;
    Q.Left = P.Left;
    Q.ForwardRig = P.ForwardRig;
    Q.ScreenWindow = P.ScreenWindow;
    Q.SigMove=P.SigMove; Q.Buff=P.Buff;
    Q.PoseTime = P.PoseTime;
    Q.Down=P.Down; Q.Pinch=P.Pinch;
    Q.CatchJumper=P.CatchJumper; Q.Planted=P.Planted;
    Q.Stationary=P.Stationary;
    Q.Velocity = P.Velocity;
    Q.Face = P.Face;
    Q.Stride = P.Stride;
    Q.Fuel = P.Fuel;
    Q.Hot = P.Hot;
    Q.Meter = P.Meter;
    Q.Lock = P.Lock;
    Q.Stun = P.Stun;
    Q.Whiff = P.Whiff;
    Q.Retreat = P.Retreat;
    Q.Air = P.Air;
    Q.Rest = P.Rest;
    Q.AlleyLift = P.AlleyLift;
    Q.Landing = P.Landing;
    Q.NormalJump = P.NormalJump;
    Q.Blocks = P.Blocks;
    Q.RearClaw = P.RearClaw;
    Q.Sealed = P.Sealed;
    Q.Deck = P.Deck;
    Q.Rank = P.Rank;
    Q.Plant = P.Plant;
    Q.Palm = P.Palm;
    Q.Stance = P.Stance;
    Q.Sprinting = P.Sprinting;
    Q.Reach = P.Reach;
    Q.Victim = P.Victim;
    Q.Swipe = P.Swipe;
    Q.Shield = P.Shield;
    Q.Call = P.Call;
    Q.DeadDribble = P.DeadDribble;
    Q.StrongLeft = P.StrongLeft;
    Q.StepBackCard = P.StepBackCard;
    Q.CurtainChain = P.CurtainChain;
    Q.CrossAge = P.CrossAge;
    Q.Repeat = P.Repeat;
    Q.TravelM = P.TravelM;
    Q.Extra = P.Extra;
    Q.Caught = P.Caught;
    Q.Exposed = P.Exposed;
    Q.Lay = P.Lay;
    if (P.Lay)
    {
        // The running gather has a visible lead-in before the clip advances.
        // Read its clock, never the shooter's meter aim or release input.
        Q.LayElapsed = P.LayElapsed;
        Q.LaySpan = P.LaySpan;
        Q.MidDrive = P.MidDrive;
        Q.LeadS=P.LeadS; Q.LeadM=P.LeadM; Q.LeadLaunchAge=P.LeadLaunchAge;
        Q.GroundRate=P.GroundRate; Q.RunIn=P.RunIn;
        Q.LayLeft=P.LayLeft; Q.LeadTurbo=P.LeadTurbo;
    }
    Q.CrossShot=P.CrossShot;
    Q.Hold = P.Hold;
    Q.Committed = P.Committed;
    if (P.Pose=="Fadeaway") Q.PostReleaseLift=P.PostReleaseLift;
    Q.Broken = P.Broken;
    if (P.Committed || P.Lay)
    {
        Q.Finish = P.Finish;
        Q.Lean = P.Lean;
        // The defender can recognize the post turn. Copying its meter
        // offset too would make the defender wait through the turn twice.
        if (P.Finish==EFinish::Fade)
            Q.ScoreStyle=P.PostTurnS>0 ? EScoreStyle::PostTurn : P.ScoreStyle;
    }
    // The handler can see a pick arriving on the same delayed sample as
    // the plant. Do not expose the requested target or the caller's input.
    if (P.Route == ERoute::Set || P.Route == ERoute::Approach || P.Route == ERoute::PostSeal)
    {
        Q.Route = P.Route;
        Q.RouteTime = P.RouteTime;
    }
    return Q;
}

FCommands Receive(const FMatch &M, int I, const FHooper &P, V2 To, float Left, float Dt)
{
    FCommands C;
    V2 Offset = To - P.P;
    // Turn up the baseline side of a finisher's flare once the pass is
    // within reach. Preserve width against the drop instead of stopping
    // outside the pocket or turning back into the recovering guard.
    const double Pocket = M.T.Pass.CatchReachM - M.T.Decision.ArrivalM;
    if (M.Audit.Set.PopCatch(M.Id, I) && M.Data[I].Finish >= M.Data[I].Range &&
        Left <= M.T.Decision.PerceptionS + 1 / M.T.Decision.Hz && Offset.Size() < Pocket)
    {
        const V2 Baseline = Unit(V2(M.Rim(M.Team).X - To.X, 0));
        // Once level, don't steer back across the flight. Lead the
        // foot turn along the chord inside the legal catch circle.
        const double Width = FMath::Clamp(-Offset.Y, -Pocket, Pocket);
        Offset += Baseline * FMath::Sqrt(Pocket * Pocket - Width * Width) + V2(0, Width);
    }
    else if ((Offset | P.Velocity) < 0 && P.Velocity.Size() > M.T.SharedReference.MovementSmallDeltaMps)
        return C;
    // Price the catch with the speed already moving into the lane. A
    // standing receiver can need a burst where a runner can simply coast.
    const double Seconds=FMath::Max(Left,Dt);
    const double Distance=Offset.Size(), Normal=M.Speed(I);
    const V2 Toward=Unit(Offset);
    const double Entry=P.Velocity|Toward;
    const double Shortfall=Distance-AdvanceM(M,I,Entry,Normal,Seconds,false);
    C.Turbo=P.CanSprint() && (P.Hot || P.Fuel>=Dt*M.T.SprintCost) &&
        Shortfall>(P.Sprinting ? 0. : M.T.Decision.ArrivalM);
    const double Cap=M.Speed(I,C.Turbo);
    double Wanted=FMath::Min(Cap,Distance/Seconds);
    const double Projected=AdvanceM(M,I,Entry,Wanted,Seconds,C.Turbo);
    Wanted=FMath::Clamp(Wanted+(Distance-Projected)/Seconds,0.,Cap);
    C.Move=Toward*(Wanted/Cap);
    return C;
}

void Project(const FMatch &M, int I, FHooper &P, float Dt, const V2 *Target)
{
    if (M.ProjectBite(P, Dt, Target))
        return;
    const auto &T = M.T;
    auto Dec = [&](float &F) { F = FMath::Max(0.f, F - Dt); };
    V2 Delta{};
    bool Free = P.Free();
    if (P.Air)
    {
        Delta = P.Stride * FMath::Min(FMath::Clamp(P.Air+Dt-M.Windup(P),0.f,Dt), M.AirTime(P) - P.Air);
        P.Air += Dt;
        if (P.Air >= M.AirTime(P))
        {
            P.Air = 0;
            P.Lock = M.BlockRecovery(P);
            P.RearClaw = P.NormalJump = false;
        }
    }
    else if (P.CrossAge || P.Extra)
    {
        const auto &Profile = M.MoveTiming(P.MoveClip);
        Delta = P.Extra ? P.Stride * (T.BonusStepM * FMath::Min(Dt, P.Extra) / T.BonusStepS)
                        : M.HandleDelta(P, P.CrossAge, FMath::Min(Profile.BreakResolveS, P.CrossAge + Dt));
        if (P.CrossAge && (P.CrossAge += Dt) >= Profile.BreakResolveS)
        {
            P.CrossAge = 0;
            P.CurtainChain = false;
        }
        Dec(P.Extra);
    }
    else if (P.Lay)
    {
        // Read the visible approach from the delayed frame. The choice of
        // shoulder and the decision to dunk at the plant are still hidden.
        if (P.LaySpan<=0) P.LaySpan=M.MoveTiming(P.MoveClip).LayTime;
        const float Before=P.LayElapsed;
        P.LayElapsed=FMath::Min(P.LaySpan,Before+Dt);
        const auto Stride=GatherStride(M,I,P,Before);
        Delta=Stride.Delta;
        P.Lay+=Stride.Step;
        if (Dt>0) P.Velocity=Delta/Dt;
    }
    else if (Free || P.Broken || P.Whiff)
    {
        V2 Desired = P.Velocity;
        if (Target)
        {
            V2 To = *Target - P.P;
            const bool Burn=!P.Lock && P.CanSprint() && !To.IsNearlyZero();
            P.Sprinting=Burn && M.RunReady(P,To,P.Velocity);
            const double Cap = P.Lock ? M.Speed(I)*(P.Broken ? T.StumbleSpeedScale : T.Slow)
                                      : M.Speed(I,P.Sprinting);
            Desired = M.FootSpeed(P.Face, Unit(To)*FMath::Min(Cap,FMath::Sqrt(2*M.Braking(I)*To.Size())),I);
            if (Burn && !P.Hot) P.Fuel=FMath::Max(0.f,P.Fuel-Dt*T.SprintCost);
        }
        if (!Target && P.Sprinting && !P.Hot)
            P.Fuel = FMath::Max(0.f, P.Fuel - Dt * T.SprintCost);
        if (!P.Fuel)
            Desired = Desired.GetClampedToMaxSize(M.Speed(I));
        P.Velocity = M.Motor(I,P.Velocity,Desired,Dt,P.Sprinting && P.Fuel>0);
        Delta = P.Velocity * Dt;
        if (P.Plant && P.Velocity.Size() <= T.PlantSpeed)
            P.Plant += Dt;
        else
            P.Plant = 0;
    }
    for (int J : M.RivalOrder(I))
    {
        const auto &Q = M.A[J];
        const bool PostPin=Q.Route==ERoute::PostSeal && Q.Mark==I && Q.RouteTime>0 &&
            Q.Free() && Q.Velocity.Size()<.6;
        if (P.Air || Q.Air || (!Q.Sealed && !PostPin && Q.Route != ERoute::Set && I != M.Owner))
            continue;
        V2 N = Unit(P.P - Q.P);
        if (Gap(P.P + Delta, Q.P) < T.Gap && (N | Delta) < 0)
            Delta -= N * (N | Delta);
    }
    // A closeout can carry a helper past the line. Preserve the ground
    // still to cover instead of projecting them straight onto the sideline.
    P.P = P.P==M.Bound(P.P) ? M.Bound(P.P+Delta) : P.P+Delta;
    if (P.Route == ERoute::Approach)
        Dec(P.RouteTime);
    Dec(P.Lock);
    Dec(P.Bowl.ScreenLeft);
    Dec(P.Stun);
    Dec(P.Down);
    if (!P.Stun)
        P.Bowl.StumbleSpan = 0;
    Dec(P.Whiff);
    Dec(P.Reach);
    M.AdvanceSwipe(P,Dt);
    Dec(P.Exposed);
    Dec(P.Shield);
    Dec(P.Palm);
    P.Caught += Dt;
    if (P.Hold)
        P.Hold += Dt;
}

float ETA(const FMatch &M, int I, V2 At, float Radius)
{
    FHooper P = M.A[I];
    float Step = 1 / M.T.Verification.SimulationHz, Time = 0;
    while (Time < M.T.Decision.RolloutS && Gap(P.P, At) > Radius + M.T.Decision.ArrivalM)
    {
        M.Turn(P, At, Step, I);
        Project(M, I, P, Step, &At);
        Time += Step;
    }
    const V2 To=At-P.P;
    const double Remaining=To.Size()-Radius-M.T.Decision.ArrivalM;
    return Time+P.Lock+TravelTime(M,I,P.Velocity|Unit(To),Remaining,P.Fuel);
}
} // namespace HoopsAI

// The last defender can stop sliding as the receiver changes direction.
// Check that stationary reach as well as the full-speed projection before
// committing to a long, flat pass out of an open driving lane.
static void ProtectDrive(const FMatch& M,int I,FIntent& Plan)
{
    using namespace HoopsAI;
    auto& C=Plan.Edge;
    const auto& H=M.A[I];
    if (!C.Pass || C.Lob || C.TrapOutlet || C.Ultimate || M.Phase!=EPlay::Carry || I!=M.Owner || M.Ultimate ||
        M.Clock<3 || (M.Time<3) || !M.InFrontcourt(H.P) ||
        H.DeadDribble || H.Post.Active || H.Committed || !H.Free()) return;
    const int J=M.PassChoice(I,C.Move,C.PassTarget);
    if (J<0) return;
    const V2 To=M.Lead(M.A[J]), Path=To-H.P;
    const double Len=Path.Size();
    if (Len<3.6 || M.OverheadLane(I,To) || M.IsBouncePass(I,To)) return;
    const V2 Dir=Path/Len;
    bool Cut=false;
    for (int D:M.RivalOrder(I))
    {
        const auto& Q=M.A[D];
        if (Q.Down || Q.Stun || Q.Broken || Q.Air || Q.LaidOutByScreen()) continue;
        const double Along=(Q.P-H.P)|Dir;
        if (Along<1.8 || Along>Len-.18) continue;
        const V2 Meet=H.P+Dir*Along;
        if (LineGap(Meet,Q.P,Q.P+Q.Velocity*.14)<M.PickReach(I,D,false)) Cut=true;
    }
    if (!Cut) return;
    const V2 Ahead=Unit(M.Rim(M.Team)-H.P);
    for (double Angle:{0.,-32.,32.})
    {
        const V2 Step=Ahead.GetRotated(Angle);
        const V2 End=H.P+Step*1.6;
        bool Room=true;
        for (int D:M.RivalOrder(I))
            if (!M.A[D].Down && LineGap(M.A[D].P,H.P,End)<M.T.Gap+.25) Room=false;
        if (!Room || DriveApproachSpeed(M,Plan,H.P,Step,4.)<2.) continue;
        C={};
        Plan.Target=End;
        Plan.Run=Plan.Urgent=true;
        return;
    }
}

namespace
{
// Perception runs at the normal cadence. Give ordinary movement choices
// four reads at 20 Hz, with steering, collision and braking still live.
constexpr float ChoiceSeconds=.20f;

bool MovingPlan(const FMatch& G,int I)
{
    const auto& P=G.A[I];
    const auto& N=G.Plans[I];
    const auto& C=N.Edge;
    return G.Phase==EPlay::Carry && !G.HumanControlled(I) &&
        P.Free() && !P.Stun && !P.Sealed && !P.Post.Active && !P.DeadDribble &&
        !P.Committed && !N.PlantJumper && !N.HoldPost && !N.FollowFake &&
        N.JumpAt<0 && N.ReachAt<0 && !N.CalledPick && !N.PickSide &&
        P.Route!=ERoute::Set && P.Route!=ERoute::Approach &&
        !C.Shoot && !C.Pass && !C.Jump && !C.Reach && !C.Ultimate && !C.Post &&
        !C.Pick && !C.Spin && C.Flick.IsNearlyZero() && N.Arrival.IsNearlyZero();
}

}

bool FMatch::ContinueChoice(const FMatch& View,int I) const
{
    const auto& G=*this;
    const auto& N=G.Plans[I];
    const auto& P=G.A[I];
    if (N.ChosenAt<0 || G.Live+.00001f>=N.ChosenAt+ChoiceSeconds ||
        N.Id!=G.Id || N.Owner!=G.Owner || N.Phase!=G.Phase || N.Selected!=G.Selected ||
        N.ChoiceMark!=P.Mark || N.ChoiceRoute!=P.Route || !MovingPlan(G,I)) return false;
    // New live threats, deadlines and completed routes can invalidate a
    // choice. Use only the delayed view for any other player's actions.
    const auto& H=View.A[View.Owner];
    // An off-ball big can still own the same mark when the ball enters
    // the lane. Cancel the old run to the perimeter on that first read.
    if (View.Audit.Trio.PaintGuard==I && P.Route!=ERoute::Help) return false;
    // A new help call or a drive closing a deliberate cushion cannot wait
    // for the rest of an idle stance. React only to the perceived court.
    if (G.TeamOf(I)!=G.Team)
    {
        // CoverPaint can keep the same mark and Recover route while
        // replacing a wing target. React both on the call and on release.
        const bool RunningToRim=P.Route==ERoute::Recover && N.Target==View.Rim(View.Team);
        if ((View.Audit.Trio.PaintRunner==I)!=RunningToRim) return false;
        if ((View.Audit.Help.Helper==I)!=(P.Route==ERoute::Help) && View.Audit.Trio.PaintGuard!=I) return false;
        if (N.GuardDepthM>View.T.Defense.CushionM && P.Mark==View.Owner &&
            (H.Velocity | (View.Rim(View.Team)-H.P).GetSafeNormal())>View.DefenseRules.SetSpeedMps) return false;
    }
    if (H.Hold || H.Lay || H.Throw.Left || H.Air || View.Ultimate ||
        HoopsAI::Deadline(View)<=View.T.Shot.DesperationBelowS ||
        (G.Audit.Set.Trip==G.Id && G.Audit.Set.Index>=0 && G.Audit.Set.Phase>=0 &&
         G.Audit.Set.Exit==HoopsAI::FSetCall::None)) return false;
    if (I==G.Owner)
    {
        if (G.ThreatState.Move!=TripleThreat::EMove::None ||
            (P.P-G.Rim(G.Team)).Size()<=G.DunkLimits.RimAttackM) return false;
        for (int S:G.Teammates(I))
            if (G.A[S].Route==ERoute::Set) return false;
        if (HoopsAI::DriveKickAvailable(View, I)) return false;
    }
    return (N.Target-P.P).Size()>.2 || N.Stance;
}

// A defender sealing the middle can trap a dribbler against the sideline
// alone. Use the same observed hip for the handler and the outlet.
static int SidelineGuard(const HoopsAI::FPlanRead &R)
{
    using namespace HoopsAI;
    const auto &M = R.M;
    const auto &P = R.P;
    const auto &T = R.T;
    if (M.Phase != EPlay::Carry || M.Ultimate || LastTrip(M) ||
        P.Stun || P.Post.Active || P.Committed || P.Hold || P.Lay || P.Air ||
        !M.InFrontcourt(P.P) || FMath::Abs(P.P.X) < FMath::Abs(R.Hoop.X) - M.ThreeLine() ||
        FMath::Abs(P.P.Y) < T.Width * .5 - T.Drive.FullSpaceM ||
        (M.Audit.Set.Trip == M.Id && M.Audit.Set.Manual))
        return INDEX_NONE;
    const V2 In = Unit(R.Hoop - P.P);
    int Guard = INDEX_NONE;
    double Near = T.Drive.FullSpaceM;
    for (int J : M.RivalOrder(R.I))
    {
        const auto &Q = M.A[J];
        if (Q.Stun || Q.Broken || Q.Down || Q.Air || Q.LaidOutByScreen()) continue;
        const V2 Hip = Q.P - P.P;
        const double Distance = Hip.Size();
        if (Distance > Near || Hip.Y * P.P.Y >= 0 || (Hip | In) <= T.Decision.ArrivalM ||
            FMath::Abs(Hip ^ In) >= T.Partner.LaneClearM) continue;
        Guard = J;
        Near = Distance;
    }
    return Guard;
}

// Elect one outlet from the common observation, before each player substitutes
// their own current position. A called screen, cut or roll keeps its assignment.
// Use the same perceived pressure for the ball and the receiver. A
// trailing defender alone should never stop a clean drive.
static bool UnblockedLane(const HoopsAI::FPlanRead& R)
{
    for (int D:R.M.Opponents(R.I))
    {
        const auto& Q=R.M.A[D];
        if (!Q.Down && !Q.Stun && !Q.Broken && HoopsAI::InDrivePath(R,Q,R.Hoop)) return false;
    }
    return true;
}

static bool HandleRelief(const FMatch& M)
{
    using namespace HoopsAI;
    const int H=M.Owner;
    if (M.Phase!=EPlay::Carry || !M.IsPlayer(H) || M.Ultimate || !M.Dribbling ||
        M.SecureHandle(H)>=60 || Deadline(M)<2.5f ||
        (M.Audit.Set.Trip==M.Id && M.Audit.Set.Manual)) return false;
    const auto& P=M.A[H];
    if (P.Lay || P.Post.Active || P.Hold || P.Committed || P.CrossAge || P.Throw.Left ||
        P.Velocity.Size()<.65 || Gap(P.P,M.Rim(M.Team))<3. || UnblockedLane(FPlanRead(M,H))) return false;
    for (int J:M.Opponents(H))
    {
        const auto& D=M.A[J];
        const V2 To=D.P-P.P;
        if (!D.Down && !D.Stun && !D.Air && !D.Broken && !D.Whiff &&
            To.Size()<M.T.StealRange+.25 && M.Facing(D,P.P) &&
            (Unit(To)|Unit(P.Velocity))>-.25 && M.StealRating(J)+10>=M.SecureHandle(H)) return true;
    }
    return false;
}

static int ReliefOutlet(const FMatch& G,const FMatch& M,V2& Spot)
{
    using namespace HoopsAI;
    int Best=-1;
    double Value=-1.e6;
    const int H=M.Owner;
    const V2 From=M.A[H].P;
    for (int J:M.Teammates(H))
    {
        const auto& P=M.A[J];
        if (G.HumanControlled(J) || !P.Free() || P.Cut || P.Route==ERoute::Roll ||
            P.Route==ERoute::PostSeal || ScreenInProgress(G.A[J],G.Plans[J]) ||
            M.SecureHandle(J)<=M.SecureHandle(H) || Gap(P.P,M.Rim(M.Team))<3.) continue;
        for (double Angle:{0.,45.,-45.,90.,-90.})
        {
            const V2 At=M.Bound(From+Unit(P.P-From).GetRotated(Angle)*3.6);
            if (Gap(At,From)<2.5 || Gap(At,P.P)>6.) continue;
            double Clear=4;
            for (int D:M.Opponents(H))
                Clear=FMath::Min(Clear,LineGap(M.A[D].P,From,At)+.4*Gap(At,M.A[D].P));
            const double Score=Clear-.42*Gap(At,P.P)+.025*M.SecureHandle(J);
            if (Score>Value) { Value=Score; Best=J; Spot=At; }
        }
    }
    return Best;
}

static int SidelineOutlet(const FMatch &G, const FMatch &M, V2 &At)
{
    using namespace HoopsAI;
    const auto &T = M.T;
    if (M.Phase != EPlay::Carry || !M.IsPlayer(M.Owner) || Deadline(M) <= T.Shot.DesperationBelowS ||
        SidelineGuard(FPlanRead(M, M.Owner)) == INDEX_NONE)
        return INDEX_NONE;

    const V2 From = M.A[M.Owner].P, Hoop = M.Rim(M.Team);
    const V2 Up = -Unit(Hoop);
    const V2 In(0, From.Y > 0 ? -1. : 1.);
    const double Range = M.ThreeLine() + T.Decision.ArrivalM;
    const V2 Wing = From + Up * (T.Partner.SpaceM - T.Pass.AheadM) + In * T.Pass.AheadM;
    At = Hoop + (Wing - Hoop).GetClampedToMaxSize(Range);
    if (((At - From) | Up) < T.Pass.OpenM) return INDEX_NONE;

    int Show = INDEX_NONE;
    double Near = T.Partner.SetRangeM;
    for (int J : M.Teammates(M.Owner))
    {
        const auto &P = M.A[J];
        const auto &Role = G.A[J];
        if (G.HumanControlled(J) || !P.Free() || P.Stun || Role.Cut || ScreenInProgress(Role, G.Plans[J]) ||
            Role.Route == ERoute::Roll || (Role.Route == ERoute::Pop && Role.RouteTime) ||
            Role.Route == ERoute::PostSeal || Gap(P.P, Hoop) < T.Defense.HelpInM)
            continue;
        const double Distance = Gap(P.P, At);
        if (Distance < Near) { Show = J; Near = Distance; }
    }
    return Show;
}

// Both off-ball players read the same opening, before the per-seat plans.
static int PlanOutlets(FMatch &G, const FMatch &M, V2 &Spot)
{
    const int Outlet = SidelineOutlet(G, M, Spot);
    G.Audit.RimCutter = Outlet < 0 ? HoopsAI::OpenRimCutter(G, M) : INDEX_NONE;
    if (Outlet<0 && G.Audit.RimCutter<0 && HandleRelief(M)) return ReliefOutlet(G,M,Spot);
    return Outlet;
}

static void ExitSideline(FMatch &G, const HoopsAI::FPlanRead &R)
{
    using namespace HoopsAI;
    const auto &M = R.M;
    const auto &T = R.T;
    const auto &P = R.P;
    auto &N = G.Plans[R.I];
    const auto &C = N.Edge;
    const float Time = Deadline(M);
    if (C.Pass || C.Shoot || C.Ultimate || !C.Flick.IsNearlyZero() ||
        N.Bait || P.DeadDribble || Time <= T.ReadTime + T.Shot.LastReleaseBufferS)
        return;

    const int Guard = SidelineGuard(R);
    if (Guard == INDEX_NONE) return;
    const V2 From = P.P;
    const V2 In(0, From.Y > 0 ? -1. : 1.);
    const V2 Up = -Unit(R.Hoop);
    const V2 Aim = CourtTarget(M, N.Target) - From;
    if ((Aim | In) > T.Decision.ArrivalM && !BlockedDrive(R, R.Hoop)) return;

    // A reset pass must move inside and leave time to attack. On a
    // short clock accept an immediate scoring catch or a feed inside.
    int To = -1;
    float Best = 0;
    for (int J : M.Teammates(R.I))
    {
        if (!M.CanReceive(J) || !M.A[J].Free()) continue;
        const auto Pass = R.DeliveryTo(J);
        if (!Pass.ExchangeLane || Pass.Unsafe || Pass.Value <= Best || Pass.Risk > T.Pass.MaxRisk * .5f ||
            (!Pass.Open && Pass.Risk > 0) || !M.InFrontcourt(Pass.End) ||
            Time <= Pass.Flight + T.Decision.PerceptionS + T.Perfect + T.Decision.ReleaseMarginS)
            continue;
        const bool Scoring = Pass.OpenPoints || Pass.KickEV > 0 || (Pass.Open && Gap(Pass.End, R.Hoop) < T.Defense.HelpInM);
        if (!Scoring && (Time < Pass.Flight + T.Shot.DesperationBelowS ||
            (Time <= T.Shot.BestLookByS && Gap(Pass.End, R.Hoop) > T.Partner.SpaceM) ||
            (J == M.Passer && P.Caught < T.Pass.ReturnLockS) || Gap(Pass.End, R.Hoop) > M.ThreeLine() + T.Decision.ArrivalM ||
            FMath::Abs(Pass.End.Y) > FMath::Abs(From.Y) - T.Pass.AheadM))
            continue;
        Best = Pass.Value;
        To = J;
    }
    if (To >= 0)
    {
        N.Edge = AimKick(R, To);
        CommitKick(G, R.I, N.Edge);
        N.Target = From;
        N.Run = N.Urgent = false;
        N.Arrival = {};
        N.EscapeUntil = 0;
        return;
    }

    // Keep an earned path around the defender. Otherwise try the middle
    // before giving up ground. A tight turn up the hip can start at a walk.
    if ((Unit(Aim) | In) > .5 && !BlockedDrive(R, N.Target) &&
        DriveApproachSpeed(M, N, From, Unit(Aim), M.Speed(R.I, N.Run)) >= T.DriveSpeed) return;
    auto Step = [&](V2 Direction, bool Retreat)
    {
        const V2 At = CourtTarget(M, From + Direction * T.Drive.FullSpaceM);
        const V2 Delta = At - From;
        if (BlockedDrive(R, At) || (Retreat && (Delta | Up) <= T.Decision.ArrivalM)) return false;
        const double Speed = DriveApproachSpeed(M, N, From, Retreat ? Unit(Delta) : Direction, M.Speed(R.I, true));
        if (Retreat ? Speed <= T.PlantSpeed : Speed < T.DriveSpeed)
            return false;
        N.Target = N.Escape = At;
        N.Run = N.Urgent = true;
        N.Arrival = {};
        N.EscapeUntil = G.Live + T.Decision.RolloutS;
        return true;
    };
    for (double Bias : {0., -.5, .5, -1., 1., 2., 4., 8.})
        if (Step(Unit(In + Up * Bias), false)) return;
    const V2 Tangent = Across(Unit(M.A[Guard].P - From));
    Step((Tangent | Up) < 0 ? -Tangent : Tangent, true);
}

void FMatch::ObserveCourt(float Dt)
{
    using namespace HoopsAI;
    Audit.TrioMotion.Update(*this);
    ScreenUse::Track(*this);
    if ((Phase==EPlay::Pass || Phase==EPlay::Carry) && Audit.Set.Phase>=0)
        ReleaseLateSet(*this,Dt);
    if (IsPlayer(Owner) && Audit.EntryId[Owner] != Id &&
        (Phase == EPlay::Tell || Phase == EPlay::Shot || Phase == EPlay::Dunk ||
         (Phase == EPlay::Carry && A[Owner].CrossAge && Gap(A[Owner].P, Rim(Team)) <= T.Arc)))
    {
        const double Side = Phase == EPlay::Carry ? A[Owner].P.Y : Origin.Y;
        if (FMath::Abs(Side) > T.Decision.ArrivalM)
        {
            Audit.EntrySide[Owner] = Side > 0 ? 1 : -1;
            Audit.EntryId[Owner] = Id;
        }
    }
    if (Harness)
    {
        Audit.ObserveDribble(*this);
        const bool Fake = Phase == EPlay::Carry && A[Owner].Pose == "PumpFake" && A[Owner].PoseTime > 0;
        if (Fake && !Audit.FakeVisible)
        {
            ++Audit.Fakes[Team];
            COURT_REPORT(TEXT("AI FAKE seed=%d live=%.3f shooter=%d"), Audit.Seed, Live, Owner);
        }
        Audit.FakeVisible = Fake;
        const int J = Audit.PendingBite;
        if (J >= 0 && A[J].NormalJump && A[J].Air)
        {
            ++Audit.Bites;
            Audit.BitePossession = Id;
            Audit.BiteTeam = Team;
            COURT_REPORT(TEXT("AI BITE seed=%d live=%.3f defender=%d"), Audit.Seed, Live, J);
        }
        Audit.PendingBite = -1;
    }
    auto &S = Samples.AddDefaulted_GetRef();
    S.At = Live;
    S.OutletCall = Phase == EPlay::Carry && Plans[Owner].Id == Id &&
                   Plans[Owner].Owner == Owner && Plans[Owner].Escapes >= 2;
    // Retain a visible swat across the loose-ball phase and offensive
    // recovery. A new possession or a new attempt cancels this memory.
    if (BlockedAttempt)
        S.BlockAt = Live;
    else if (Samples.Num() > 1 && Samples.Last(1).Id == Id &&
             (Phase == EPlay::Carry || Phase == EPlay::Pass))
        S.BlockAt = Samples.Last(1).BlockAt;
    S.Phase = Phase;
    S.Owner = Owner;
    S.Id = Id;
    S.Selected = Selected;
    S.Clock = Clock;
    S.Time = Time;
    S.OT = OT;
    S.Ball = Ball;
    S.Elapsed = Elapsed;
    S.Duration = Duration;
    S.Transition = Transition;
    S.Leader = Leader;
    S.Reserved = Reserved;
    S.Passer = Passer;
    S.Receiver = PassReceiver;
    S.HeldHandler = HeldHandler;
    S.HeldDefender = HeldDefender;
    S.Ultimate = Ultimate;
    S.OopFinish = OopFinish;
    S.PosterLocked = PosterLocked;
    S.Bank = Bank;
    S.Fade = Fading;
    S.Lay = Scoop;
    S.PlainDribble = Phase == EPlay::Carry && IsPlayer(Owner) && Dribbling && !A[Owner].CrossAge &&
        !A[Owner].Extra && !A[Owner].Lay && !A[Owner].Committed;
    S.Rate = PassRate;
    S.LobFlight=LobFlight;
    S.ScreenFlight=ScreenFlight;
    S.ReleaseLane=ReleaseLane;
    S.Spill=Spill;
    S.SpillHeight=Z;
    S.BounceFlight=BounceFlight;
    if (Phase != EPlay::Carry)
    {
        S.From = Origin;
        S.To = Goal;
    }
    if (Phase == EPlay::Dunk || Phase == EPlay::Shot)
        S.Carom = ReboundSpot;
    S.ReboundAvailable = ReboundAvailable;
    for (int I : Players())
    {
        S.Player[I] = PublicPose(A[I]);
        S.Player[I].GuardState = A[I].GuardState;
        if (A[I].Route == ERoute::Roll ||
            (A[I].ScreenWindow.Trip==Id && Live<A[I].ScreenWindow.SetUntil))
            S.Player[I].Route = A[I].Route;
    }
    for (int K : {0, 1})
    {
        S.Score[K] = Score[K];
        S.Reach[K] = TeamReach[K];
    }
    const float Delay = T.Decision.PerceptionS;
    while (Samples.Num() > 1 && Samples[1].At <= Live - Delay + .00001f)
        Samples.RemoveAt(0, 1, EAllowShrinking::No);
    auto &Seen = Samples[0];
    if (Live - Seen.At + .00001f < Delay || Live + .00001f < NextRead)
        return;
    // An old shot or box-out sample cannot consume the first decision
    // after a live turnover. Keep the same perception delay.
    if (Seen.Id != Id && AfterLiveStop(T.Pass.OutletWindowS)) return;
    NextRead = Live + 1 / T.Decision.Hz;
    // The owner feels her own takeoff immediately. Only the airborne
    // decision may use the carry sample. All other seats wait as usual.
    const bool Takeoff = Seen.Phase == EPlay::Carry && Phase == EPlay::Dunk &&
        CanJumpPass(Owner) && ((Basics || LocalTeams) ? Cpu[Owner] : Owner != Selected);
    if (Seen.Id != Id || Seen.Owner != Owner || (Seen.Phase != Phase && !Takeoff) || Seen.Selected != Selected)
    {
        if (CanJumpPass(Owner) && ((Basics || LocalTeams) ? Cpu[Owner] : Owner != Selected))
            TraceKick(*this,-1,TEXT("jump"),TEXT("staleSample"),{},-1,-1);
        return;
    }
    FMatch View;
    View.DunkLimits = DunkLimits;
    // Forecast with the movement rules in effect, even on a replay
    // recorded with the first-step burst disabled.
    View.FirstStepEnabled = FirstStepEnabled;
    View.PlayThroughScreens = PlayThroughScreens;
    View.LateClockFades = LateClockFades;
    if (Seen.Phase == EPlay::Carry) View.FinishHistory=FinishHistory;
    View.PostRules = PostRules;
    View.PassFacing = PassFacing;
    View.PassReceiver = Seen.Receiver;
    View.HeldHandler = Seen.HeldHandler;
    View.HeldDefender = Seen.HeldDefender;
    View.T = T;
    View.Economy = Economy;
    View.CourtScale = CourtScale;
    View.ThreeRadiusM = ThreeRadiusM;
    View.CornerThreeM = CornerThreeM;
    View.MaxPace = MaxPace;
    View.OnBallSpeedScale = OnBallSpeedScale;
    View.OffBallSpeedScale = OffBallSpeedScale;
    View.BrakeMps2 = BrakeMps2;
    View.SlowMps2 = SlowMps2;
    View.SkillAirS = SkillAirS;
    View.SkillSpeedMps = SkillSpeedMps;
    View.Legs = Legs;
    View.DefenseRules = DefenseRules;
    View.BowlRules = BowlRules;
    View.AlleyRules = AlleyRules;
    for (int Side : {0, 1})
        View.AlleyAttempts[Side] = AlleyAttempts[Side];
    // The lob and raised hand are visible only after the phase passed
    // the ordinary perception gate. Never expose the outcome draw.
    if (Phase == EPlay::Dunk && Alley.Valid())
    {
        View.Alley.FlightSeconds=Alley.FlightSeconds;
        View.Alley.PlantFraction=Alley.PlantFraction;
        View.Alley.Hoop=Alley.Hoop;
        View.Alley.RunStart=Alley.RunStart;
        View.Alley.PlantS=Alley.PlantS;
        View.Alley.ContactS=Alley.ContactS;
        View.Alley.RimZ=Alley.RimZ;
        View.Alley.Index = Alley.Index;
        View.Alley.Grip = Alley.Grip;
        View.Alley.GripOffset = Alley.GripOffset;
        View.Alley.Release = Alley.Release;
        View.Alley.Catch = Alley.Catch;
        View.Alley.Apex = Alley.Apex;
        View.Alley.FlightRate=Alley.FlightRate;
        View.Alley.ScreenFlight=Alley.ScreenFlight;
        View.Alley.RipBonusM=Alley.RipBonusM;
        View.Alley.BurstEnd = Alley.BurstEnd;
        View.Alley.Reaction = Alley.Reaction;
        View.Alley.PosterMark = Alley.PosterMark;
    }
    View.Human = Human;
    View.LocalTeams = LocalTeams;
    View.Selected = Seen.Selected;
    View.Owner = Seen.Owner;
    View.Dribbling = Seen.PlainDribble;
    View.Id = Seen.Id;
    View.Team = TeamOf(Seen.Owner);
    View.Phase = Seen.Phase;
    float Age = Live - Seen.At;
    View.Audit.SampleAge = Age;
    View.Audit.Seed = Audit.Seed;
    View.Live = Live;
    View.Audit.Set = Audit.Set;
    if (Phase == EPlay::Carry)
        View.Plans[Owner].Escapes = Seen.OutletCall ? 2 : 0;
    View.ControlAt=ControlAt; View.Takeaway=Takeaway; View.FeedSpot=FeedSpot;
    View.Grace=Grace; View.Victims=Victims;
    View.Clock = Seen.Clock - Age;
    View.Time = Seen.Time - Age;
    View.OT = Seen.OT;
    View.Elapsed = View.Alley.Valid() ? View.Alley.Advance(Seen.Elapsed,Age) : Seen.Elapsed+Age;
    View.Duration = Seen.Duration;
    View.Ball = Seen.Ball;
    View.Origin = Seen.From;
    View.Goal = Seen.To;
    View.PassRate = Seen.Rate;
    View.LobFlight=Seen.LobFlight;
    View.ScreenFlight=Seen.ScreenFlight;
    View.ReleaseLane=Seen.ReleaseLane;
    View.Spill=Seen.Spill;
    View.BounceFlight=Seen.BounceFlight;
    View.ReboundSpot = Seen.Carom;
    View.ReboundAvailable = Seen.ReboundAvailable;
    View.Leader = Seen.Leader;
    View.Reserved = Seen.Reserved;
    View.Passer = Seen.Passer;
    View.Audit.KickId = Audit.KickId;
    View.Audit.KickFrom = Audit.KickFrom;
    View.Audit.KickTo = Audit.KickTo;
    View.Audit.KickAt = Audit.KickAt;
    View.ThreatState = ThreatState;
    View.Ultimate = Seen.Ultimate;
    View.OopFinish = Seen.OopFinish;
    View.PosterLocked = Seen.PosterLocked;
    View.PosterMarginPct = PosterMarginPct;
    View.PosterReachM = PosterReachM;
    View.BlockedAttempt = Live - Seen.BlockAt < T.Pass.OutletWindowS;
    View.Scoop = Seen.Lay;
    if (Seen.Phase==EPlay::Shot && !Seen.Ultimate)
    {
        View.ShotSocketOffset=ShotSocketOffset;
        for (int J:Players()) View.BlockClose[J]=BlockClose[J];
    }
    View.Bank = Seen.Bank;
    View.Passives = Passives;
    View.Fading = Seen.Fade;
    View.Transition = Seen.Transition;
    View.SwipeStart = SwipeStart;
    for (int K : {0, 1})
    {
        View.Score[K] = Seen.Score[K];
        View.TeamReach[K] = FMath::Max(0.f, Seen.Reach[K] - Age);
    }
    for (int I : Players())
    {
        View.Data[I] = Data[I];
        View.ShotSetup[I] = ShotSetup[I];
        View.SeatRules[I].NeedsPost=SeatRules[I].NeedsPost;
        View.SeatRules[I].MinLaunchSpeed=SeatRules[I].MinLaunchSpeed;
        View.SeatRules[I].MinSetupS=SeatRules[I].MinSetupS;
        View.SeatRules[I].SpeedScale=SeatRules[I].SpeedScale;
        View.SeatRules[I].AccelScale=SeatRules[I].AccelScale;
        View.SigEquipped[I] = SigEquipped[I];
        if (SigEquipped[I]) View.SigEquip[I] = SigEquip[I];
        // The last completed take is public. The next draw is not.
        if (Seen.Phase == EPlay::Carry)
            View.LastDunk[I] = LastDunk[I];
        View.Cpu[I] = Cpu[I];
        View.Audit.Picks[I] = Audit.Picks[I]; // ReadScreen must distinguish a cutter's pick from the handler's.
        View.A[I] = Seen.Player[I];
        View.A[I].Prev = Seen.Player[I].P;
    }
    for (float Left = Age; Left > UE_SMALL_NUMBER;)
    {
        float Step = FMath::Min(Left, 1 / T.Verification.SimulationHz);
        for (int I : Players())
        {
            auto &P = View.A[I];
            // A guard last seen running with her back to a live dribble
            // cannot already be turning in response to a future pull-up.
            const bool RunningBack=Seen.Phase==EPlay::Carry && TeamOf(I)!=View.Team &&
                P.Mark==View.Owner && !P.Stance && !P.Palm && !View.A[View.Owner].Hold &&
                !View.A[View.Owner].Committed && !View.CanSeeShooter(P);
            if (!RunningBack)
                View.Turn(P,TeamOf(I)==Team ? Rim(Team) : Phase==EPlay::Carry ? View.A[Owner].P : View.Ball,Step,I);
            Project(View, I, P, Step);
        }
        Left -= Step;
    }
    if (Takeoff)
    {
        // Preserve the extrapolated public poses. Copy only our own launch
        // and the previous team read, never live opponent motion or inputs.
        View.Phase = Phase;
        View.A[Owner] = A[Owner];
        View.Elapsed = Elapsed;
        View.Duration = Duration;
        View.Origin = Origin;
        View.Goal = Goal;
        View.Distance = Distance;
        View.Ball = Ball;
        View.Z = Z;
        View.DunkIndex = DunkIndex;
        View.DunkDir = DunkDir;
        View.DunkStart = DunkStart;
        View.DunkEntrySpeed = DunkEntrySpeed;
        View.DunkRunRate = DunkRunRate;
        View.Audit.Help = Audit.Help;
        ReadJumpPass(*this,View,Owner);
        return;
    }
    if (Seen.Phase==EPlay::Loose && View.Spill.Moving())
    {
        View.Z=Seen.SpillHeight;
        LooseRace::Advance(*this,View.Spill,View.Ball,View.Z,Age);
        View.ReboundSpot=View.Goal=LooseRace::Pursuit(View);
    }
    else if (Phase == EPlay::Pass || Phase == EPlay::Dunk || Phase == EPlay::Shot || Phase == EPlay::Loose)
        View.Ball = FMath::Lerp(View.Origin, View.Goal, FMath::Min(1.f, View.Elapsed / View.Duration));
    if (Phase == EPlay::Dunk && !Seen.Ultimate && DunkTrack())
    {
        // The take is visible at launch and constant for this possession.
        // Project the delayed sample without drawing again or reading live positions.
        View.DunkIndex=DunkIndex;
        View.DunkDir=DunkDir;
        View.DunkEntrySpeed=DunkEntrySpeed;
        View.DunkStart=DunkStart;
        const auto& Track=*View.DunkTrack();
        const double At=FMath::Min(double(View.Elapsed),Track.Contact);
        const bool Forward=View.A[Owner].ForwardRig;
        View.A[Owner].P=V2(Track.World(DunkStart,DunkDir,Forward,At))+
            (View.Origin-DunkStart)*Track.OriginWeight(At)+View.DunkEntryOffset(At);
        if (View.Alley.Valid()) View.A[Owner].P=View.Alley.Root(View.Origin,View.A[Owner].P,At,Track.Takeoff);
        const FVector Socket=Track.Ball(DunkStart,DunkDir,Forward,At,View.Origin)+FVector(View.DunkEntryOffset(At),0);
        const FVector Point = View.Alley.Valid() ? View.Alley.Flight(View.Elapsed, View.AlleyRules, Socket) : Socket;
        View.Ball = V2(Point);
        View.Z = Point.Z;
    }
    else if (Phase == EPlay::Dunk && !Seen.Ultimate && !Seen.OopFinish)
    {
        // Use the same visible launch curve as Travel. Linear projection
        // leaves the runner behind the actual crossing on a running dunk.
        View.Distance=Gap(View.Origin,View.Goal);
        View.DunkRunRate=DunkRunRate;
        View.A[Owner].P = View.Ball = FMath::Lerp(View.Origin,View.Goal,
            View.DunkProgress(FMath::Clamp(View.Elapsed/View.Duration,0.f,1.f)));
    }
    else if (Phase == EPlay::Dunk)
        View.A[Owner].P = View.Ball;
    HoopsAI::PlanTeam(*this, View);
    HoopsAI::UpdateSet(*this, View);
    HoopsAI::Book::MatchScreenRoles(View,Audit.Set);
    V2 OutletSpot{};
    const int Outlet = PlanOutlets(*this, View, OutletSpot);
    if (Harness) ReportDriveKick(*this, View);
    for (int I : Players())
    {
        if (Basics ? !Cpu[I] : I == Selected)
            continue;
        auto Old = View.A[I];
        View.A[I] = A[I]; // own execution state only
        if (I == Owner && (Phase == EPlay::Carry || Phase == EPlay::Dunk))
            HoopsAI::ReadJumpPass(*this, View, I);
        auto& Choice=Plans[I];
        if (ContinueChoice(View,I))
        {
            int K=0;
            for (int J:RivalOrder(I)) Choice.Seen[K++]=View.A[J];
            Choice.SawPlainDribble=Seen.PlainDribble;
            View.A[I]=Old;
            continue;
        }
        const float Interval=1 / T.Decision.Hz;
        const float ElapsedChoice=Choice.ChosenAt>=0 && Choice.Id==Id && Choice.Owner==Owner &&
            Choice.Phase==Phase ? FMath::Clamp(Live-Choice.ChosenAt,Interval,ChoiceSeconds) : Interval;
        // Plugins edit a private copy, so one seat's beliefs never reach a teammate.
        std::unique_ptr<FMatch> Own;
        if (Plugins.Reads(I))
        {
            Own=std::make_unique<FMatch>(View);
            Plugins.Seat(I,[&](FMatchPlugin& Plugin) { Plugin.Read(*Own,I); });
        }
        const FMatch& Court=Own ? *Own : View;
        Decide(I, Court, ElapsedChoice, I == Outlet ? &OutletSpot : nullptr);
        Plugins.Seat(I,[&](FMatchPlugin& Plugin) { Plugin.Plan(Court,I,Plans[I]); });
        if (I==Owner)
        {
            auto& Plan=Plans[I];
            ProtectDrive(Court,I,Plan);
            const auto& C=Plan.Edge;
            V2 Drift{};
            Plan.PlantJumper=C.Shoot && !C.Ultimate && !C.Pass && !C.Post &&
                !Plan.FollowFake && Court.Choose(I,C)==EFinish::Jumper && JumperPlant(Court,I,Drift)>0;
            if (Plan.PlantJumper)
            {
                Plan.Edge={};
                Plan.Run=false;
                Plan.Target=A[I].P+Drift;
            }
        }
        // Legacy manual cards need a perceived opportunity. Live uses
        // the automatic activation check after normal commands are built.
        Choice.ActivateOnRead = !EarnedSpecials() && !RequiresDefensiveUltPress(I) && !AutoUltimate(I) &&
            Court.CanAfford(I) && HoopsAI::FPlanRead(Court,I).Ultimate();
        Choice.ChosenAt=MovingPlan(*this,I) ? Live : -1;
        Choice.ChoiceMark=A[I].Mark;
        Choice.ChoiceRoute=A[I].Route;
        Plans[I].SawPlainDribble = Seen.PlainDribble;
        View.A[I] = Old;
    }
}

// Use visible closes over the next decision and reaction, before the
// second guard has held a trap long enough to register containment.
static bool OutletPressure(const FMatch& M)
{
    using namespace HoopsAI;
    if (!Transition(M)) return false;
    const auto& Ball=M.A[M.Owner];
    const double Horizon=M.T.Decision.PerceptionS+ChoiceSeconds+1./M.T.Decision.Hz;
    const bool Advancing=(Ball.Velocity|Unit(M.Rim(M.Team)))>=M.T.DriveSpeed;
    int Guards=0;
    for (int D:M.RivalOrder(M.Owner))
    {
        const auto& Q=M.A[D];
        if (Q.Down || Q.Stun || Q.Air || Q.Broken || Q.LaidOutByScreen()) continue;
        const V2 To=Ball.P-Q.P;
        const V2 Relative=Ball.Velocity-Q.Velocity;
        // Leave the break alone once the handler is pulling away.
        if (Advancing && (To|Ball.Velocity)>0 && (Relative|To)>0) continue;
        if (To.Size()<=M.T.Pass.PressureM ||
            ((Q.Velocity|Unit(To))>=M.T.DriveSpeed &&
             LineGap({},To,To+Relative*Horizon)<=M.T.Pass.PressureM))
            ++Guards;
    }
    return Guards>=2 || (Guards==1 && FLatePress(M).Point>=0);
}

// Use the perceived court for routes and passing lanes. The possession
// bring-up target is a coaching cue. Only the real clocks can kill a pass.
static bool AdvanceAgainstPressure(FMatch& G,const HoopsAI::FPlanRead& R)
{
    using namespace HoopsAI;
    const auto& M=R.M;
    const int H=M.Owner,I=R.I;
    if (G.BackcourtLeft<0 || M.Phase!=EPlay::Carry || !M.IsPlayer(H) || M.TeamOf(I)!=M.Team ||
        M.Ultimate || !R.P.Free() || R.P.Committed || R.P.Stun || R.P.Post.Active ||
        M.A[H].Hold || M.A[H].Lay || M.A[H].Throw.Left || Deadline(M)<1.2f) return false;
    const auto& Ball=M.A[H];
    const bool Late=G.BackcourtLeft<=4, Hurry=G.BackcourtLeft<=2, Last=G.BackcourtLeft<=1;
    const bool Double=G.Containment.Handler==H && G.Containment.GapS==0 &&
        G.Containment.Age>=M.T.Decision.PerceptionS;
    // On a live recovery the short outlet can move while the rebounder
    // lands. The handler still has to come down and regain control.
    const bool Press=M.Audit.Trio.BackcourtPress && !Double;
    // Keep one teammate on the pick and one in a passing lane. The late
    // advance routes would otherwise pull the screener off the approach.
    if (Press && I!=H) return false;
    const bool Relief=!Late && !Double && !Press;
    if (Ball.Air && (!Relief || I==H)) return false;
    if (Relief && !OutletPressure(M)) return false;
    // The advance timer is advisory. A pinned guard still needs a short
    // outlet after it runs down, especially near the baseline.
    const bool Pinned=Double || Relief || Ball.Stationary>=M.T.Decision.MinHoldS;
    auto& N=G.Plans[I];
    const V2 Up=Unit(M.Rim(M.Team)),Side=Across(Up);
    if (I!=H)
    {
        if (R.P.Route==ERoute::Set || R.P.Route==ERoute::Roll || R.P.Route==ERoute::Pop) return false;
        // Split the two lanes. The high outlet stays ahead of the ball,
        // even when the nearest teammate has to come back to help.
        int Other=-1;
        for (int J:M.Teammates(H)) if (J!=I) Other=J;
        if (Other<0) return false;
        const auto Delta=R.P.P-M.A[Other].P;
        const bool Deep=(Delta|Up)>0 || ((Delta|Up)==0 && I<Other);
        if (Relief && Deep) return false; // Keep the other runner's head start.
        const double Sign=(Delta|Side)>0 || ((Delta|Side)==0 && I<Other) ? 1. : -1.;
        double Best=-1.e6;
        for (double Width:{1.6,3.6,5.3})
        {
            const double X=Deep ? FMath::Max(1.6,(R.P.P|Up)) :
                Pinned ? (Ball.P|Up)+2.8 : FMath::Max((Ball.P|Up)+2.8,Hurry ? 1.1 : -3.5);
            const V2 Spot=M.Bound(Up*X+Side*(Width*Sign));
            double Clear=4, Lane=3;
            for (int D:M.RivalOrder(H))
            {
                Clear=FMath::Min(Clear,Gap(Spot,M.A[D].P));
                Lane=FMath::Min(Lane,LineGap(M.A[D].P,Ball.P,Spot));
            }
            const double Score=Clear+Lane-.32*Gap(Spot,R.P.P);
            if (Score>Best) { Best=Score; N.Target=Spot; }
        }
        N.Run=N.Urgent=Hurry || Double || Relief;
        return true;
    }
    if (R.P.JumpPassAge>=0 || R.P.CrossAge || G.TipEscapeUntil>G.Live) return false;
    // Check a real corridor through the defenders, including the middle
    // of the path. Never steer straight through a defender to split a trap.
    const float Skill=FMath::Clamp((M.SecureHandle(H)-55.f)/35.f,0.f,1.f);
    double Best=-1.e6, Room=0;
    V2 Drive;
    for (double Angle:{0.,-32.,32.,-62.,62.,-82.,82.,-103.,103.})
    {
        const V2 Spot=M.Bound(Ball.P+Up.GetRotated(Angle)*2.5);
        if (Gap(Spot,Ball.P)<1.6) continue;
        double Lane=3, End=4;
        bool Blocked=false;
        for (int D:M.RivalOrder(H))
        {
            const auto& Guard=M.A[D];
            if (Guard.Down || Guard.Broken || Guard.Stun || Guard.LaidOutByScreen()) continue;
            const auto At=Guard.P+Guard.Velocity*.10;
            const double Clearance=LineGap(At,Ball.P,Spot);
            // Favor the shoulder when the direct route would trigger
            // the motor's collision brake. Keep the brake itself intact.
            if (((At-Ball.P)|(Spot-Ball.P))>0 &&
                (Clearance<M.T.Gap || Front(M,Guard,Ball.P,Spot,.1f))) Blocked=true;
            Lane=FMath::Min(Lane,Clearance);
            End=FMath::Min(End,Gap(At,Spot));
        }
        const double Value=2*Lane+.4*End+((Spot-Ball.P)|Up)*(Last ? 1.2 : .42)
            -(Blocked ? 3. : 0.)-.3*FMath::Max(0.,FMath::Abs(Spot.Y)-4.);
        if (Value>Best) { Best=Value; Room=Lane; Drive=Spot; }
    }
    const bool CanRun=!R.P.DeadDribble && Best>0 && Room>1.14-.35*Skill;
    int Target=-1;
    bool High=false;
    double Score=-1.e6;
    for (int J:M.Teammates(H))
    {
        if (!M.CanReceive(J) || !M.A[J].Free() || Gap(M.A[J].P,Ball.P)<2.) continue;
        for (bool Jump:{false,true})
        {
            // A single defender can take away the low release at the
            // sideline. Price the high flight with the same safety checks.
            if (Jump && !Double && !Press) break;
            const auto Pass=R.DeliveryTo(J, nullptr,Jump ? G.JumpPassReleaseS() : -1.f,Jump);
            if (!Pass.Open || !Pass.LiveLane || Pass.Unsafe || Pass.Value<0 ||
                (!Jump && !Pass.ExchangeLane) || Pass.Risk>M.T.Pass.MaxRisk) continue;
            const double Gain=(Pass.End-Ball.P)|Up;
            const bool AcrossLine=M.InFrontcourt(Pass.End);
            if (Pass.Flight+(Jump ? G.JumpPassReleaseS() : .1f)+M.T.Decision.ReleaseMarginS>=Deadline(M)) continue;
            if (!AcrossLine && ((Hurry && !Pinned && CanRun) || (CanRun && Gain<1.) ||
                (!R.P.DeadDribble && Gain<0 && (Late || M.Passer==J || Gain<-.75)))) continue;
            const double Value=Pass.Value+.32*Gain+(AcrossLine ? 3. : 0.)-
                (Jump ? .45 : 0.)-(M.Passer==J && !AcrossLine ? 1.1 : 0.);
            if (Value>Score) { Score=Value; Target=J; High=Jump; }
        }
    }
    if (Target>=0 && (!CanRun || Score>1.2+Skill || R.P.DeadDribble))
    {
        N.Edge.Pass=true;
        N.Edge.TrapOutlet=High;
        N.Edge.PassTarget=Target;
        N.Edge.Move=Unit(M.A[Target].P-Ball.P);
        return true;
    }
    if (R.P.DeadDribble || Best<-1.e5) return false;
    // A legal gap can still close inside the braking margin. If pinned,
    // use the same speed prediction as steering to find a moving exit
    // instead of aiming at the same guard until the whistle.
    if ((G.BackcourtLeft<=3 || Pinned) && Ball.Velocity.Size()<.55 &&
        (Pinned || DriveApproachSpeed(G,N,Ball.P,Unit(Drive-Ball.P),4.)<.55))
    {
        if (!N.Crosses && Pinned && !CanRun && Dribble(R,N,{},{})) return true;
        double ExitScore=-1.e6;
        for (double Angle:{0.,-35.,35.,-65.,65.,-90.,90.,-115.,115.,-140.,140.})
        {
            const V2 Spot=CourtTarget(M,Ball.P+Up.GetRotated(Angle)*1.85);
            if (Gap(Spot,Ball.P)<1.) continue;
            const V2 Dir=Unit(Spot-Ball.P);
            const double Speed=DriveApproachSpeed(G,N,Ball.P,Dir,4.);
            if (Speed<.55) continue;
            double Space=3;
            bool Blocked=false;
            for (int D:M.RivalOrder(H))
            {
                const auto& Q=M.A[D];
                Space=FMath::Min(Space,Gap(Q.P,Spot));
                if (!Q.Down && !Q.Air && !Q.Stun && ((Q.P-Ball.P)|Dir)>0 &&
                    LineGap(Q.P,Ball.P,Spot)<M.T.Gap+M.T.Drive.PlantBufferM) Blocked=true;
            }
            if (Blocked) continue;
            const double Value=Space+.25*Speed+2.*(Up|Dir)-.14*FMath::Abs(Spot.Y);
            if (Value>ExitScore) { ExitScore=Value; Drive=Spot; }
        }
    }
    N.Target=Drive;
    N.Run=N.Urgent=true;
    return true;
}

static int TrapOutlet(const HoopsAI::FPlanRead& R, float JumpDelay=-1.f)
{
    using namespace HoopsAI;
    const auto& M=R.M;
    int Target=INDEX_NONE;
    float Best=-1;
    const bool High=JumpDelay>=0;
    for (int J:M.Teammates(R.I))
    {
        if (!M.CanReceive(J) || !M.A[J].Free() || Gap(M.A[J].P,R.P.P)<2.) continue;
        const auto Pass=R.DeliveryTo(J,nullptr,JumpDelay,High);
        if (!Pass.Open || !Pass.LiveLane || Pass.Unsafe || Pass.Value<0 ||
            (!High && !Pass.ExchangeLane) || Pass.Risk>R.T.Pass.MaxRisk) continue;
        if (Pass.Value>Best) { Best=Pass.Value; Target=J; }
    }
    return Target;
}

static bool BreakDouble(FMatch& G, const HoopsAI::FPlanRead& R)
{
    using namespace HoopsAI;
    const auto& M=R.M;
    const int I=R.I, H=M.Owner;
    if (M.Phase!=EPlay::Carry || !M.IsPlayer(H) || M.TeamOf(I)!=M.Team ||
        M.Ultimate || Deadline(M)<1.2f || !R.P.Free() || R.P.Stun || R.P.Committed || R.P.Post.Drop || R.P.Post.Hook ||
        M.A[H].Hold || M.A[H].Lay || M.A[H].Air || M.A[H].Throw.Left || M.A[H].CrossAge) return false;
    const auto& Ball=M.A[H];
    const auto& T=M.T;
    const auto& Ratings=M.Data[H].Ratings();
    const double Horizon=.12+.002*Ratings.Vision;
    const bool Posting=I==H && Ball.Post.Backing();
    int A=-1,B=-1;
    if (Posting)
    {
        // The motor already tracks the two guards applying pressure, even
        // with a third crossing the lane. A projected closeout is not contact.
        const auto& Trap=G.Containment;
        if (Trap.Handler!=H || Trap.GapS>0) return false;
        A=Trap.First;
        B=Trap.Second;
    }
    else for (int J:M.RivalOrder(H))
    {
        const auto& D=M.A[J];
        if (D.Down || D.Stun || D.Air || D.Broken || D.LaidOutByScreen()) continue;
        const V2 Offset=D.P-Ball.P;
        if (Offset.Size()>T.Pass.PressureM &&
            (Offset.Size()>2.6 || (D.Velocity|Unit(-Offset))<1.5 ||
             (Offset+(D.Velocity-Ball.Velocity)*Horizon).Size()>T.Pass.PressureM)) continue;
        if (A<0) { A=J; continue; }
        if ((Unit(Offset)|Unit(M.A[A].P-Ball.P))<.75) { B=J; break; }
    }
    if (B<0 || OpenFinish(M)) return false;
    // Require an engaged guard and an actual second closeout. Two
    // nearby assignments crossing the lane are not an early double.
    const auto Closing=[&](int J) {
        const auto& D=M.A[J];
        return (D.Velocity|Unit(Ball.P-D.P))>2. && M.Facing(D,Ball.P);
    };
    const double Near=FMath::Min(Gap(M.A[A].P,Ball.P),Gap(M.A[B].P,Ball.P));
    // Screen navigation and a rotating tag can put two guards beside a
    // ballhandler for a beat. Preserve those reads until the guards stay.
    const bool Press=FLatePress(M).Point>=0;
    const bool SetTrap=G.Containment.Handler==H && G.Containment.GapS==0 &&
        G.Containment.Age>=(Press ? T.Decision.PerceptionS : .60f);
    // React as soon as the post also sees the pair. Keep using the
    // delayed court for the open teammate and the passing lane.
    if (Posting && !SetTrap && !M.TrapPair(A,B)) return false;
    if (!Posting && !SetTrap)
    {
        if (Near>1.25 || (!Closing(A) && !Closing(B)) || Gap(Ball.P,M.Rim(M.Team))<T.Defense.HelpInM) return false;
        if (!Press)
        {
            if (Gap(M.A[A].P,Ball.P)<=T.Pass.PressureM && Gap(M.A[B].P,Ball.P)<=T.Pass.PressureM) return false;
            for (int J:M.Teammates(H)) if (Gap(M.A[J].P,Ball.P)<3.) return false;
        }
    }
    auto& N=G.Plans[I];
    const V2 DA=M.A[A].P-Ball.P, DB=M.A[B].P-Ball.P;
    const bool Closed=FMath::Max(DA.Size(),DB.Size())<=T.Pass.PressureM;
    if (I!=H)
    {
        // Give the trapped handler a lateral safety valve. Leave the other
        // outlet deep to occupy the remaining defender.
        if (!SetTrap || !Closed || R.P.Route==ERoute::Roll || R.P.Route==ERoute::Pop) return false;
        const double Dist=Gap(R.P.P,Ball.P);
        for (int J:M.Teammates(H))
            if (J!=I && (Gap(M.A[J].P,Ball.P)<Dist || (Gap(M.A[J].P,Ball.P)==Dist && J<I))) return false;
        const V2 Axis=Unit(Unit(DA)+Unit(DB));
        double Best=-1;
        for (double Side:{-1.,1.})
        {
            const V2 Spot=M.Bound(Ball.P+Across(Axis)*(4.*Side)-Axis*.65);
            if (Gap(Spot,Ball.P)<2.5) continue;
            double Clear=6;
            for (int J:M.RivalOrder(H)) Clear=FMath::Min(Clear,Gap(M.A[J].P,Spot));
            const double Score=Clear-.25*Gap(R.P.P,Spot);
            if (Score>Best) { N.Target=Spot; Best=Score; }
        }
        if (Best<0) return false;
        N.Run=N.Urgent=true;
        return true;
    }
    if (G.TipEscapeUntil>G.Live || R.P.JumpPassAge>=0) return false;
    // In the frontcourt a good handler can take the open shoulder before
    // throwing over the top. Do not override an open finish or a set shot.
    if (!Posting && SetTrap && Closed && G.BackcourtLeft<0 && M.SecureHandle(H)>=75 &&
        !R.P.DeadDribble && Deadline(M)>2 && Gap(Ball.P,M.Rim(M.Team))>T.Defense.HelpInM)
    {
        const V2 Ahead=Unit(M.Rim(M.Team)-Ball.P);
        for (double Angle:{0.,-45.,45.})
        {
            const V2 Exit=M.Bound(Ball.P+Ahead.GetRotated(Angle)*2.);
            if (Gap(Exit,Ball.P)<1.6) continue;
            bool Clear=true;
            for (int D:M.RivalOrder(H))
                if (LineGap(M.A[D].P+M.A[D].Velocity*.12,Ball.P,Exit)<T.Gap+.08) Clear=false;
            if (Clear) { N.Target=Exit; N.Run=N.Urgent=true; return true; }
        }
    }
    for (bool High:{false,true})
    {
        if (High && (!Closed || !SetTrap || Ball.Post.Active)) break;
        const int Target=TrapOutlet(R,High ? G.JumpPassReleaseS() : -1.f);
        if (Target>=0)
        {
            N.Edge.Pass=true;
            N.Edge.TrapOutlet=High;
            N.Edge.PassTarget=Target;
            N.Edge.Move=Unit(M.A[Target].P-Ball.P);
            return true;
        }
    }
    if (!SetTrap || !Closed || R.P.DeadDribble || Deadline(M)<2.f) return false;
    // If both releases are covered, move diagonally away from the pair.
    // Compare bounded endpoints so the sideline cannot pin the retreat.
    const V2 Away=-Unit(Unit(DA)+Unit(DB));
    double Best=FMath::Min(DA.Size(),DB.Size())+.15;
    for (double Angle:{-45.,45.,-95.,95.,0.})
    {
        const V2 Spot=M.Bound(Ball.P+Away.GetRotated(Angle)*1.65);
        if (Gap(Spot,Ball.P)<.75) continue;
        double Room=4;
        for (int J:M.RivalOrder(I)) Room=FMath::Min(Room,Gap(M.A[J].P,Spot));
        if (Room>Best) { Best=Room; N.Target=Spot; N.Run=N.Urgent=true; }
    }
    return N.Urgent;
}

// Start the invitation when the guard actually sees the slower big, even
// after a mid-touch switch. Release the read as soon as help arrives.
static bool AttackSwitch(const HoopsAI::FPlanRead &R, FIntent &N)
{
    using namespace HoopsAI;
    const auto &M=R.M;
    const auto &P=R.P;
    if (R.D.Handle<M.T.Drive.ChainHandle ||
        !M.IsPlayer(P.Mark) || M.Data[P.Mark].InchesOver(R.D)<8 ||
        R.D.Pace<=M.Data[P.Mark].Pace || P.DeadDribble || !P.Free() || P.Hold || P.Committed ||
        P.Post.Active || !M.InFrontcourt(P.P) || Transition(M) || ProtectLead(M) ||
        Deadline(M)<=M.T.Shot.BestLookByS || (N.DrawBigUntil>=0 && M.Live>N.DrawBigUntil+1.15f)) return false;
    const auto &S=M.Audit.Set;
    if (S.Trip==M.Id && S.Phase>=0 && (S.Manual ||
        (S.Index!=Book::BackLeadIndex && S.Index!=Book::BackWingIndex) ||
        S.Phase+1!=Book::Sets[S.Index].Count)) return false;
    const auto &Q=M.A[P.Mark];
    const V2 In=Unit(R.Hoop-P.P);
    const double Range=Gap(P.P,R.Hoop), Space=Gap(P.P,Q.P);
    if (Range<4.5 || Range>M.ThreeLine()+1.5 || Q.Down || Q.Stun || Q.Broken ||
        ((Q.P-P.P)|In)<=0 || M.NearestOpponent(R.I)!=P.Mark || Space>M.T.Drive.MoveMaxGapM ||
        Crowded(M,R.I,M.T.Pass.PressureM) || ClearRimRun(R)) return false;
    const auto Pass=R.Delivery();
    if (Pass.Mandatory || Pass.OpenPoints) return false;
    const auto Shot=R.BestShot();
    if (Shot.Utility>0 && !Shot.Contested && !Shot.Risk) return false;
    if (N.DrawBigUntil<0) N.DrawBigUntil=M.Live+.65f;
    if (M.Live<N.DrawBigUntil && !N.Crosses && (P.Velocity|In)<M.T.DriveSpeed &&
        !M.BeyondThree(Range,P.P.Y) && Space<M.T.Pass.OpenM)
    {
        const V2 Spot=CourtTarget(M,R.Hoop-In*(M.ThreeLine()+.15));
        if (Gap(Spot,P.P)>M.T.Decision.ArrivalM && !BlockedDrive(R,Spot))
        {
            N.Target=Spot;
            return true;
        }
    }
    N.DrawBigUntil=FMath::Min(N.DrawBigUntil,M.Live);
    if (!N.Crosses && Dribble(R,N,Shot,R.Lane(0))) return true;
    return DriveToRim(R,N,M.Speed(R.I,true));
}

// Give an unguarded midrange specialist one dribble into range. Recheck
// space on every read and let PlayAdvantage grade the actual pull-up.
static bool MidrangeCatch(const HoopsAI::FPlanRead& R, FIntent& N)
{
    using namespace HoopsAI;
    const auto& M=R.M;
    const auto& P=R.P;
    if (!M.IsTeammate(R.I,M.Passer) || P.Caught>R.T.Pass.ReturnLockS ||
        P.DeadDribble || P.Committed || P.Hold || P.Lay || P.Post.Active ||
        R.D.MidShot()<=R.D.ArcShot() || R.D.Style.Release!=FHeroStyle::Midrange ||
        LastTrip(M) || ChasingMultipleScores(M) || ProtectLead(M) || M.Breakaway(R.I) ||
        (M.Audit.Set.Trip==M.Id && M.Audit.Set.Phase>=0)) return false;
    const double Range=Gap(P.P,R.Hoop);
    if (!M.BeyondThree(Range,P.P.Y) || Range>M.ThreeLine()+1.2 ||
        !ShotOpenness::Read(M,R.I,P.P,EFinish::Jumper).WideOpen) return false;
    const auto Feed=R.Delivery();
    if (Feed.Mandatory || Feed.OpenPoints>R.T.Inside) return false;
    const auto Shot=R.CatchJumper();
    if (Shot.OpenThree && !Shot.Risk && Shot.Utility>0 && Shot.Hold>=R.T.ReadTime &&
        Shot.Release+R.T.Decision.ReleaseMarginS<=Deadline(M))
    {
        N.Edge=Shot.Cmd;
        N.Hold=Shot.Hold;
        return true;
    }
    const V2 Spot=R.Hoop+Unit(P.P-R.Hoop)*(M.ThreeLine()-.6);
    const double Travel=Gap(P.P,Spot)/M.Speed(R.I,false)+R.T.Decision.PerceptionS;
    if (M.BeyondThree(Gap(Spot,R.Hoop),Spot.Y) ||
        Deadline(M)<=Travel+FMath::Max(Shot.Release,.85f)+R.T.Decision.ReleaseMarginS) return false;
    for (int J:M.RivalOrder(R.I))
    {
        const auto& Q=M.A[J];
        if (Gap(Q.P,Spot)<R.T.Pass.OpenM+Travel*M.Speed(J,false) ||
            LineGap(Q.P+Q.Velocity*Travel,P.P,Spot)<R.T.Pass.OpenM) return false;
    }
    N.Target=Spot;
    N.Run=true;
    return true;
}

// Allow time for a stationary handler to turn into a clear lane. Keep the
// outlet if pressure will arrive before the player can plant and look up.
static bool OpenTurn(const HoopsAI::FPlanRead &R)
{
    using namespace HoopsAI;
    const auto &M=R.M;
    const double Range=Gap(R.Hoop,R.P.P);
    if (Range>M.ThreeLine() || Range<=R.T.DunkRadius ||
        R.P.Velocity.Size()>R.T.DriveSpeed || M.ThreatState.Holding() ||
        (R.D.Handle<R.T.Drive.ChainHandle && R.D.InsideShot()<75) ||
        R.P.Exposed || !ClearRimRun(R)) return false;
    const double Turn=M.StopTime(R.I,R.P.Velocity.Size())+R.T.Decision.PerceptionS;
    if (Deadline(M)<=Turn+Range/M.Speed(R.I)+R.T.Shot.DesperationBelowS) return false;
    for (int J:M.RivalOrder(R.I))
    {
        const auto &Q=M.A[J];
        if (Q.Down || Q.Stun || Q.Broken) continue;
        const V2 Hip=Q.P-R.P.P;
        if (LineGap({},Hip,Hip+(Q.Velocity-R.P.Velocity)*Turn)<=R.T.Pass.PressureM)
            return false;
    }
    return true;
}

// Price the final pass, including resets proposed by Setup and Attack.
// A short rollout target should not stop an already live drive either.
static bool KeepClearDrive(FMatch &G, const HoopsAI::FPlanRead &R)
{
    using namespace HoopsAI;
    auto &N = G.Plans[R.I];
    const auto &C = N.Edge;
    const auto &M = R.M;
    const auto &P = R.P;
    if (G.HumanControlled(R.I) || M.Ultimate ||
        C.Shoot || C.Jump || C.Lob || C.TrapOutlet || C.Ultimate ||
        P.DeadDribble || P.Post.Active || P.Committed ||
        P.Hold || P.Lay || !P.Free() || LastTrip(M) ||
        (M.Audit.Set.Trip == M.Id && M.Audit.Set.Manual) ||
        Deadline(M) <= R.T.Shot.DesperationBelowS)
        return false;

    const bool Downhill=Driving(M) && (P.Velocity|Unit(R.Hoop-P.P))>=R.T.Cone*P.Velocity.Size();
    if (!Downhill && (!C.Pass || !OpenTurn(R))) return false;
    if (C.Pass)
    {
        // Price this receiver, even if a different teammate leads the outlet list.
        const int To = M.PassChoice(R.I, C.Move, C.PassTarget);
        if (!M.IsTeammate(R.I, To)) return false;
        const auto Feed = R.DeliveryTo(To);
        if (Feed.Mandatory || Feed.OpenPoints || Feed.KickEV > 0 ||
            (!Downhill && (Feed.Cut || Gap(Feed.End,R.Hoop)<=Gap(P.P,R.Hoop)+R.T.Pass.AheadM)) ||
            (Feed.Open && Gap(Feed.End, R.Hoop) < R.T.Defense.HelpInM) ||
            (Feed.ExchangeLane && !Feed.Unsafe && Feed.Value >= 0 && ForwardSeal(R, To, Feed.End, Feed.Risk)))
            return false;
    }
    else if (!MovingPlan(G, R.I) || N.Bait || N.Target == R.Hoop ||
        Gap(P.P, R.Hoop) <= R.T.DunkRadius ||
        Gap(N.Target, R.Hoop) > R.T.DunkRadius + R.T.Decision.ArrivalM)
        return false;

    if (Downhill && !(C.Pass ? CanDeclineReset(R) : ClearRimRun(R))) return false;
    if (!DriveToRim(R, N, Downhill ? R.T.DriveSpeed : 0.)) return false;
    N.Edge = {};
    N.Hold = 0;
    N.RimRunUntil = FMath::Max(N.RimRunUntil, M.Live + ChoiceSeconds + 1 / R.T.Decision.Hz);
    return true;
}

// Once the offense has chosen a jumper, give any shooter a way to escape
// the last contest. Leave the decision to drive, pass or fake untouched.
static void FadeUnderPressure(const HoopsAI::FPlanRead &R, FIntent &N)
{
    using namespace HoopsAI;
    const auto &M=R.M;
    const auto &C=N.Edge;
    if (!C.Shoot || !M.LateClockFades) return;
    const float Left=Deadline(M);
    // Preserve a quick release when there isn't time for half the lean.
    const float Gather=R.T.ReadTime+.5f*R.T.FadeTime;
    if (Left>R.T.Shot.DesperationBelowS || N.Hold<Gather ||
        Left<Gather+R.T.Decision.ReleaseMarginS || N.FollowFake || C.Post || C.Pass ||
        C.Ultimate || C.SigHeld || C.ScoreMove || R.P.Hold || R.P.Committed ||
        M.Choose(R.I,C)!=EFinish::Jumper) return;

    const auto Cover=ShotOpenness::Read(M,R.I,R.P.P,EFinish::Jumper);
    if (Cover.Band!=ShotOpenness::EBand::Contested || !M.IsPlayer(Cover.Defender)) return;
    const auto Straight=R.Look(C,N.Hold);
    const V2 Away=Unit(R.P.P-M.A[Cover.Defender].P);
    FLook Best;
    // Leave room inside the lean input cone for a moving mark between
    // the perceived position and the press. Check both shoulders for help.
    for (double Angle:{0.,-30.,30.})
    {
        FCommands Lean;
        Lean.Shoot=Lean.Stance=true;
        Lean.Move=Away.GetRotated(Angle);
        const V2 End=R.P.P+Lean.Move*R.T.FadeTravel;
        if (M.Bound(End)!=End) continue;
        auto Fade=R.Look(Lean);
        if (Fade.Hold>N.Hold) Fade=R.Look(Lean,N.Hold);
        if (Fade.Finish!=EFinish::Fade || Fade.Hold<Gather || Fade.Hopeless ||
            Fade.Release+R.T.Decision.ReleaseMarginS>Left || Fade.EV<=Best.EV ||
            !R.PreferFade(Straight,Fade)) continue;
        Best=Fade;
    }
    if (Best.Cmd.Shoot)
    {
        N.Edge=Best.Cmd;
        N.Hold=Best.Hold;
        // Keep the lean as the fallback. A lateral escape can spend the
        // last live bounce if that shoulder is still clear at the press.
        const V2 To=R.Hoop-R.P.P;
        N.Edge.ShotStep=!R.P.DeadDribble &&
            FMath::Abs(To^N.Edge.Move)>FMath::Abs(To|N.Edge.Move);
    }
}

void FMatch::Decide(int I, const FMatch &View, float Dt)
{
    V2 Spot{};
    const int Outlet = PlanOutlets(*this, View, Spot);
    Decide(I, View, Dt, I == Outlet ? &Spot : nullptr);
}

// Keep the pair together through the turn. Only an on-ball plant can
// start this read. Off-ball cutters still follow the scripted play.
static bool ContinueScreen(FMatch& G,const HoopsAI::FPlanRead& R)
{
    using namespace HoopsAI;
    const auto& M=R.M;
    const int H=G.Owner, I=R.I;
    if (G.Phase!=EPlay::Carry || M.Owner!=H || M.Phase!=EPlay::Carry ||
        G.TeamOf(I)!=G.Team || G.HumanControlled(H) || !R.P.Free() ||
        Deadline(M)<=M.T.Shot.DesperationBelowS || ProtectLead(M)) return false;
    const auto& Call=G.Audit.Set;
    if (Call.Trip==G.Id && Call.Phase>=0 && !Book::BallScreen(Call.Index)) return false;
    auto& N=G.Plans[I];
    for (int S:G.Teammates(H))
    {
        if (I!=H && I!=S) continue;
        auto& P=G.A[S];
        const auto& F=G.Audit.Picks[S];
        const auto& W=P.ScreenWindow;
        const bool Released=W.Trip==G.Id && W.SetUntil>G.Live &&
            (P.Route==ERoute::Roll || P.Route==ERoute::Pop) && P.RouteTime>0;
        if (Released)
        {
            if (I==S)
            {
                N.Target=P.Destination;
                N.Run=N.Urgent=true;
                return true;
            }
            if (M.CanReceive(S) && Gap(R.P.P,M.A[S].P)>=1.4)
            {
                const auto Pass=R.DeliveryTo(S);
                if (Pass.Open && Pass.LiveLane && Pass.ExchangeLane && !Pass.Unsafe &&
                    Pass.Risk<=M.T.Pass.MaxRisk && Pass.Value>0 &&
                    Pass.Flight+M.T.Decision.ReleaseMarginS+M.T.Perfect<Deadline(M))
                {
                    N.Edge.Pass=true;
                    N.Edge.PassTarget=S;
                    N.Edge.Move=Unit(M.A[S].P-R.P.P);
                    return true;
                }
            }
        }
        if (!F.Active(G.Id) || F.Ball!=H || F.User!=H || F.Rejected || F.Reported ||
            (P.Route!=ERoute::Set && F.ReleaseAt<0) || F.Human) continue;
        if (I==H)
        {
            if (F.Passed>=0 || G.Live-F.At>=ScreenUse::MaxHoldS || R.Delivery().Mandatory ||
                M.Breakaway(I) || R.P.DeadDribble) continue;
            return ScreenUse::Route(G,R);
        }
        if (F.ReleaseAt>=0) continue;
        if ((F.Passed<0 || ScreenUse::Hold(G,M,S)) &&
            F.Result!=int(EScreenResult::Caught) && F.Result!=int(EScreenResult::LaidOut))
        {
            // Over, under and switch are coverage reads, not contact.
            if (F.Passed<0 && G.Live-F.At>=ScreenUse::MaxHoldS) continue;
            N.Target=P.P;
            P.RouteTime=M.T.Partner.ScreenHoldS;
            return true;
        }
        // Pick the open side away from the dribble unless a play already
        // assigned a side. A shooter lifts outside the drive instead.
        const bool Named=Call.Trip==G.Id && Call.Phase==0 && Book::BallScreen(Call.Index) &&
            Call.Slots[Book::Post]==S;
        const bool Pop=Named ? Call.Index==Book::PickPopIndex :
            Book::CanPop(M,S) && R.D.BestJumper()>R.D.InsideShot();
        FSetCall Exit;
        Exit.Slots[Book::Post]=S;
        Exit.Mirror=Named ? Call.Mirror : (P.P.Y>=M.A[H].P.Y ? 1 : -1);
        Exit.Index=Pop ? Book::PickPopIndex : Book::PickRollIndex;
        Book::StartScreenExit(G,M,Exit);
        return true;
    }
    return false;
}


void FMatch::Decide(int I, const FMatch &View, float Dt, const V2 *SidelineSpot)
{
    using namespace HoopsAI;
    FPlanRead Read(View, I);
    auto &N = Plans[I];
    auto &P = A[I];
    if (N.Id != Id || N.Owner != Owner || N.Phase != Phase || N.Selected != Selected)
    {
        N = {};
        N.Id = Id;
        N.Owner = Owner;
        N.Phase = Phase;
        N.Selected = Selected;
        // A sealed receiver keeps the planted hip only through the incoming pass.
        if (Phase!=EPlay::Pass || PassReceiver!=I || P.Route!=ERoute::PostSeal)
        {
            P.Route = ERoute::Space;
            P.RouteTime = 0;
        }
        P.Overplay = P.Clear = P.Covered = 0;
    }
    Audit.Coverage |= 1 << I;
    N.Edge = {};
    N.HoldPost = false;
    // StopAttempt already verified the inside angle, sweep and (if
    // needed) Bravado from a delayed read. As a runner passes the
    // protector, facing the runner means turning away from the launch
    // spot. Do not erase a funded takeoff on that turn. Phase, owner and
    // possession changes reset N above. Steer consumes the jump once.
    if (Phase==EPlay::Dunk && TeamOf(I)!=Team && N.JumpAt>=0 && !View.Ultimate && !View.OopFinish && !View.Alley.Valid() &&
        !View.DunkTrack() && !View.PosterLocked && P.Free() && CanChallenge(View,I) &&
        (Gap(P.P,Read.Hoop)<=View.PosterReachM ||
         Gap(P.P+N.Arrival*(View.T.JumpSpeed*View.OrdinaryOpen(P)),Read.Hoop)<=View.PosterReachM))
    {
        // A previously approved diagonal jump may start just outside the
        // cylinder. Count only travel after windup to the first active
        // frame. A refusal has no scheduled takeoff and cannot enter here.
        N.Target=P.P;
        return;
    }
    N.Arrival = {};
    N.FeedFacing = {};
    N.DriveMark = -1;
    N.RimFuel = TeamOf(I) == Team && Phase == EPlay::Carry ? RimBank(View, I) : 0;
    N.Target = P.P;
    N.PressureAssist = false;
    N.GuardDepthM = N.PullUpRisk = 0;
    N.ChaseShot = N.ContestRun = false;
    N.Urgent = N.Palm = N.Stance = N.Run = false;
    int Slot = 0;
    for (int J : RivalOrder(I))
        N.Seen[Slot++] = View.A[J];
    if (SecondEffort(I,View,N.Edge)) return;
    if (I==Owner && Phase==EPlay::Carry && LastPossession(Read,N)) return;
    // A hard stop is still a live read. Release the plan when a helper
    // takes the pocket away, rather than blindly firing a queued shot.
    // An inside scorer with a clear step to the rim should close the
    // distance before pricing a stationary jumper or calling another pick.
    const double PaintGap=Gap(Read.P.P,Read.Hoop);
    if (I==Owner && Phase==EPlay::Carry && P.Free() && !N.FollowFake &&
        !View.ThreatState.Holding() && OpenPaintStep(Read) &&
        ((P.Velocity|Unit(Read.Hoop-P.P))<T.DriveSpeed ||
         (View.IsTeammate(I,View.Passer) && (N.RimRunUntil>Live || P.Caught<T.Pass.ReturnLockS))))
    {
        FCommands Go;
        Go.Move=Unit(Read.Hoop-P.P);
        Go.Turbo=P.Fuel>0;
        const auto Kind=View.Choose(I,Go);
        if (Kind==EFinish::Auto || Kind==EFinish::Power ||
            (Kind==EFinish::Lay && View.FinishNow(I,Go) && View.AttackingRim(I,Go) &&
             PaintGap<=LayReach(View,I,P.Velocity,View.LayTiming.ShortS)+.6))
        {
            Go.Shoot=true;
            const auto Shot=Read.Look(Go);
            if (Shot.Cmd.Shoot)
            {
                N.Edge=Go;
                N.Hold=Shot.Hold;
                N.PlantJumper=false;
                return;
            }
            // An open lane still needs time for the gather. Let the normal
            // clock read try a shorter release when this one does not fit.
        }
        else if (DriveToRim(Read,N,0.))
        {
            N.RimRunUntil=Live+ChoiceSeconds+1/T.Decision.Hz;
            N.PlantJumper=false;
            return;
        }
    }
    if (N.PlantJumper && I==Owner && Phase==EPlay::Carry && P.Free())
    {
        const auto Look=Read.CatchJumper();
        if (Look.Utility>0 && !Look.Risk && Look.Finish==EFinish::Jumper &&
            Look.Release+T.Decision.ReleaseMarginS<=Deadline(View))
        {
            N.Edge=Look.Cmd;
            N.Hold=Look.Hold;
            FadeUnderPressure(Read,N);
            return;
        }
    }
    if (I==Owner && View.Owner==I && !HumanControlled(I) && P.Free() && !P.Committed && !P.Throw.Left &&
        !P.Hold && !P.Lay && !P.Post.Active && !P.CrossAge && HandleRelief(View) &&
        !ClearRimRun(Read) && Audit.RimCutter<0)
    {
        int Best=-1;
        double Value=-1.e6;
        for (int J:View.Teammates(I))
        {
            if (!View.CanReceive(J) || !View.A[J].Free() || View.SecureHandle(J)<=View.SecureHandle(I) ||
                Gap(View.A[J].P,Read.P.P)<2.) continue;
            const auto Pass=Read.DeliveryTo(J);
            if (!Pass.Open || !Pass.LiveLane || !Pass.ExchangeLane || Pass.Unsafe ||
                Pass.Risk>View.T.Pass.MaxRisk || Pass.Flight+.5>=Deadline(View)) continue;
            const double Score=Pass.Value+.025*View.SecureHandle(J)-Pass.Risk;
            if (Score>Value) { Best=J; Value=Score; }
        }
        if (Best>=0)
        {
            N.PlantJumper=false;
            N.Edge.Pass=true;
            N.Edge.PassTarget=Best;
            N.Edge.Move=Unit(View.A[Best].P-Read.P.P);
            return;
        }
    }
    if (AdvanceAgainstPressure(*this,Read)) return;
    if (BreakDouble(*this,Read))
    {
        // A late second defender can be closing on a hip already beaten.
        [[maybe_unused]] const bool KeptDrive = I == Owner && N.Edge.Pass && KeepClearDrive(*this, Read);
        return;
    }
    // The post button changes a shot into a hook or a turn fade. Release
    // the seal and face up first if the defender has vacated the lane.
    const int PostGuard=I==Owner && P.Post.Backing() ? View.NearestOpponent(I) : INDEX_NONE;
    if (Phase==EPlay::Carry && View.IsPlayer(PostGuard) && P.Post.Contact<0 &&
        !HumanControlled(I) && P.Free() && !P.DeadDribble && !P.Hold && !P.Committed &&
        !View.Ultimate && !N.FollowFake && !LastTrip(View) && !ProtectLead(View) &&
        (Gap(P.P,View.A[PostGuard].P)>View.PostRules.MarkM ||
         ((View.A[PostGuard].P-P.P)|(Read.Hoop-P.P))<0) &&
        PaintGap>T.Under && Deadline(View)>T.Shot.DesperationBelowS+T.Decision.PerceptionS &&
        ClearRimRun(Read) && !Read.Delivery().Mandatory && DriveToRim(Read,N,0.))
    {
        N.PostStarted=Live;
        N.RimRunUntil=Live+ChoiceSeconds+1/T.Decision.Hz;
        N.PlantJumper=false;
        return;
    }
    // Check the same pressure and passing angles on entry as on the
    // first post beat. A projected helper alone cannot cancel the seal.
    const auto ReadInterior = [&]()
    {
        const auto& Pair=Containment;
        const bool Doubled=!P.Post.Active && !P.DeadDribble && !View.Ultimate &&
            Pair.Handler==I && Pair.GapS==0 && View.TrapPair(Pair.First,Pair.Second) &&
            TipEscapeUntil<=Live && Read.P.JumpPassAge<0 && !OpenFinish(View);
        return PlayInterior(Read,N,Doubled ? TrapOutlet(Read) : INDEX_NONE);
    };
    // Price a real low-block mismatch before the perimeter plan can
    // send the ball back out. BreakDouble and PlayInterior retain the outlets.
    if (I==Owner && Phase==EPlay::Carry && (P.Post.Backing() ||
        (!View.Ultimate && !P.DeadDribble && PaintGap<=View.PostRules.RangeM &&
         PaintGap>View.PostRules.HookM && !View.ThreatState.Holding() &&
         !(Audit.Set.Trip==Id && Audit.Set.Manual) &&
         CanBackDown(View,I,View.NearestOpponent(I)))) && ReadInterior())
    {
        RecordHandle(*this,Read,N.Edge);
        return;
    }
    if (N.PickSide && FollowCalledPick(*this, Read)) return;
    if (PressBreakSupport(*this, Read)) return;
    const bool Handler = I == Owner && Phase == EPlay::Carry;
    const HoopsAI::FAdvantage Edge = Handler ? Advantage(View, I) : HoopsAI::FAdvantage{};
    if (Handler && View.ThreatState.Holding() && !Edge.Beaten && !View.Breakaway(I))
        return;
    // Remember a short bite seen during a non-cancellable move. Do not queue
    // another link while waiting for the first legal exit.
    if (Edge.Beaten || Edge.Continuation)
        N.AdvantageUntil = Edge.EarnedUntil > Live ? Edge.EarnedUntil : Live + T.Partner.HipTimeS;
    // An expired bite restores the guard's contest. It does not call for
    // another setup if the same runner still has a clear line to the rim.
    if (Edge.Beaten) N.RimRunUntil = Live + 1.5f;
    const bool OffMove = Handler && HoopsAI::RecentCrossExit(View,I,T.ResetGapS);
    if (N.RimRunUntil > Live && (!Handler || (Edge.Receiver>=0 && !OffMove) || Edge.Continuation ||
        P.DeadDribble || P.Post.Active || !ClearRimRun(Read)))
        N.RimRunUntil = -1;
    const bool Downhill = Handler && (Edge.Beaten ||
        (!Edge.Continuation && (Live < N.AdvantageUntil || Live < N.RimRunUntil)));
    FCharge *Opportunity = nullptr;
    if (Harness && View.CanAfford(I))
    {
        const auto &D = Data[I];
        const auto &K = D.UltimatePrimary;
        const auto Role = View.UltimateRoleBlock(I);
        const bool AttackRole = View.TeamOf(I)==View.Team && D.UltimatePoints>0;
        for (auto &C : Audit.Charges)
        {
            if (C.Actor != I || C.Fire >= 0)
                continue;
            // Only the oldest banked charge can use this decision window.
            // The live legality check is telemetry only, never an input to the planner.
            if (Read.Ultimate() && CanUltimate(I, Unit(Read.Hoop - P.P)) && !LegendaryFrozen())
            {
                C.ObserveSafe(Live);
                Opportunity = &C;
            }
            // Retain the last on-role diagnosis even after a change of ends.
            const bool OnRole = Role!=EActivationBlock::OnDefense && Role!=EActivationBlock::OnOffense;
            if (!OnRole)
                ++C.OffRole;
            else if (!P.Free() || (AttackRole && (View.Grace || View.Victims)))
                ++C.Locked;
            else if (Role==EActivationBlock::NeedsBall)
                ++C.Feed;
            else if (View.CanUltimate(I, Unit(Read.Hoop - P.P)))
                ++C.Legal;
            else
                ++C.Trigger;
            if (!OnRole && C.Possession >= 0)
                break;
            C.Possession = Id;
            C.Handler = Owner;
            C.Range = Gap(P.P, View.Rim(View.ActivationSide(I)));
            C.CatchAge = P.Caught;
            C.Missing = !OnRole ? TEXT("offRole")
                      : !P.Free() ? TEXT("locked")
                      : AttackRole && (View.Grace || View.Victims) ? TEXT("guard")
                      : Role==EActivationBlock::NeedsBall ? TEXT("needsFeed")
                      : Role==EActivationBlock::HasBall ? TEXT("hasBall")
                      : AttackRole && Deadline(View) < D.UltimateTellS + T.Decision.ReleaseMarginS ? TEXT("clock")
                      : View.CanUltimate(I, Unit(Read.Hoop - P.P)) ? TEXT("counterOrOutlet")
                      : View.WaitingForInbound(I) ? TEXT("inbound")
                      : !View.UltimateLaunchSpot(I) ? TEXT("range")
                      : K == "VerticalMonsterDunk" && P.Caught > D.UltimateCatchS ? TEXT("freshCatch")
                      : K == "RimCatch" ? TEXT("shotOrTell")
                      : K == "FacingSnatch" ? TEXT("facingAttempt")
                      : K == "GateSwat" ? TEXT("plantedCloseAttempt")
                      : K == "LaneCutOutlet" ? TEXT("longPass")
                      : K == "BlackoutPin" ? TEXT("outsideAttempt")
                      : K == "ChasePin" ? TEXT("trailingFinish")
                      : K == "CageStrip" ? TEXT("pinch")
                      : K == "PivotSpinDunk" ? TEXT("bothRivals")
                      : K == "UpAndUnder" || K == "BreakawaySwing" ? TEXT("oneRival")
                      : K == "BlindGlassLob" ? TEXT("roller")
                      : K == "SplitLaser" ? TEXT("takeawayLead")
                      : TEXT("range");
            break;
        }
    }
    if (View.CanChain(I))
    {
        if (!Downhill && N.AdvantageUntil < Live && Edge.Receiver < 0)
            Dribble(Read, N, {}, {}, nullptr);
        if (Handler) RecordHandle(*this, Read, N.Edge);
        return;
    }
    if (!P.Free() && !P.Broken && !P.Whiff)
        return;
    // A setup cannot displace the first run back. Guard still gives
    // legal counters priority and handles the pickup with normal footwork.
    if (TeamOf(I) != Team && View.Audit.Trio.Retreating)
    {
        Guard(*this, Read, Dt);
        return;
    }
    // A visible fake must not displace a legal stop or a scoring play.
    if (Phase == EPlay::Carry && TeamOf(I) != Team)
    {
        const auto &H = View.A[Owner];
        const bool Fake = H.Pose == "PumpFake" && H.PoseTime > 0;
        // Entering reach during a visible fake is a legal read, but
        // staying in reach never grants a second roll.
        if (!Fake)
            N.SawFake = false;
        const bool ReadFake = Fake && !N.SawFake && P.Free() && PumpMark(View, true) == I;
        N.SawFake |= ReadFake;
        // A second jump would already be fatigued even before the first pip appears.
        if (ReadFake && CanChallenge(View,I) && !P.Blocks.Next(View.Live,View.Legs))
        {
            // Seed the sequence on the first eligible matchup. Replanning
            // or arriving a tick later must not redraw the same fake.
            const uint32 Possession = HashCombine(GetTypeHash(Audit.Seed), GetTypeHash(Id));
            const uint32 Matchup = HashCombine(GetTypeHash(Owner), GetTypeHash(I));
            constexpr int FirstRead = 1;
            const uint32 Seed = HashCombine(HashCombine(Possession, Matchup), GetTypeHash(FirstRead));
            if (Audit.BiteSampler.Draw(Seed, HuntBite(View,I,BiteChance(T.Defense, Data[I].Steal, Data[Owner].BestJumper()))))
            {
                N.JumpAt = -1;
                N.Edge.Jump = true;
                N.Edge.Move = Unit(H.P - P.P);
                if (Harness)
                    Audit.PendingBite = I;
                return;
            }
        }
    }
    if (Phase==EPlay::Carry && TeamOf(I)!=Team && View.Audit.Trio.Id==Id &&
        View.Audit.Trio.PaintGuard>=0)
    {
        Guard(*this,Read,Dt);
        return;
    }
    // Resolve a sold interior fake before a routine help kick clears it.
    if (Handler && N.FollowFake && P.DeadDribble &&
        View.IsPlayer(N.FakeMark) && View.A[N.FakeMark].Air>0 &&
        Gap(P.P,Read.Hoop)<=T.DunkRadius && ReadInterior()) return;
    if (Handler && !Downhill && MidrangeCatch(Read,N)) return;
    const auto Bounce = Handler && !UnblockedLane(Read) ? PlainPressure(*this, Read) : FPlainPressure{};
    // The handler can beat a mark after UpdateSet read the formation.
    // Do not consume that first free command with another scripted hold.
    // Read the actual trap or rotation once, before a set can consume the
    // pass window. A declined read leaves the usual play available.
    const bool HelpFirst = Handler && !(Audit.Set.Trip == Id && Audit.Set.Manual) &&
        (Edge.Receiver >= 0 || Crowded(View, I, T.Pass.PressureM) || TurnedGuard(View,I) ||
         (!Downhill && Read.WideMidrange()));
    const bool OpenPaint = Handler && TakeOpenPaint(Read, N.Edge, N.Hold);
    if (OpenPaint)
    {
        N.FollowFake = false;
        N.EscapeUntil = 0;
    }
    const bool Pair = PlayThroughScreens && !OpenPaint && ContinueScreen(*this, Read);
    const bool PlayedHelp = OpenPaint || Pair || (HelpFirst && PlayAdvantage(*this, Read, Edge));
    const bool Riding = Pair || (!PlayedHelp && (!Handler || (!Downhill && Edge.Receiver<0)) && ScreenUse::Route(*this, Read));
    const bool ScoringPass = Handler && !PlayedHelp && !Riding && !Downhill && !Edge.Continuation &&
        Edge.Receiver < 0 && TakeOpenShooter(*this, Read);
    const bool Isolation = Handler && !PlayedHelp && !Riding && !ScoringPass && !Downhill &&
        Edge.Receiver<0 && !Edge.Beaten && !Edge.Continuation && AttackSwitch(Read,N);
    const bool RunningSet = Riding || ScoringPass || Isolation ||
        (!PlayedHelp && !Downhill && Bounce.Risk <= 0 && RunSet(*this, Read));
    const bool PlayedEdge = PlayedHelp || (!RunningSet && !HelpFirst && Handler && PlayAdvantage(*this, Read, Edge));
    const bool Interior = Handler && !P.Post.Backing() && !RunningSet && !PlayedEdge && Edge.Receiver < 0 && !Edge.Beaten &&
        !Edge.Continuation && ReadInterior();
    // The open cutter and the weak-side outlet move together, before an
    // automatic pick or a second pressure release can fill the same lane.
    const bool UsedSetup = !Downhill && !RunningSet && !PlayedEdge && !Interior &&
        (RunRimCut(*this, Read) || Setup(I, View));
    if (!RunningSet && !PlayedEdge && !Interior && !UsedSetup)
    {
        if (Phase == EPlay::Dunk || Phase == EPlay::Shot || Phase == EPlay::Loose)
            HoopsAI::Board(*this, Read);
        else if (TeamOf(I) != Team)
            Guard(*this, Read, Dt);
        else if (I == Owner && Phase == EPlay::Carry)
            Attack(*this, Read, Bounce.Risk);
        else if (Phase == EPlay::Pass && ClearForDrive(View) && I != View.PassReceiver)
            SpaceDrive(*this, Read, {}); // Clear the old driver during flight.
        else if (SidelineSpot && P.Free() && !P.Stun)
        {
            N.Target = *SidelineSpot;
            N.Run = N.Urgent = true;
            N.FeedFacing = Unit(View.A[Owner].P - P.P);
        }
        else if (I != Owner)
            Support(*this, Read, Dt);
    }
    // Finish a clear break, preserving a safe advance or a kick against a certain counter.
    const bool Broke = Handler && !OpenPaint && HoopsAI::AttackBreakaway(*this, Read);
    if (Handler && P.Free() && !OpenPaint && !Broke && !Riding && !N.Edge.Post)
    {
        RedirectDrive(*this, Read);
        ExitSideline(*this, Read);
    }
    [[maybe_unused]] const bool KeptDrive = Handler && !Broke && !RunningSet && KeepClearDrive(*this, Read);

    // An open catch can disappear during the gather. Keep dribbling to
    // the clearer shoulder if the projected release is already covered.
    const auto &Pick=View.Audit.Trio;
    if (Handler && Pick.Id==Id && Pick.Cutter==I && Live<Pick.CoverUntil &&
        P.Caught<.65f && !P.Hold && !P.DeadDribble && !P.Committed &&
        N.Edge.Shoot && !N.Edge.Ultimate && !N.Edge.Pass &&
        Read.D.ArcShot()>=T.Defense.ShooterRange && Deadline(View)>T.Shot.DesperationBelowS &&
        View.Choose(I,N.Edge)==EFinish::Jumper)
    {
        const auto Shot=Read.Look(N.Edge,N.Hold);
        if (Shot.Contested || Shot.Risk)
        {
            const V2 Side=Across(Unit(P.P-Read.Hoop));
            auto Space=[&](V2 Spot)
            {
                double Best=4;
                for (int D:View.RivalOrder(I))
                {
                    const auto &Q=View.A[D];
                    if (Q.Down) continue;
                    const V2 Next=Q.P+(Q.Velocity*.30).GetClampedToMaxSize(1.4);
                    Best=FMath::Min(Best,FMath::Min(Gap(Q.P,Spot),Gap(Next,Spot)));
                }
                return Best;
            };
            double Best=Space(P.P)+.25;
            for (double Sign:{-1.,1.})
            {
                const V2 Spot=View.Bound(P.P+Side*(Sign*1.6));
                const double Clear=Space(Spot);
                if (Clear<=Best || Gap(Spot,Read.Hoop)>T.Shot.OrdinaryThreeMaxM) continue;
                Best=Clear;
                N.Edge={};
                N.Hold=0;
                N.Target=Spot;
                N.Run=N.Urgent=true;
            }
        }
    }
    // Give the normal reads a short window for a cutter or a descending
    // blocker. A movement-only plan cannot get us anywhere after a pickup.
    if (!P.DeadDribble) N.PickupReadUntil=-1;
    else if (Handler && P.Free() && N.PickupReadUntil<0)
        N.PickupReadUntil=Live+.25f;
    if (Handler && P.DeadDribble && P.Free() && !P.Hold && !P.Committed &&
        (Live>=N.PickupReadUntil || Deadline(View)<=T.Shot.DesperationBelowS) &&
        !N.Edge.Pass && !N.Edge.Shoot && !N.Edge.Ultimate && !ProtectLead(View))
    {
        auto Shot=Read.BestShot();
        int Outlet=-1;
        double Value=-1.e6;
        if (!Shot.Cmd.Shoot || Shot.Contested || Shot.Hopeless || Shot.Risk>0 || Shot.Utility<=0)
            for (int J:View.Teammates(I))
            {
                if (!View.CanReceive(J) || !View.A[J].Free()) continue;
                const auto Pass=Read.DeliveryTo(J);
                if (!Pass.LiveLane || !Pass.ExchangeLane || Pass.Unsafe || Pass.Risk>T.Pass.MaxRisk ||
                    Pass.Flight+T.Decision.ReleaseMarginS+T.Perfect>=Deadline(View)) continue;
                if (Pass.Value>Value) { Value=Pass.Value; Outlet=J; }
            }
        N.FollowFake=N.Run=N.HoldPost=false;
        N.Target=P.P;
        N.Edge={};
        N.Hold=0;
        if (Outlet>=0)
        {
            N.Edge.Pass=true;
            N.Edge.PassTarget=Outlet;
            N.Edge.Move=Unit(View.A[Outlet].P-P.P);
        }
        else
        {
            if (!Shot.Cmd.Shoot)
            {
                FCommands Jumper;
                Jumper.Shoot=true;
                Shot=Read.Look(Jumper);
            }
            N.Edge=Shot.Cmd;
            N.Hold=Shot.Hold;
        }
    }
    if (Handler) FadeUnderPressure(Read,N);
    // An earned bite can take the advantage path ahead of PlayInterior.
    if (Handler && P.DeadDribble && N.Edge.Shoot && View.IsPlayer(N.FakeMark) &&
        (View.A[N.FakeMark].Air || !View.A[N.FakeMark].Bite.Clip.IsNone()) &&
        View.Choose(I,N.Edge) == EFinish::Lay)
        N.Edge.ContextFamily = SigMoves::EFamily::UpAndUnder;
    // A normal dribble still has to survive the catch and the action gates.
    // Act records it on start, including press escapes that bypass this point.
    if (Handler && !N.Edge.Pick) RecordHandle(*this, Read, N.Edge);
    if (Harness && Bounce.Risk > 0)
    {
        const TCHAR *Choice = N.Edge.Pass ? TEXT("pass") : N.Edge.Shoot ? TEXT("shoot") :
            N.Edge.Ultimate ? TEXT("skill") : !N.Edge.Flick.IsNearlyZero() ? TEXT("move") :
            Gap(N.Target,Read.Hoop)+T.Decision.ArrivalM < Gap(P.P,Read.Hoop) ? TEXT("attack") : TEXT("retain");
        COURT_REPORT(TEXT("AI PLAIN_PRESSURE id=%d actor=%d guard=%d risk=%.3f action=%s live=%.3f"),
            Id,I,Bounce.Guard,Bounce.Risk,Choice,Live);
    }
    if (Harness && I == Owner && Phase == EPlay::Carry && P.Free())
        Audit.Decision(View, I, N.Edge, N.Hold);
    if (Opportunity && !N.Edge.Ultimate)
    {
        // Step can still commit this charge through an implicit Ultimate.
        Opportunity->PendingSkip = true;
        if (!StepDepth) Audit.ResolveUltimateWindows(*this); // standalone planner read
    }
}

void FBehavior::ResolveUltimateWindows(const FMatch &M)
{
    for (auto &C : Charges)
    {
        if (!C.PendingSkip) continue;
        C.PendingSkip = false;
        // Fired stamps the oldest matching charge with this exact simulation time.
        // A teammate, a banked charge or a later press cannot cover a miss.
        if (C.Fire == M.Live) continue;
        ++C.Skips;
        Event(M, C.Actor, TEXT("ULT"), TEXT("ignored"), 1, 0);
    }
}
