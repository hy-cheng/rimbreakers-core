#include "AIJumpPass.h"
#include "AIDriveKick.h"
#include "CourtReport.h"
#include "Scouting.h"
#include "ShotOpenness.h"

namespace HoopsAI
{
namespace
{
float FinishLeft(const FPlanRead &R)
{
    const auto &P = R.P;
    const bool Lay = R.M.Phase == EPlay::Carry && P.Finish == EFinish::Lay;
    const float Gather = FMath::Max(0.f,R.T.Shot.FinishHoldS - P.Hold);
    return R.M.Phase == EPlay::Dunk ? R.M.Duration - R.M.Elapsed :
        P.Lay ? FMath::Max(0.f,P.LaySpan - P.LayElapsed) : Gather + (Lay ? R.T.LayTime : R.T.DunkTime);
}

// A pre-existing double is a ground-pass read. During an airborne finish
// HelpRead clears its carry assignments, so also recognize a new defender
// leaving her own matchup to meet the ball or jump into its path.
int ClosingMask(const FPlanRead &R, const FJumpPassRead &State, float Left = 0)
{
    int Mask = 0;
    for (int J : R.M.RivalOrder(R.I))
    {
        const int Mate = State.Mark[J];
        if (J == State.Point || !R.M.IsTeammate(R.I, Mate)) continue;
        const auto &Q = R.M.A[J];
        const V2 ToBall = R.P.P - Q.P;
        const V2 Away = Q.P - R.M.A[Mate].P;
        if (Away.Size() < R.T.Pass.OpenM || Q.Down || Q.Stun) continue;
        // After pickup, a rotation can meet the finish before the
        // defender reaches the ball. Require motion off the assignment
        // and a time-matched intersection, not proximity to the lane.
        const bool Leaving = (Q.Velocity | Away) > 0;
        const bool AtBall = (Q.Velocity | Unit(ToBall)) >= R.T.DriveSpeed;
        const bool Rotating = Left > 0 && Leaving &&
            (AtBall || (Q.Velocity | Unit(R.Hoop - Q.P)) >= R.T.DriveSpeed) && R.HelpRisk(Left,J) > 0;
        if ((Q.Air && LineGap(Q.P, R.P.P, R.Hoop) <= R.T.HandRange) || Rotating ||
            (ToBall.Size() <= R.T.Pass.PressureM && AtBall && Leaving))
            Mask |= 1 << J;
    }
    return Mask;
}

// Keep the committed attempt. Look() here would choose a new move from
// mid-air and charge the full gather twice. Block() prices the remaining arc.
float RemainingEV(const FPlanRead &R, bool Lay, float Risk)
{
    const auto &P = R.P;
    const EFinish Kind = Lay ? EFinish::Lay : EFinish::Power;
    V2 At = P.P;
    if (Lay && P.Lay)
    {
        const auto &Clip = R.M.MoveTiming(P.MoveClip);
        const V2 Rest = Clip.Travel(Clip.LayTime) - Clip.Travel(P.Lay);
        At = P.MidDrive != EMidDrive::None ? R.Hoop - P.Lean * .6 :
            At + (P.Lean * Rest.X + Across(P.Lean) * Rest.Y) * P.TravelM;
    }
    else if (Lay) At += (R.Hoop - At).GetClampedToMaxSize(R.T.LayTravel);
    const auto Open = ShotOpenness::Read(R.M, R.I, At, Kind);
    const auto Grade = R.M.Grade(R.I, At, Kind, P.Hold, P.PressD, false,
        Open.Band == ShotOpenness::EBand::Contested, &Open);
    return Grade.Points * Grade.Pct / R.T.Decision.RatingScale * (1 - Risk);
}

float FinishRisk(const FPlanRead &R, int Helper, bool Lay, bool &Threat)
{
    const float Left = FinishLeft(R);
    const float Incoming = R.HelpRisk(Left,Helper);
    float Risk = Lay ? 0.f : Incoming;
    for (int J : R.M.RivalOrder(R.I))
    {
        float Start = 0;
        V2 Move{};
        if (R.Block(J, false, Start, Move) || R.Block(J, true, Start, Move))
            Risk = FMath::Max(Risk, R.M.A[J].Air ? 1.f : R.T.Shot.BlockRisk);
    }
    const auto &Q = R.M.A[Helper];
    Threat = Incoming > 0 || Risk > 0 ||
        (!Q.Down && !Q.Stun && LineGap(Q.P,R.P.P,R.Hoop) <= R.T.HandRange);
    return Risk;
}
}

void ReadJumpPass(FMatch &G, const FMatch &M, int I)
{
    auto &State = G.Audit.JumpRead;
    State.Target = INDEX_NONE;
    const FPlanRead R(M, I);
    const auto &Help = M.Audit.Help;
    const bool Traded = Help.Id == M.Id && Help.Handler == I && Help.Screen < 0 &&
        M.Live < Help.Until && M.IsTeammate(I, Help.Vacated) && M.TeamOf(Help.Helper) == 1 - M.Team;
    if (M.Phase == EPlay::Carry && !R.P.Hold && !R.P.Lay)
    {
        State = {};
        State.Trip = M.Id;
        State.Handler = I;
        State.Point = R.P.Mark;
        State.AlreadyHelping = Traded ? Help.Helper : INDEX_NONE;
        for (int J : M.RivalOrder(I)) State.Mark[J] = M.A[J].Mark;
        State.Closing = ClosingMask(R, State);
        return;
    }
    if (!G.CanJumpPass(I)) return;
    if (State.Trip != G.Id || State.Handler != I)
    {
        TraceKick(G,-1,TEXT("jump"),TEXT("noPickupRead"),{},-1,-1);
        return;
    }

    const int New = ClosingMask(R, State, FinishLeft(R)) & ~State.Closing;
    if (State.Helper < 0)
    {
        if (Traded && Help.Helper != State.AlreadyHelping)
        {
            State.Helper = Help.Helper;
            State.Vacated = Help.Vacated;
        }
        else for (int J : M.RivalOrder(I))
            if ((New & (1 << J)) && J != State.AlreadyHelping)
            {
                State.Helper = J;
                State.Vacated = State.Mark[J];
                break;
            }
        if (State.Helper < 0)
        {
            TraceKick(G,-1,TEXT("jump"),TEXT("noNewHelp"),{},-1,-1);
            return;
        }
        if (G.Harness || G.Audit.CourtFilm)
            COURT_REPORT(TEXT("AI JUMP_HELP id=%d live=%.3f actor=%d helper=%d shooter=%d"),
                G.Id, G.Live, I, State.Helper, State.Vacated);
    }
    bool Threat = false;
    const bool Lay = M.Phase == EPlay::Carry && R.P.Finish == EFinish::Lay;
    const float Risk = FinishRisk(R,State.Helper,Lay,Threat);
    // Track the defense throughout the gather and flight, but only reopen
    // a Highflyer's dunk decision when the block threat reaches 70%.
    if (!Lay && M.Data[I].StarArchetype == "Highflyer" && Risk < .70f) return;
    const float Keep = RemainingEV(R,Lay,Risk);
    const bool Tagged = Traded && Help.Helper == State.Helper;
    if (!Tagged && !(New & (1 << State.Helper)) && !Threat)
    {
        TraceKick(G,State.Vacated,TEXT("jump"),TEXT("recovered"),{},Keep,0);
        return;
    }
    float Best = Keep;
    const bool MustThree = LastTrip(M) && M.Score[1 - M.Team] - M.Score[M.Team] == M.T.Outside;
    // AdvanceJumpPass freezes the passer and takes the live lead at
    // dispatch. Project the same windup from the perceived floor once for
    // both wings. DeliveryTo still charges its full time and risk reserve.
    FMatch Release = M;
    // TryJumpPass cancels the dunk into Carry before the windup, so a
    // still-held lockdown must count when pricing the release.
    Release.Phase = EPlay::Carry;
    Release.A[I].Velocity = {};
    const float Windup = G.JumpPassReleaseS();
    for (float Left = Windup; Left > UE_SMALL_NUMBER;)
    {
        const float Dt = FMath::Min(Left,1.f / M.T.Verification.SimulationHz);
        for (int K : M.Players())
        {
            if (K == I) continue;
            auto &Moving = Release.A[K];
            if (M.TeamOf(K) != M.Team) Release.Turn(Moving,R.P.P,Dt);
            Project(Release,K,Moving,Dt);
        }
        Left -= Dt;
    }
    const FPlanRead Launch(Release,I);
    for (int J : M.Teammates(I))
    {
        if (!M.CanReceive(J) || !M.A[J].Free())
        {
            TraceKick(G,J,TEXT("jump"),TEXT("notFree"),{},Keep,0);
            continue;
        }
        const auto Feed = Launch.DeliveryTo(J, false, nullptr, Windup);
        if (!Feed.ExchangeLane || Feed.Unsafe || Feed.Value < 0 || Feed.Risk > R.T.Pass.MaxRisk)
        {
            TraceKick(G,J,TEXT("jump"),Feed.Read.Reason,Feed,Keep,0);
            continue;
        }
        const bool Three = Feed.KickEV > 0;
        if (!Three && (MustThree || Feed.Risk || !Feed.OpenPoints || !Feed.Open))
        {
            TraceKick(G,J,TEXT("jump"),TEXT("noShot"),Feed,Keep,0);
            continue;
        }
        const float EV = Three ? Feed.KickEV : Feed.OpenEV;
        if (!Threat)
        {
            TraceKick(G,J,TEXT("jump"),TEXT("clearRim"),Feed,Keep,EV);
            continue;
        }
        TraceKick(G,J,TEXT("jump"),EV > Keep ? TEXT("candidate") : TEXT("evLEkeep"),Feed,Keep,EV);
        if (EV > Best || (EV == Best && Best > Keep && J == State.Vacated))
        {
            State.Target = J;
            Best = EV;
        }
    }
    TraceKick(G,State.Target,TEXT("jumpChoice"),State.Target < 0 ? TEXT("keep") : TEXT("pass"),{},Keep,Best);
    State.At = G.Live;
}

int JumpPassTarget(const FMatch &G, int I)
{
    const auto &State = G.Audit.JumpRead;
    if (State.Trip != G.Id || State.Handler != I || State.At != G.Live ||
        !G.IsTeammate(I, State.Target) || !G.CanJumpPass(I)) return INDEX_NONE;
    return State.Target;
}
}
