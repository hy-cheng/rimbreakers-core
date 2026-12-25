#include "AIHandle.h"
#include "AIAdvantage.h"
#include "DriveRead.h"

namespace HoopsAI
{
using SigMoves::EFamily;
using SigMoves::ESpot;
using SigMoves::ETake;
using SigMoves::FOption;

SigMoves::FSpotRead HandleSpot(const FPlanRead &R)
{
    auto S = SigMoves::ReadSpot(R.M, R.I);
    const bool Big = R.D.Power >= 75 || R.D.Finish >= 80;
    S.PostCatch |= S.RimM <= 4.5f && Big && R.M.IsTeammate(R.I, R.M.Passer) &&
        R.P.Caught <= R.T.Partner.CutS && S.Speed < R.T.DriveSpeed;
    S.Spot = SigMoves::SpotOf(S);
    // A back-down is a moving dribble, but it stays in the post.
    if (R.P.Post.Active && S.RimM > 3.f && S.RimM <= 4.5f) S.Spot = ESpot::Post;
    return S;
}

void RecordHandle(FMatch &G, const FPlanRead &R, const FCommands &C)
{
    if (C.ContextFamily == EFamily::None || (G.LocalTeams && !G.Cpu[R.I])) return;
    if (G.TeamSize == 3 && C.ContextFamily == EFamily::Dribble)
    {
        // Only a selected move starts the pause. A speculative bid cannot
        // delay a finish or consume a roll from the gameplay stream.
        const float Skill = FMath::Clamp(R.D.Handle * .01f, 0.f, 1.f);
        const float Rhythm=FMath::Clamp(FHeroStyle::Get(R.D.Id).Moves,.65f,2.3f);
        G.Plans[R.I].NextSizeUp = G.Live + FMath::Lerp(1.8f, 1.f, Skill)/Rhythm;
    }
    SigMoves::Commit(G, R.I, C, HandleSpot(R));
}

// A stick push after the neutral seal exits the post. Check the actual
// shoulder direction used by PostUp, including the baseline boundary.
static V2 PostExit(const FPlanRead &R, bool Spin)
{
    const auto &M = R.M;
    const V2 In = Unit(R.Hoop - R.P.P);
    const auto &Guard = M.A[ClosestRival(M,R.I,R.P.P)];
    const double Away = (In ^ (Guard.P - R.P.P)) > 0 ? -1. : 1.;
    for (double Side : {Away, -Away})
    {
        const V2 Path = In.GetRotated(Side * M.PostRules.DriveDeg);
        const V2 End = R.P.P + Path * (Spin ? M.T.TravelM + M.T.BonusStepM : M.PostRules.DropM);
        if (End != M.Bound(End) || BlockedDrive(R, End)) continue;
        return Spin ? Across(In) * Side : Unit(In + Across(In) * (.25 * Side));
    }
    return {};
}

bool PlayInterior(const FPlanRead &R, FIntent &N)
{
    const auto &M = R.M;
    const auto &P = R.P;
    const int I = R.I;
    const auto &Rules = M.PostRules;
    const auto &T = R.T;
    const double Range = Gap(P.P, R.Hoop);
    const float Time = Deadline(M);
    if (LastTrip(M) && Time <= T.Shot.LateGameS && M.Score[1-M.Team] - M.Score[M.Team] == T.Outside)
        return false;
    if (!P.Free() || Range > 4.5 || M.Breakaway(I) || ProtectLead(M) ||
        Time <= T.Shot.DesperationBelowS || R.Ultimate()) return false;

    // A fake freezes the dribble. Read its result with the ordinary delay.
    // The next press must stand on its own shot grade, including a late helper.
    if (N.FollowFake && P.DeadDribble && M.IsPlayer(N.FakeMark))
    {
        if (M.Live < N.ReadBiteAt && !M.A[N.FakeMark].Air) return true;
        const auto& Mark=M.A[N.FakeMark];
        const auto Shot = R.BestShot();
        // A blocker rising on the fake can still swat the immediate release.
        // Keep the pivot briefly and reprice during descent, including help.
        if (M.TeamSize==3 && Mark.Air>0 && Range<=T.DunkRadius &&
            M.Live<N.ReadBiteAt+.45f && (Shot.Utility<=0 || Shot.Risk || Shot.Hopeless))
            return true;
        N.FollowFake = false;
        if (Shot.Utility <= 0 || Shot.Risk || Shot.Hopeless) return false;
        N.Edge = Shot.Cmd;
        if (Shot.Finish == EFinish::Lay && (M.A[N.FakeMark].Air || M.A[N.FakeMark].Bite.Clip != NAME_None))
            N.Edge.ContextFamily = EFamily::UpAndUnder;
        N.Hold = Shot.Hold;
        return true;
    }
    if (P.DeadDribble || P.Exposed || N.FollowFake || M.Open(I) ||
        (N.PostStarted >= 0 && !P.Post.Active)) return false;
    const auto Spot = HandleSpot(R);
    if (Spot.Spot != ESpot::Post && Spot.Spot != ESpot::Rim) return false;
    const bool Seal = P.Post.Active;
    const V2 In = Unit(R.Hoop - P.P);
    if (!Seal && (Spot.Gap > Rules.MarkM || (P.Velocity | In) >= T.DriveSpeed ||
        M.Live <= N.AdvantageUntil || Time <= T.Shot.BestLookByS)) return false;
    const auto Feed = R.Delivery();
    if (Feed.Mandatory || (Feed.OpenPoints && Feed.LiveLane && Feed.Value >= 0)) return false;

    // A short-corner catch can be outside the legal post button radius.
    // Enter only through a clear lane, without expanding the input range.
    if (Range > Rules.RangeM)
    {
        if (Spot.Spot != ESpot::Post || BlockedDrive(R, R.Hoop)) return false;
        N.Target = R.Hoop - In * (Rules.RangeM - T.Decision.ArrivalM);
        return true;
    }
    const bool Big = R.D.Power >= 75 || R.D.Finish >= 80;
    const bool FeedBig = Big && Spot.PostCatch;
    const int Guard=P.Post.Backing() && M.IsPlayer(P.Post.Contact) ? P.Post.Contact : Spot.Mark;
    const bool PowerEdge=Big && M.TeamOf(Guard)==1-M.Team &&
        R.D.Power>=M.Data[Guard].Power+10 && ((M.A[Guard].P-P.P).GetSafeNormal()|In)>.6;
    if (Seal && PowerEdge && P.Post.Age>=.34f && Range<=Rules.HookM)
    {
        N.Edge.Post=N.Edge.Shoot=true;
        N.Edge.ContextFamily=EFamily::PowerLay;
        return true;
    }
    // Work a real mismatch until the close shot opens. The clock,
    // help read and mandatory delivery above always take precedence.
    if (PowerEdge && Range>Rules.HookM && Time>T.Shot.BestLookByS+.6f &&
        (!Seal || P.Post.Age<3*FPostState::BeatS))
    {
        N.Edge.Post=N.HoldPost=true;
        if (!Seal)
        {
            N.Edge.ContextFamily=EFamily::PostUp;
            N.PostStarted=M.Live;
        }
        return true;
    }
    const int Contest = PumpMark(M);
    const bool Sell = Contest >= 0 && N.FakeMark < 0 && CanChallenge(M,Contest) &&
        !Tired(M,Contest) && Time > T.FakeTime + 2 * T.Decision.PerceptionS + T.Perfect + T.Decision.ReleaseMarginS;
    const bool Strong = Big || Spot.Mismatch || Spot.BackToBasket;
    const auto Shot = R.BestShot();
    if (!Seal && !FeedBig && Shot.Utility > 0 && !Shot.Risk &&
        (Shot.Finish == EFinish::Auto || Shot.Finish == EFinish::Power)) return false;

    // Let the ordinary post motor turn and back down for one or two beats.
    // A planned hold persists between decision frames in Steer.
    if (Seal)
    {
        if (N.PostStarted < 0) N.PostStarted = M.Live;
        if (P.Post.Armed && (P.Face | -In) >= Rules.BackDot && N.SealedAt < 0)
            N.SealedAt = M.Live;
        if ((N.SealedAt < 0 || M.Live - N.SealedAt < Rules.DropS) &&
            M.Live - N.PostStarted < 3 * Rules.DropS && Time > T.Shot.BestLookByS)
        {
            N.Edge.Post = N.HoldPost = true;
            return true;
        }
    }
    const bool Turned = Seal && N.SealedAt >= 0;
    const auto HookOrFade = [&]()
    {
        FCommands C;
        C.Shoot = true;
        if (Range <= Rules.HookM) C.Post = true;
        else { C.Stance = true; C.Move = -In; }
        return R.Look(C);
    };
    const FLook PostShot = Seal ? HookOrFade() : FLook{};
    const V2 Drop = Turned ? PostExit(R,false) : V2{};
    const V2 Spin = Turned ? PostExit(R,true) : V2{};
    auto Rolls = HandleRolls(R);
    const auto Choice = SigMoves::Choose(M,I,Spot,Rolls,[&](const FOption &O)
    {
        switch (O.Family)
        {
        case EFamily::PostUp:
            return !Seal && Strong && Time > 3 * Rules.DropS + T.Perfect + T.Decision.ReleaseMarginS;
        case EFamily::PowerDribble:
        case EFamily::ShoulderBump:
            return Seal && Strong && PostShot.Finish == EFinish::Lay && PostShot.Utility > 0 && !PostShot.Risk;
        case EFamily::PumpFake:
            return Sell && (!Strong || Seal || Spot.Spot == ESpot::Rim);
        case EFamily::DropStep: return !Drop.IsNearlyZero();
        case EFamily::Dribble: return O.Take == ETake::Spin && !Spin.IsNearlyZero();
        case EFamily::Hook:
        case EFamily::Fadeaway:
            return Seal && PostShot.Utility > 0 && !PostShot.Risk &&
                (O.Family == EFamily::Hook ? PostShot.Finish == EFinish::Lay : PostShot.Finish == EFinish::Fade);
        default: return false;
        }
    });
    if (!Choice.IsSet()) return false;
    const auto &O = Choice.GetValue();
    auto &C = N.Edge;
    C.Post = true;
    C.ContextFamily = O.Family;
    C.Take = O.Take; // Post spin is a held post + stick, never a B press.
    if (O.Family == EFamily::PumpFake)
    {
        C.Shoot = true;
        N.Hold = T.Defense.FakeHoldS;
        N.FakeMark = Contest;
        N.FollowFake = true;
        N.ReadBiteAt = M.Live + 2 * T.Decision.PerceptionS + 1 / T.Decision.Hz;
    }
    else if (O.Family == EFamily::Hook || O.Family == EFamily::Fadeaway ||
             O.Family == EFamily::ShoulderBump || O.Family == EFamily::PowerDribble)
    {
        // An active seal routes either command through PostUp. Keep the
        // lean on a fade so the decision audit sees the same priced shot.
        C = PostShot.Cmd;
        C.ContextFamily = O.Family;
        N.Hold = PostShot.Hold;
    }
    else if (O.Family == EFamily::DropStep || O.Family == EFamily::Dribble)
        C.Move = O.Family == EFamily::DropStep ? Drop : Spin;
    else
    {
        N.HoldPost = true;
        N.PostStarted = M.Live;
        C.SigHeld = C.Jump = M.SigSlots(I).Y == SigMoves::EMove::Post && P.Fuel >= M.SigSlots(I).Cost;
    }
    return true;
}
}
