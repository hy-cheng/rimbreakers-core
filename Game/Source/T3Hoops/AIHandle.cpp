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
    S.Mismatch |= CanSealHigh(R.M,R.I,S.Mark);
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
    if (C.ContextFamily == EFamily::Dribble)
    {
        // Count a committed stick take once. A post spin uses the ledger
        // and pause but has its own post footwork, without a pick input.
        if (C.Pick) ++G.Plans[R.I].Crosses;
        const float Skill = FMath::Clamp(R.D.Handle * .01f, 0.f, 1.f);
        const float Rhythm=FMath::Clamp(R.D.Style.Moves,.65f,2.3f);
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

// Measure the space won over a whole bump, including the stationary
// recovery. Rocking back to the same spot does not buy another beat.
static bool GainingGround(const FPlanRead &R, FIntent &N, double Range, V2 In)
{
    const auto &M=R.M;
    if (!R.P.Post.Backing()) return false;
    if (N.PostStarted<0) N.PostStarted=M.Live;
    if (!R.P.Post.Armed || (R.P.Face|-In)<M.PostRules.BackDot) return false;
    if (N.SealedAt<0) N.SealedAt=M.Live;
    // Brief separation during recovery keeps the last earned beat. Walking
    // through empty space cannot keep extending the backdown.
    if (M.IsPlayer(R.P.Post.Contact))
    {
        if (N.PostDepthM<0) N.PostDepthM=Range;
        else if (Range<=N.PostDepthM-.10)
        {
            N.PostDepthM=Range;
            N.PostGainAt=M.Live;
        }
    }
    return N.PostGainAt>=0 && M.Live-N.PostGainAt<=FPostState::BeatS+1/R.T.Decision.Hz;
}

// A defender sitting on one hip gives up the opposite shoulder. Commit
// only if the actual drop step fits, including the rotating help and baseline.
static V2 OpenShoulder(const FPlanRead &R, int Guard, V2 In)
{
    const auto &M=R.M;
    if (!M.IsPlayer(Guard)) return {};
    const V2 Hip=M.A[Guard].P-R.P.P;
    const double Side=In^Hip;
    if ((Hip|In)<0 || Hip.Size()>M.PostRules.MarkM || FMath::Abs(Side)<R.T.Body*.65) return {};
    const double Away=Side>0 ? -1. : 1.;
    const V2 End=R.P.P+In.GetRotated(Away*M.PostRules.DriveDeg)*M.PostRules.DropM;
    if (End!=M.Bound(End)) return {};
    for (int J:M.Opponents(R.I))
        if (InDrivePath(R,M.A[J],End)) return {};
    return Unit(In+Across(In)*(.25*Away));
}

bool PlayInterior(const FPlanRead &R, FIntent &N, int PostOutlet)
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
        Time <= T.Shot.DesperationBelowS) return false;

    // A fake freezes the dribble. Read its result with the ordinary delay.
    // The next press must stand on its own shot grade, including a late helper.
    if (N.FollowFake && P.DeadDribble && M.IsPlayer(N.FakeMark))
    {
        if (M.Live < N.ReadBiteAt && !M.A[N.FakeMark].Air) return true;
        const auto& Mark=M.A[N.FakeMark];
        const auto Shot = R.BestShot();
        // A blocker rising on the fake can still swat the immediate release.
        // Keep the pivot briefly and reprice during descent, including help.
        if (Mark.Air>0 && Range<=T.DunkRadius &&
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
        (M.Live <= N.AdvantageUntil && !Spot.DefenderAhead) || Time <= T.Shot.BestLookByS)) return false;
    // BreakDouble has first read on committed help. Do not give away a
    // productive one-on-one seal for an unrelated off-ball opportunity.
    const bool Gaining=GainingGround(R,N,Range,In);
    if (!Gaining)
    {
        const auto Feed = R.Delivery();
        if (Feed.Mandatory || (Feed.OpenPoints && Feed.LiveLane && Feed.Value >= 0)) return false;
    }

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
    const bool Entry=!Seal && CanStartPost(M,I,Guard) &&
        !M.A[Guard].Down && !M.A[Guard].Stun && !M.A[Guard].Broken &&
        InDrivePath(R,M.A[Guard],R.Hoop);
    const bool PowerEdge=CanBackDown(M,I,Guard) && ((M.A[Guard].P-P.P).GetSafeNormal()|In)>.6;
    if (Seal && (PowerEdge || Gaining) && P.Post.Age>=.34f && Range<=Rules.HookM)
    {
        // Without a power mismatch, wait for a clear hook or work closer.
        FCommands Hook;
        Hook.Post=Hook.Shoot=true;
        const auto Look=PowerEdge ? FLook{} : R.Look(Hook);
        if (PowerEdge || (Look.Utility>0 && !Look.Risk && !Look.Contested))
        {
            N.Edge=Hook;
            N.Edge.ContextFamily=PowerEdge ? EFamily::PowerLay : EFamily::Hook;
            return true;
        }
    }
    // A defender can overplay the catch before giving up the first bump.
    if (P.Post.Backing() && N.SealedAt>=0 && Range>T.Under && P.Post.Age>=.34f)
    {
        const V2 Turn=OpenShoulder(R,Guard,In);
        if (!Turn.IsNearlyZero())
        {
            N.Edge.Post=true;
            N.Edge.Move=Turn;
            N.Edge.ContextFamily=EFamily::DropStep;
            return true;
        }
    }
    // Only substitute the outlet for a new backdown. A hook, turn,
    // or live drive still has its own read. Do not spend the touch or
    // an equipped move on a post the player never entered.
    auto BeginPost = [&](bool Signature)
    {
        auto& C=N.Edge;
        if (M.IsTeammate(I,PostOutlet))
        {
            C.Pass=true;
            C.PassTarget=PostOutlet;
            C.Move=Unit(M.A[PostOutlet].P-P.P);
            return true;
        }
        C.Post=N.HoldPost=true;
        N.PostStarted=M.Live;
        C.ContextFamily=EFamily::PostUp;
        if (Signature)
            C.SigHeld=C.Jump=M.SigSlots(I).Y==SigMoves::EMove::Post && P.Fuel>=M.SigSlots(I).Cost;
        return true;
    };
    // A live backdown may use the last bump, subject to the same
    // desperation deadline above. Starting a new one needs setup time.
    if (Entry && PowerEdge && Range>Rules.HookM && Time>T.Shot.BestLookByS+FPostState::BeatS)
        return BeginPost(false);
    if (Gaining && Range>T.Under)
    {
        N.Edge.Post=N.HoldPost=true;
        return true;
    }
    const int Contest = PumpMark(M);
    const bool Sell = Contest >= 0 && N.FakeMark < 0 && CanChallenge(M,Contest) &&
        !Tired(M,Contest) && Time > T.FakeTime + 2 * T.Decision.PerceptionS + T.Perfect + T.Decision.ReleaseMarginS;
    const auto Shot = R.BestShot();
    if (!Seal && !FeedBig && Shot.Utility > 0 && !Shot.Risk &&
        (Shot.Finish == EFinish::Auto || Shot.Finish == EFinish::Power)) return false;

    // Give the hips time to turn and load before judging the first bump.
    if (Seal)
    {
        const bool Loading=N.SealedAt<0 ? M.Live-N.PostStarted<2*FPostState::BeatS :
            M.Live-N.SealedAt<(Range>Rules.HookM ? FPostState::BeatS : Rules.DropS);
        if (Loading && Time>T.Shot.BestLookByS)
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
            return Entry && Time > 3 * Rules.DropS + T.Perfect + T.Decision.ReleaseMarginS;
        case EFamily::PowerDribble:
        case EFamily::ShoulderBump:
            return Seal && PostShot.Finish == EFinish::Lay && PostShot.Utility > 0 && !PostShot.Risk;
        case EFamily::PumpFake:
            return Sell && (!Entry || Spot.Spot == ESpot::Rim);
        case EFamily::DropStep: return !Drop.IsNearlyZero();
        case EFamily::Dribble: return O.Take == ETake::Spin && !Spin.IsNearlyZero();
        case EFamily::Hook:
            // With the defender pinned under the basket, keep a makeable
            // contested hook in the mix alongside the fake and drop step.
            return Seal && PostShot.Finish == EFinish::Lay &&
                ((PostShot.Utility > 0 && !PostShot.Risk) || (Gaining && Range <= T.Under && PostShot.EV > 0));
        case EFamily::Fadeaway:
            return Seal && PostShot.Finish == EFinish::Fade && PostShot.Utility > 0 && !PostShot.Risk;
        default: return false;
        }
    });
    if (!Choice.IsSet()) return false;
    const auto &O = Choice.GetValue();
    if (O.Family==EFamily::PostUp) return BeginPost(true);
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
    return true;
}
}
