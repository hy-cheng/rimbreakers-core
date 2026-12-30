#include "SetPlay.h"
#include "TrioPlay.h"
#include "AITravel.h"
#include "PostEntry.h"
#include "AITendencies.h"
#include "SetBook.h"
#include "QuickSets.h"
#include "Scouting.h"
#include "AIAdvantage.h"
#include "AIScreens.h"
#include "DriveRead.h"
#include "CourtReport.h"
#include "ShotOpenness.h"
#include "AIDriveKick.h"
#include "PassBoundary.h"

namespace HoopsAI
{
namespace Book
{
static const FBeat& CurrentBeat(const FSetCall& S)
{
    if (S.HighEntry && S.Index==ScissorsIndex && (S.Phase==2 || S.Phase==3))
        return S.Phase==2 ? HighCross : HighFeed;
    if (S.DoubleCut && S.Index==SplitIndex && (S.Phase==2 || S.Phase==3))
        return S.Phase==2 ? SplitCuts : SplitFeed;
    return Sets[S.Index].Beats[S.Phase];
}
static V2 At(const FMatch &M, const FSetCall &S, FSpot Point)
{
    return M.Bound(M.Rim(M.Team) + V2((M.Team ? 1 : -1)*Point.Depth, S.Mirror*Point.Side));
}

static ERole ScreenTarget(const FMatch &M, const FSetCall &S)
{
    ERole Best=Nobody;
    for (ERole Role : {Wing, Post, Lead})
    {
        const auto Range=M.Data[S.Slots[Role]].ArcShot();
        if (Range>=M.T.Defense.ShooterRange && (Best==Nobody || Range>M.Data[S.Slots[Best]].ArcShot()))
            Best=Role;
    }
    if (Best!=Nobody) return Best;
    // Without a shooter, run the same action for a downhill finisher.
    for (ERole Role : {Wing, Post, Lead})
    {
        const int I=S.Slots[Role];
        if (RimFinisher(M,I) && (Best==Nobody || M.Data[I].InsideShot()>M.Data[S.Slots[Best]].InsideShot()))
            Best=Role;
    }
    return Best;
}

// A clear interior specialist should free a perimeter player. Keep
// comparable pairs interchangeable, including guards in a post split.
static bool PreferSetter(const FMatch &M, int Setter, int Cutter)
{
    const auto &A=M.Data[Setter], &B=M.Data[Cutter];
    return A.Ratings().Screening>=B.Ratings().Screening+30 &&
        A.ArcShot()<M.T.Defense.ShooterRange &&
        (A.Power>=70 || A.CourtInches()>=77) &&
        (B.BestJumper()>=A.BestJumper()+15 || B.Handle>=A.Handle+20);
}

static bool FreeLead(const FMatch &M,const FSetCall &S,int Partner)
{
    const int H=S.Slots[Lead];
    return PreferSetter(M,Partner,H) || (ScreenTarget(M,S)==Lead && !PreferSetter(M,H,Partner));
}

// UCLA cut. The entry passer cuts off the high post and the wing feeds
// the cutter. Compare both jobs together before committing to the entry.
static float Back1Fit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int H=S.Slots[Lead], W=S.Slots[Wing], P=S.Slots[Post];
    const auto Fit=[&](int Setter,int Passer) {
        const auto &D=M.Data[Setter];
        const auto &R=M.Data[Passer].Ratings();
        return 2*D.Ratings().Screening+D.Power+R.Accuracy+R.Vision;
    };
    // Preserve the original spacing on near ties.
    Reverse=PreferSetter(M,W,P) || (!PreferSetter(M,P,W) && Fit(W,P)>Fit(P,W)+30);
    // The lead is fixed. Rarely ask a specialist to use a small guard's
    // screen, but allow another capable big to screen for a finisher.
    if (PreferSetter(M,H,Reverse ? W : P)) return .1f;
    return 1.f;
}

// Wing returns the entry to the lead, then cuts off the post. The
// receiver can flare for a jumper or curl to the rim on the same screen.
static float Back2Fit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int H=S.Slots[Lead], W=S.Slots[Wing], P=S.Slots[Post];
    const auto Fit=[&](int Setter,int Cutter) {
        const auto &A=M.Data[Setter], &B=M.Data[Cutter];
        const auto &R=B.Ratings();
        const int Finish=B.ArcShot()>=M.T.Defense.ShooterRange ?
            B.ArcShot()+R.CatchShoot : B.InsideShot()+B.Pace;
        return 2*A.Ratings().Screening+A.Power+Finish+(R.Security+R.Accuracy)/2;
    };
    // On similar pairings retain the intended shooter and formation.
    const int Edge=Fit(W,P)-Fit(P,W);
    Reverse=PreferSetter(M,W,P) || (!PreferSetter(M,P,W) &&
        (Edge>30 || (Edge>=-30 && ScreenTarget(M,S)==Post)));
    // The lead must make both the entry and the pass through the cut.
    const auto &Passer=M.Data[H].Ratings();
    return Passer.Accuracy+Passer.Vision<100 ? .5f : 1.f;
}

// The entry passer cuts first. The other cutter crosses the elbow
// behind them, so leave a quick finisher free to take the return pass.
static float ScissorsFit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int W=S.Slots[Wing], P=S.Slots[Post];
    const auto Hub=[&](int I) {
        const auto &D=M.Data[I];
        const auto &R=D.Ratings();
        // The elbow has to receive under pressure, see both cutters and
        // deliver the ball. Size helps keep the passing angle open.
        return D.Power+6*D.CourtInches()+R.Vision+R.Accuracy+
            R.Security/2-D.Pace-D.InsideShot()/2;
    };
    // Preserve the natural post on close calls.
    Reverse=Hub(W)>Hub(P)+20;
    const auto &Passer=M.Data[Reverse ? W : P].Ratings();
    const auto &LeadData=M.Data[S.Slots[Lead]];
    const auto &Other=M.Data[Reverse ? P : W];
    // A poor distributor or two slow cuts make a late feed likely.
    if (Passer.Accuracy+Passer.Vision<90 || LeadData.Pace+Other.Pace<120)
        return .6f;
    return 1.f;
}

// The wing lifts with the ball and reads the curl or flare. Evaluate
// that pass together with the pair left on the weak side after entry.
static float Away1Fit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int H=S.Slots[Lead], W=S.Slots[Wing], P=S.Slots[Post];
    const ERole Target=ScreenTarget(M,S);
    const auto Fit=[&](int WingPlayer,int Weak) {
        const bool LeadCuts=FreeLead(M,S,Weak);
        const auto &Pass=M.Data[WingPlayer].Ratings();
        const auto &Setter=M.Data[LeadCuts ? Weak : H];
        const auto &Cut=M.Data[LeadCuts ? H : Weak];
        return Pass.Vision+Pass.Accuracy+Setter.Ratings().Screening+Setter.Power+
            Cut.InsideShot()+Cut.BestJumper()+Cut.Ratings().CatchShoot;
    };
    // Keep the strong screener available, then favor the designated
    // shooter. Preserve the original spacing on close reads.
    Reverse=PreferSetter(M,W,P) || (!PreferSetter(M,P,W) &&
        (Target==Wing || (Target!=Post && Fit(P,W)>Fit(W,P)+30)));
    const auto &Feed=M.Data[Reverse ? P : W].Ratings();
    return Feed.Vision+Feed.Accuracy<100 ? .65f : 1.f;
}

// The wing must protect the entry and find the weak-side curl or slip.
// Account for the lead and post trading roles once that entry lands.
static float Away2Fit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int H=S.Slots[Lead], W=S.Slots[Wing], P=S.Slots[Post];
    const ERole Target=ScreenTarget(M,S);
    const auto Fit=[&](int Feeder,int Partner) {
        const bool LeadCuts=FreeLead(M,S,Partner);
        const auto &Setter=M.Data[LeadCuts ? Partner : H];
        const auto &Runner=M.Data[LeadCuts ? H : Partner];
        const auto &Pass=M.Data[Feeder].Ratings();
        const int Finish=Runner.ArcShot()>=M.T.Defense.ShooterRange ?
            Runner.ArcShot()+Runner.Ratings().CatchShoot : Runner.InsideShot()+Runner.Pace;
        return Pass.Accuracy+Pass.Vision+Pass.Security+
            Setter.Ratings().Screening+Setter.Power+Finish;
    };
    const int Edge=Fit(P,W)-Fit(W,P);
    Reverse=PreferSetter(M,W,P) || (!PreferSetter(M,P,W) &&
        (Edge>30 || (Edge>=-30 && Target==Wing)));
    const auto &Pass=M.Data[Reverse ? P : W].Ratings();
    return Pass.Accuracy+Pass.Vision<100 ? .5f : 1.f;
}

// The elbow receives the entry and reads both the curl and the slip.
// The entry passer screens for the wing unless the pair trades roles.
static float Split1Fit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int H=S.Slots[Lead], W=S.Slots[Wing], P=S.Slots[Post];
    const auto Fit=[&](int Hub,int Partner) {
        const auto &D=M.Data[Hub];
        const auto &R=D.Ratings();
        const bool SwapPair=PreferSetter(M,Partner,H);
        const auto &C=M.Data[SwapPair ? H : Partner];
        const auto &A=M.Data[SwapPair ? Partner : H];
        return 3*D.Power+6*D.CourtInches()+R.Vision+R.Accuracy+R.Security/2+
            C.Pace+C.InsideShot()+C.BestJumper()/2+A.Ratings().Screening/2;
    };
    // Keep the original post when the difference is marginal.
    Reverse=Fit(W,P)>Fit(P,W)+20;
    const auto &Hub=M.Data[Reverse ? W : P].Ratings();
    if (Hub.Accuracy+Hub.Vision<95) return .55f;
    return 1.f;
}

// The elbow holds the entry and hands back to the lead. The other
// player has to clear the block and recover to the side for a kick-out.
static float Split2Fit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int W=S.Slots[Wing], P=S.Slots[Post];
    const auto Fit=[&](int Hub,int WingPlayer) {
        const auto &PostData=M.Data[Hub], &Spacer=M.Data[WingPlayer];
        const auto &R=PostData.Ratings();
        return PostData.Power+R.Screening+R.Security+R.Accuracy+
            Spacer.Pace+Spacer.ArcShot()+Spacer.Ratings().CatchShoot;
    };
    Reverse=PreferSetter(M,W,P) || (!PreferSetter(M,P,W) && Fit(W,P)>Fit(P,W)+30);
    // The lead cannot trade places after initiating the handoff.
    const auto &Guard=M.Data[S.Slots[Lead]];
    const auto &Hub=M.Data[Reverse ? W : P].Ratings();
    if (Guard.Handle<60 && Guard.Pace<65) return .15f;
    return Hub.Security+Hub.Accuracy<85 ? .6f : 1.f;
}

// Pass and follow twice. The first receiver must turn the corner,
// find the cutter and screen. The last receiver attacks off that pick.
static float Weave1Fit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int H=S.Slots[Lead], W=S.Slots[Wing], P=S.Slots[Post];
    const auto Inverted=[&](int First,int Last) {
        return PreferSetter(M,First,H) || PreferSetter(M,Last,First);
    };
    const auto Fit=[&](int First,int Last) {
        const auto &A=M.Data[First], &B=M.Data[Last];
        const auto &R=A.Ratings();
        return A.Handle+R.Accuracy+R.Vision+R.Screening+
            B.Handle+B.Pace+B.InsideShot()+B.BestJumper();
    };
    // A fixed lead can make both orders poor. Leave that possession
    // to another set instead of making the post dribble off a guard.
    const bool Bad=Inverted(W,P), BadReverse=Inverted(P,W);
    Reverse=Bad!=BadReverse ? Bad : Fit(P,W)>Fit(W,P)+25;
    if (Bad && BadReverse) return 0.f;
    const auto &First=M.Data[Reverse ? P : W];
    const auto &Last=M.Data[Reverse ? W : P];
    if (First.Handle<55 || Last.Handle<55) return .2f;
    return First.Ratings().Accuracy+First.Ratings().Vision<100 ? .6f : 1.f;
}

// Two handoffs. Each giver screens immediately after the exchange.
// Keep a secure handler in the middle and a downhill threat at the end.
static float Weave2Fit(const FMatch &M,const FSetCall &S,bool &Reverse)
{
    const int H=S.Slots[Lead], W=S.Slots[Wing], P=S.Slots[Post];
    const auto Inverted=[&](int Middle,int Last) {
        return PreferSetter(M,Middle,H) || PreferSetter(M,Last,Middle);
    };
    const auto Fit=[&](int Middle,int Last) {
        const auto &A=M.Data[Middle], &B=M.Data[Last];
        const auto &R=A.Ratings();
        return A.Handle+R.Security+R.Screening+R.Vision+
            B.Handle+B.Pace+B.Ratings().PullUp+B.InsideShot();
    };
    const bool Bad=Inverted(W,P), BadReverse=Inverted(P,W);
    Reverse=Bad!=BadReverse ? Bad : Fit(P,W)>Fit(W,P)+25;
    if (Bad && BadReverse) return 0.f;
    const auto &Middle=M.Data[Reverse ? P : W], &Last=M.Data[Reverse ? W : P];
    if (Middle.Handle<55 || Last.Handle<55) return .2f;
    return Middle.Ratings().Security+M.Data[H].Ratings().Security<100 ? .6f : 1.f;
}

// Same order as Sets. Score the formation before the weighted draw.
using FRoleFit=float (*)(const FMatch &,const FSetCall &,bool &);
static constexpr FRoleFit Fits[] = {
    Back1Fit, Back2Fit, ScissorsFit, Away1Fit, Away2Fit,
    Split1Fit, Split2Fit, Weave1Fit, Weave2Fit
};
static_assert(UE_ARRAY_COUNT(Fits)==PickRollIndex);

static int ChooseSet(const FMatch &M, const FSetCall &S, FRandomStream &Draw, bool &SwapPair)
{
    const auto &H = M.Data[S.Slots[Lead]];
    const ERole Target=ScreenTarget(M,S);
    const bool Tight = Gap(M.A[M.Owner].P, M.A[M.NearestOpponent(M.Owner)].P) <= PressureM;
    float Total = 0;
    int Selected = -1;
    for (int K = 0; K < UE_ARRAY_COUNT(Fits); ++K)
    {
        const auto &Wgt = Sets[K].Fit;
        if (K == S.Previous[M.Team] || Wgt.Base <= 0) continue;
        // Back 1 returns to the original handler. Back 2 frees a teammate.
        if (Target!=Nobody && ((K==BackLeadIndex && Target!=Lead && !RimFinisher(M,S.Slots[Lead])) ||
            (K==BackWingIndex && Target==Lead))) continue;
        bool Reverse=false;
        const float Fit=Fits[K](M,S,Reverse);
        const int W=S.Slots[Reverse ? Post : Wing], P=S.Slots[Reverse ? Wing : Post];
        const auto &B=M.Data[P];
        const auto Range=K==BackLeadIndex ? H.ArcShot() :
            Sets[K].ScreenAway ? (FreeLead(M,S,P) ? H.ArcShot() : B.ArcShot()) : M.Data[W].ArcShot();
        const float Weight = Fit*(Wgt.Base + (Wgt.Handle*H.Handle + Wgt.Range*Range +
            Wgt.Power*(B.Power+B.Finish)*.5f) / M.T.Decision.RatingScale + (Tight ? Wgt.Pressure : 0));
        Total += Weight;
        if (Draw.FRand()*Total < Weight) { Selected=K; SwapPair=Reverse; }
    }
    return Selected;
}

static void End(FMatch &G, FSetCall::EExit Why)
{
    auto &S = G.Audit.Set;
    if (G.Harness)
        COURT_REPORT(TEXT("AI SET_EXIT id=%d team=%d index=%d phase=%d reason=%d live=%.3f"),
            S.Trip, G.Team, S.Index, S.Phase, int(Why), G.Live);
    S.Exit = Why;
    S.LastPhase = S.Phase;
    S.Phase = -1;
    for (int I : S.Slots)
    {
        auto &P = G.A[I];
        if (P.Route == ERoute::Approach || P.Route == ERoute::Set)
        {
            P.Route = ERoute::Space;
            P.RouteTime = 0;
        }
    }
}

static int BallRole(const FBeat &Beat)
{
    for (int J = 0; J < 3; ++J)
        if (Beat.Jobs[J].Move == Feed || Beat.Jobs[J].Move == HandOffPass) return J;
    return -1;
}

// Leave a real attack window. Count the remaining setup, pass travel and
// catch reads up to the finishing action, using the current court positions.
static float TimeToFinish(const FMatch& M,const FSetCall& S,float Age)
{
    const auto& Play=Sets[S.Index];
    float Cost=0;
    for (int J=S.Phase; J<Play.Count-1; ++J)
    {
        const auto& Step=J==S.Phase ? CurrentBeat(S) : Play.Beats[J];
        const float Read=Step.Trigger==Form ? M.T.Decision.MinHoldS : Step.MinS;
        Cost+=FMath::Max(0.f,Read-(J==S.Phase ? Age : 0.f));
        if (Step.Trigger!=Catch) continue;
        const int From=BallRole(Step);
        if (From<0 || Step.Jobs[From].Partner==Nobody) continue;
        const int Sender=S.Slots[From];
        const int Receiver=J==S.Phase && S.AwayTarget>=0 ? S.AwayTarget : S.Slots[Step.Jobs[From].Partner];
        const auto Target=M.A[Receiver].P;
        const float Flight=float(Gap(M.A[Sender].P,Target))/M.DeliverySpeed(Sender,Target);
        Cost+=M.T.Decision.PerceptionS+FMath::Max(M.T.SharedReference.PassMinFlightS,Flight);
    }
    return Cost;
}

// Publish the selected script, including unvisited beats. Replays can then
// distinguish a planned cut from a freelance one without a second playbook.
static void Script(const FSet &Play)
{
    static const TCHAR *Names[] = {TEXT("space"),TEXT("cut"),TEXT("screen"),TEXT("use"),
        TEXT("pass"),TEXT("handoff"),TEXT("drive"),TEXT("seal"),TEXT("hold")};
    for (int K=0; K<Play.Count; ++K)
    {
        const auto &B=Play.Beats[K];
        COURT_REPORT(TEXT("AI SET_SCRIPT play=%s phase=%d a=%s,%d b=%s,%d c=%s,%d"),
            Play.Key,K,Names[B.Jobs[0].Move],int(B.Jobs[0].Partner),
            Names[B.Jobs[1].Move],int(B.Jobs[1].Partner),Names[B.Jobs[2].Move],int(B.Jobs[2].Partner));
    }
}

static void Advance(FMatch &G,const FMatch &M)
{
    auto &S=G.Audit.Set;
    if (S.Phase+1>=Sets[S.Index].Count) return End(G,FSetCall::Finish);
    // A post who catches above the elbow shortens the lead's runway.
    // Stagger the two crossing depths and start looking for the return sooner.
    if (S.Index==ScissorsIndex && S.Phase==1)
        S.HighEntry=FMath::Abs(M.Rim(M.Team).X-M.A[M.Owner].P.X)>Elbow.Spot.Depth+ScreenUse::HipGapM &&
            Gap(M.A[S.Slots[Lead]].P,At(M,S,Top.Spot))<=ArrivedM;
    // The point guard can be our best shooter. After giving up the ball
    // on the entry, let her run off the big instead of setting the pick.
    if (!S.Manual && S.Phase==1)
    {
        const int H=S.Slots[Lead], P=S.Slots[Post], W=S.Slots[Wing];
        if (Sets[S.Index].ScreenAway && FreeLead(M,S,P))
            Swap(S.Slots[Lead],S.Slots[Post]);
        else if (S.Index==SplitIndex && PreferSetter(M,W,H))
            Swap(S.Slots[Lead],S.Slots[Wing]);
    }
    ++S.Phase;
    S.Since=M.Live;
    S.Planted=-1;
    if (G.Harness)
        COURT_REPORT(TEXT("AI SET_PHASE id=%d index=%d phase=%d live=%.3f owner=%d"),
            S.Trip,S.Index,S.Phase,M.Live,M.Owner);
}
}

// Only the first live recovery can offer the point guard the ball.
// No waiting for a guard to get open, no reversal on the following catch.
static int EntryOutlet(const FMatch &G, const FPlanRead &R)
{
    const auto &M = R.M;
    const int I = R.I, To = G.Initiator;
    const auto &S = G.Audit.Set;
    // Rebounders can give the ball up while jogging. A clean hit-ahead
    // or an actual breakaway still outranks the short exchange.
    if (M.Phase==EPlay::Carry && I==M.Owner && R.D.Pace<60 &&
        M.IsTeammate(I,To) && M.Data[To].Handle>=R.D.Handle+15 && InsideFirst(M,I) &&
        !M.InFrontcourt(R.P.P) && !LastTrip(M) && !S.Manual && S.Phase<0 &&
        !G.HumanControlled(I) && !M.Basics && !M.Breakaway(I) &&
        !R.P.Hold && !R.P.Lay && !R.P.Committed && M.CanReceive(To) &&
        !ScreenInProgress(M.A[To],G.Plans[To]) && Gap(M.A[To].P,R.P.P)<6. &&
        (M.Passer!=To || R.P.Caught>=M.T.Pass.ReturnLockS) && Deadline(M)>Book::MinStartS)
    {
        const auto Best=R.Delivery();
        if (!Best.Mandatory && !Best.OpenPoints)
        {
            const auto Feed=Best.Receiver==To ? Best : R.DeliveryTo(To);
            if (Feed.Open && Feed.ExchangeLane && !Feed.Unsafe && !Feed.Risk && !Feed.Lob &&
                Feed.Flight>0 && Gap(Feed.End,R.Hoop)<=Gap(R.P.P,R.Hoop)+M.T.Pass.AheadM)
                return To;
        }
    }
    if (M.Phase != EPlay::Carry || I != M.Owner || G.PossessionReceiver != I ||
        G.InboundHandler == I || !M.IsTeammate(I, To) || S.Phase >= 0 || S.Manual ||
        S.Exit != FSetCall::None || M.Basics || M.Human == M.Team || M.Passer >= 0 ||
        LastTrip(M) || ProtectLead(M) || Deadline(M) <= Book::MinStartS || Transition(M) ||
        M.Live - M.ControlAt > M.T.Partner.ProbeS || M.Breakaway(I) || OpenFinish(M) ||
        Gap(R.P.P,R.Hoop) <= R.T.Shot.OrdinaryThreeMaxM || !R.P.Free() || R.P.Committed ||
        R.P.Post.Active || G.HumanControlled(I) || !OpenOutlet(M,To) || !M.A[To].Free())
        return INDEX_NONE;

    // Transition can expire while the break is still running. Use the
    // carrier's own momentum and the same observed defense as every pass.
    const auto &Carrier = G.A[I];
    const V2 Toward = Unit(R.Hoop-Carrier.P);
    const double SpeedIn = Carrier.Velocity | Toward;
    int Numbers = 1;
    for (int J : M.Teammates(I))
    {
        if (G.HumanControlled(J) || ScreenInProgress(M.A[J],G.Plans[J]) ||
            M.A[J].Route == ERoute::Roll || M.A[J].Route == ERoute::Backdoor)
            return INDEX_NONE;
        if (!M.A[J].Down && ((M.A[J].P-Carrier.P)|Toward) > 0) ++Numbers;
    }
    for (int J : M.RivalOrder(I))
        if (!M.A[J].Down && ((M.A[J].P-Carrier.P)|Toward) > 0) --Numbers;
    if (Numbers > 0 || Carrier.Sprinting || SpeedIn >= M.T.DriveSpeed || M.Open(I) ||
        (SpeedIn > 0 && ClearRimRun(R)) || ReadScreen(M).Guard >= 0)
        return INDEX_NONE;

    const auto Edge = Advantage(M,I);
    if (Edge.Beaten || Edge.Continuation || Edge.Receiver >= 0) return INDEX_NONE;
    // Compare both receivers first. The normal mandatory outlet, scoring
    // cut always owns the play ahead of a voluntary reset.
    const auto Best = R.Delivery();
    if (Best.Mandatory || Best.OpenPoints || Best.Cut) return INDEX_NONE;
    const auto Feed = Best.Receiver == To ? Best : R.DeliveryTo(To);
    if (!Feed.Open || !Feed.LiveLane || !Feed.ExchangeLane || Feed.Unsafe || Feed.Risk ||
        Feed.Value < 0 || Feed.Mandatory || Feed.Lob ||
        Gap(Feed.End,R.Hoop) > Gap(R.P.P,R.Hoop) + M.T.Pass.AheadM ||
        (M.InFrontcourt(R.P.P) && !M.InFrontcourt(Feed.End)) ||
        Deadline(M) <= Feed.Flight + M.T.Decision.PerceptionS + Book::MinStartS)
        return INDEX_NONE;
    return To;
}

static bool BackPin(const FMatch &M,int Setter)
{
    const int D=M.A[Setter].Mark;
    return M.TeamOf(D)==1-M.Team && !M.A[D].Down && !M.A[D].Stun &&
        M.Data[Setter].CourtInches()>=M.Data[D].CourtInches()+3 && Gap(M.A[D].P,M.Rim(M.Team))<4.5;
}

// A late switch or a second defender on the cutter can free the setter.
// Use the observed matchup, leaving an uncontested cut to the rim alone.
static bool BackSlip(const FMatch &M,int Setter,int Cutter,bool RequireHelp)
{
    const int D=M.A[Setter].Mark;
    if (M.TeamOf(D)!=1-M.Team || M.Breakaway(Cutter) || M.Open(Cutter)) return false;
    const auto &Q=M.A[D];
    const double ToCut=Gap(Q.P,M.A[Cutter].P);
    // A dropping defender may be close to the curl and still between
    // the setter and the rim. Only slip behind a committed helper.
    const bool Help=ToCut<M.T.Pass.OpenM && ToCut<Gap(Q.P,M.A[Setter].P) &&
        Gap(Q.P,M.Rim(M.Team))>Gap(M.A[Setter].P,M.Rim(M.Team))-.5;
    // A size mismatch alone cannot tell us that the post is free. Keep
    // the cutter as the first read until the big's defender commits.
    return Help || (!RequireHelp && BackPin(M,Setter));
}

// The transition timer can expire before the last defender gets back.
// A switching defender may be the one containing the ball. A guard who
// is running away from it cannot count as the point of attack.
static bool SettledDefense(const FMatch& M)
{
    const V2 Hoop=M.Rim(M.Team), Ball=M.A[M.Owner].P, In=Unit(Hoop-Ball);
    bool Point=false;
    for (int J:M.RivalOrder(M.Owner))
    {
        const auto& Q=M.A[J];
        if (Q.Down || Q.Stun || Q.Broken || Q.Bowl.StumbleSpan>0 || (Q.P|Hoop)<0)
            return false;
        const double Ahead=(Q.P-Ball)|In;
        const double Retreat=Q.Velocity|In;
        if (Ahead<-M.DefenseRules.EnterM || Retreat>M.DefenseRules.ShuffleCapMps ||
            (Retreat>M.T.DriveSpeed && (Q.Sprinting || !M.CanSeeShooter(Q))))
            return false;
        if (Ahead>0 && !Q.Air && M.CanSeeShooter(Q) &&
            LineGap(Q.P,Ball,Hoop)<=M.DefenseRules.EnterM) Point=true;
    }
    return Point;
}

static bool AttackInProgress(const FMatch& G,const FPlanRead& R,bool Forming)
{
    const auto& M=R.M;
    const auto& N=G.Plans[R.I];
    const auto& P=G.A[R.I]; // own momentum, opponents from the perceived court
    if (M.Breakaway(R.I) || M.ThreatState.Bit || TurnedGuard(M,R.I)) return true;
    if (N.Id==M.Id && N.Owner==R.I && (N.AdvantageUntil>G.Live ||
        (N.RimRunUntil>G.Live && ClearRimRun(R)))) return true;
    if (P.DeadDribble || M.IsContained(R.I) || (P.Velocity|Unit(R.Hoop-P.P))<M.T.DriveSpeed)
        return false;
    // Once called, the lead may move forward to a formation spot.
    // That scripted stride only wins a drive if the lane really opens.
    if (Forming) return ClearRimRun(R);
    // Release the lead only when a real body has met the push. A runner
    // can be at full speed without using Turbo, including off the catch.
    for (int J:M.RivalOrder(R.I))
    {
        const auto& Q=M.A[J];
        if (Q.Free() && M.CanSeeShooter(Q) && InDrivePath(R,Q,R.Hoop) &&
            Gap(Q.P,R.P.P)<=Book::PressureM) return false;
    }
    return true;
}

static bool OpenSetShot(const FPlanRead& R,double Range)
{
    if (Range>R.T.Shot.OrdinaryThreeMaxM ||
        !ShotOpenness::Read(R.M,R.I,R.P.P,EFinish::Jumper).WideOpen) return false;
    const auto Shot=R.BestShot();
    return Shot.Utility>0 && !Shot.Risk && !Shot.Hopeless && Shot.EV>=Shot.Floor;
}

// A catch can invalidate a delayed sample and postpone the next team read.
// Release the call on the real shot or period clock even through that gap.
// An airborne pass and a human-operated screen keep their destinations.
void ReleaseLateSet(FMatch& G,float NextReadS)
{
    auto& S=G.Audit.Set;
    if (S.Trip==G.Id && S.Phase>=0 && !S.Manual &&
        Deadline(G)<=G.T.Shot.BestLookByS+G.T.Partner.SwingS+NextReadS)
        Book::End(G,FSetCall::ShortClock);
}

void UpdateSet(FMatch &G, const FMatch &M)
{
    using namespace Book;
    auto &S = G.Audit.Set;
    if (S.Trip != M.Id)
    {
        if (S.Phase>=0) End(G,FSetCall::Broken);
        S.Trip = M.Id;
        S.Spacing={};
        S.Manual=false;
        S.Decided=false;
        S.Break=FSetCall::Unread;
        S.LastPhase=-1;
        S.Screens=S.Exchanges=0;
        S.DoubleCut=false;
        S.HighEntry=false;
        S.AwayTarget=-1;
        S.EarlyReceiver=-1;
        S.Since=M.Live;
        S.Index = S.Phase = -1;
        S.Exit = FSetCall::None;
    }
    if (S.Spacing.Handler>=0 && (M.Phase!=EPlay::Carry || M.Owner!=S.Spacing.Handler ||
        M.A[M.Owner].Mark!=S.Spacing.Guard))
        S.Spacing={};
    if (S.Exit != FSetCall::None) return;
    bool Manual = M.Human == M.Team || M.TeamOf(M.Selected) == M.Team;
    if (G.LocalTeams)
        for (int J : M.TeamPlayers(M.Team)) Manual |= !G.Cpu[J];
    if (G.Basics) return;
    if (Manual && M.Phase==EPlay::Carry)
    {
        // A human stays in control of the ball. Pair the two free teammates
        // only in a settled half court. A drive or explicit ball pick wins.
        const int H=M.Owner;
        const auto Human=[&](int J){return G.LocalTeams ? !G.Cpu[J] : G.Selected==J;};
        bool Called=false;
        int Setter=-1, Runner=-1;
        for (int J:M.Teammates(H))
        {
            Called|=G.Plans[J].CalledPick;
            const auto& P=G.Audit.Picks[J];
            if (P.Active(G.Id) && P.Human && !P.Reported && P.User!=H)
            {
                Setter=J;
                Runner=P.User;
            }
        }
        const V2 ToHoop=M.Rim(M.Team)-M.A[H].P;
        if (S.Phase>=0 && Sets[S.Index].Beats[S.Phase].Trigger==Contact && H!=S.Slots[Wing])
            return End(G,FSetCall::Broken);
        if ((S.Phase<0 || H==S.Slots[Wing]) && (Called || ToHoop.Size()<M.DunkLimits.RimAttackM ||
            (M.A[H].Velocity|Unit(ToHoop))>=M.T.DriveSpeed))
        {
            if (S.Phase>=0) End(G,FSetCall::Broken);
            return;
        }
        if (S.Phase<0)
        {
            if (Transition(M) || ToHoop.Size()>EntryM || Deadline(M)<MinStartS) return;
            if (Human(H))
            {
                if (M.Live-S.Since<PlantS || !SettledDefense(M) ||
                    AttackInProgress(G,FPlanRead(M,H),false)) return;
                Setter=M.Audit.Trio.Roller;
                Runner=M.Audit.Trio.Wing;
                if (!M.IsTeammate(H,Setter) || !M.IsTeammate(H,Runner) ||
                    Human(Setter) || Human(Runner)) return;
            }
            if (Setter<0 || Runner<0 || Setter==Runner) return;
            S.Manual=true;
            S.Slots[Lead]=Setter;
            S.Slots[Wing]=H;
            S.Slots[Post]=Runner;
            S.Index=AwayIndex;
            S.Mirror=M.A[Runner].P.Y<0 ? 1 : -1;
            S.Phase=1;
            Advance(G,M);
        }
    }
    ReleaseLateSet(G,1.f/M.T.Decision.Hz);
    if (S.Exit==FSetCall::ShortClock) return;
    if (M.Phase == EPlay::Pass) return;
    if (M.Phase != EPlay::Carry)
    {
        if (S.Phase >= 0) End(G,M.Phase == EPlay::Loose ? FSetCall::Broken : FSetCall::Finish);
        return;
    }
    const int I = M.Owner;
    const double Range = Gap(M.A[I].P, M.Rim(M.Team));
    if (S.Phase < 0)
    {
        // The radial entry circle reaches into the backcourt. A formation
        // there can stop the handler behind the stripe for an entire beat.
        if ((M.A[I].P | M.Rim(M.Team)) < 0 || Range > EntryM ||
            Range < M.DunkLimits.RimAttackM || Deadline(G) < MinStartS ||
            ProtectLead(M) || M.Breakaway(I) || Transition(M)) return;
        if (!Manual)
        {
            // A gather or pass may already have started since the delayed
            // sample. The lead knows their own commitment immediately.
            const auto& LeadPlayer=G.A[I];
            if (LeadPlayer.Hold || LeadPlayer.Committed || LeadPlayer.Lay || LeadPlayer.Throw.Left) return;
            if (!SettledDefense(M) || OpenRimCutter(G,M)>=0) return;
            for (int J:M.Teammates(I))
                if ((G.A[J].Route==ERoute::PostSeal || G.A[J].Route==ERoute::SealApproach) &&
                    G.A[J].RouteTime>0 && Deadline(M)>M.T.Partner.AttackS) return;
            const FPlanRead Read(M,I);
            const auto Edge=Advantage(M,I);
            if (Edge.Beaten || Edge.Continuation || Edge.Receiver>=0 || AttackInProgress(G,Read,false) ||
                EntryOutlet(G,Read)>=0) return;
            const auto Feed=Read.Delivery();
            if (Feed.Mandatory || Feed.OpenPoints>0 || OpenSetShot(Read,Range)) return;
        }
        S.Slots[Lead] = I;
        S.Slots[Wing] = M.Audit.Trio.Wing;
        S.Slots[Post] = M.Audit.Trio.Roller;
        if (!M.IsTeammate(I,S.Slots[Wing]) || !M.IsTeammate(I,S.Slots[Post])) return;
        FRandomStream Draw(HashCombineFast(uint32(G.Audit.Seed), uint32(M.Id)));
        bool Reverse=false;
        int Choice=S.Forced>=0 ? S.Forced : QuickChoice(G,M,S,Reverse);
        if (Choice<0)
        {
            if (Deadline(G)<=M.T.Partner.AttackS)
            {
                S.Exit=FSetCall::Freelance;
                return;
            }
            // A teammate already committed to a ball screen has priority.
            // Do not redirect them to a different off-ball play.
            for (int J:M.Teammates(I))
                if (LivePick(G,J))
                {
                    S.Exit=FSetCall::Freelance;
                    return;
                }
            Choice=ChooseSet(M,S,Draw,Reverse);
        }
        if (Choice<0 || Choice>=UE_ARRAY_COUNT(Sets)) return;

        // Count only real options. No play is owed after a break, open
        // shot or a clock too short for the nearest screener to get there.
        if (!Manual && S.Forced<0 && !S.Decided)
        {
            S.Decided=true;
            if (!CallThisTrip(G,S.FreelanceBalance[M.Team]))
            {
                S.Exit=FSetCall::Freelance;
                return;
            }
        }
        S.Index=Choice;
        if (S.Forced>=0 && !Quick(S.Index)) Fits[S.Index](M,S,Reverse);
        if (!S.Manual && Reverse) Swap(S.Slots[Wing],S.Slots[Post]);
        S.Mirror = M.A[S.Slots[Wing]].P.Y >= 0 ? 1 : -1;
        if (S.Index==IsoIndex)
            S.Mirror=IsolationSide(M,I);
        else if (BallScreen(S.Index))
            S.Mirror=M.A[S.Slots[Wing]].P.Y<0 ? 1 : -1;
        S.Previous[M.Team] = S.Index;
        S.Since = M.Live;
        S.Planted = -1;
        S.Phase = 0;
        if (G.Harness)
        {
            COURT_REPORT(TEXT("AI SET id=%d team=%d index=%d live=%.3f handler=%d wing=%d big=%d mirror=%d"),
                M.Id,M.Team,S.Index,M.Live,I,S.Slots[Wing],S.Slots[Post],S.Mirror);
            Script(Sets[S.Index]);
        }
    }
    const auto &Play = Sets[S.Index];
    const auto &Beat = CurrentBeat(S);
    if (Deadline(M) <= Play.BailS || ProtectLead(M)) return End(G,FSetCall::ShortClock);
    if (Quick(S.Index))
    {
        const int Setter=S.Slots[Post];
        if (I!=S.Slots[Lead] || M.A[I].DeadDribble) return End(G,FSetCall::Advance);
        const float Age=M.Live-S.Since;
        const auto Edge=Advantage(M,I);
        const FPlanRead Read(M,I);
        const bool Attacking=Edge.Beaten || Edge.Continuation || AttackInProgress(G,Read,true);
        const auto& Pick=G.Audit.Picks[Setter];
        const bool Turning=G.PlayThroughScreens && BallScreen(S.Index) && !S.Phase &&
            Pick.Active(G.Id) && Pick.User==I && Pick.Ball==I && !Pick.Rejected &&
            !Pick.Reported && Pick.Passed<0 && G.Live-Pick.At<ScreenUse::MaxHoldS;
        const auto Outlet=Read.Delivery();
        // A helper can recover before the pass arrives. Use the handler's
        // scoring read before cancelling a ball screen for a rotation.
        if (Edge.Receiver>=0 && !Turning &&
            (!G.PlayThroughScreens || !BallScreen(S.Index) || S.Phase ||
             ScoringOutlet(Read,Outlet,Edge.Receiver)>=0))
            return End(G,FSetCall::Advantage);
        if (Outlet.Mandatory) return End(G,FSetCall::Advance);
        if (Range<M.T.LayTravel || OpenSetShot(Read,Range)) return End(G,FSetCall::OpenLook);
        if (S.Index==IsoIndex)
        {
            // A live crossover or first step is the payoff. Keep the other
            // two clear through it, but let the scorer take a new opening.
            if (Crowded(M,I,M.T.Pass.PressureM) || (!Attacking && !IsolationEdge(M,I,false)))
                return End(G,FSetCall::Advantage);
            if (!S.Phase)
            {
                if (Attacking || ClearIsolation(M,S)) Advance(G,M);
                else if (Age>=Beat.LimitS) End(G,FSetCall::Denied);
            }
            else if (Age>=Beat.LimitS) End(G,FSetCall::Finish);
            return;
        }
        if (S.Phase)
        {
            if (Age>=Beat.LimitS) End(G,FSetCall::Finish);
            return;
        }
        const auto& P=G.A[Setter];
        const bool Used=Pick.Active(G.Id) && Pick.Ball==I && Pick.User==I && Pick.At>=S.Since &&
            (Pick.Passed>=S.Since || Pick.Result>=0 || Pick.Switched);
        if (Used) S.Screens=1;
        if (P.Route==ERoute::Set && P.Velocity.Size()<=M.T.PlantSpeed && S.Planted<0)
            S.Planted=M.Live;
        // UpdateSet runs before the setter decides. When the last chase
        // step uses the entire hold, let a used pick release on this read.
        const bool Expired=S.Planted>=0 && M.Live-S.Planted>=ScreenUse::MaxHoldS &&
            !ScreenUse::Hold(G,M,Setter);
        if (Expired && G.PlayThroughScreens && Used && !Pick.Rejected && Pick.ReleaseAt<0 &&
            P.Route==ERoute::Set && P.Free() && !P.Stun && !G.HumanControlled(Setter))
            StartScreenExit(G,M,S);
        // The handler can turn the corner immediately. Don't cancel
        // the setter's release at the instant the pick earns daylight.
        if (P.Route==ERoute::Roll || P.Route==ERoute::Pop)
        {
            S.Break=P.Route==ERoute::Pop ? FSetCall::PopOut : FSetCall::SlipInside;
            Advance(G,M);
        }
        else if (Attacking && P.Route!=ERoute::Set) End(G,FSetCall::Advantage);
        else if (P.Down || P.Stun || (S.Planted<0 && Age>=Beat.LimitS) || Expired)
            End(G,FSetCall::Denied);
        return;
    }
    // A new opening during formation takes priority over the scripted
    // first pass. Later beats retain their intended cuts and handoffs.
    if (!S.Manual && S.Phase==0 && AttackInProgress(G,FPlanRead(M,I),true))
        return End(G,FSetCall::Advantage);
    // A back screen has no scripted passer during contact. A pass to the
    // cutter can beat the pick there, so free both players on the catch.
    if (!S.Manual && Beat.Trigger==Contact && (S.Index==BackLeadIndex || S.Index==BackWingIndex) &&
        I!=S.Slots[S.Index==BackLeadIndex ? Wing : Lead])
        return End(G,FSetCall::Advance);
    const int From = BallRole(Beat);
    if (From>=0 && I!=S.Slots[From])
    {
        // Either crossing cutter can finish. Assign the drive to the actual
        // receiver only after the catch, keeping both routes intact in flight.
        if (!S.Manual && S.Index==ScissorsIndex && S.Phase==3 && I==S.Slots[Wing])
            Swap(S.Slots[Lead],S.Slots[Wing]);
        if (I!=(S.AwayTarget>=0 ? S.AwayTarget : S.Slots[Beat.Jobs[From].Partner])) return End(G,FSetCall::Broken);
        if (Beat.Jobs[From].Move==HandOffPass) ++S.Exchanges;
        return Advance(G,M);
    }
    const float Age = M.Live-S.Since;
    if (S.Phase+1 >= Play.Count)
    {
        if (Age>=Beat.LimitS) End(G,FSetCall::Finish);
        return;
    }
    // A switch is a new matchup, not a reason to discard every remaining
    // action. Keep genuine breakaways, the beaten hip and the vacated shooter.
    const auto Edge = Advantage(M,I);
    // CommitKick also marks the planned entry as a kick-out. The catch
    // itself is expected on this beat. Still act on a real opening below.
    const bool EntryCatch = S.Phase==2 && S.EarlyReceiver==I && IsKickCatch(M,I);
    if (Edge.Beaten || (Edge.Continuation && !EntryCatch) || Edge.Receiver >= 0 ||
        M.Breakaway(I) || M.ThreatState.Bit)
        return End(G,FSetCall::Advantage);
    for (int J : S.Slots)
        if (M.A[J].Down) return End(G,FSetCall::Broken);
    const FPlanRead R(M,I);
    if (R.Delivery().Mandatory) return End(G,FSetCall::Advance);
    if (Range < M.T.LayTravel) return End(G,FSetCall::OpenLook);
    if (!(S.Manual && (G.LocalTeams ? !G.Cpu[I] : G.Selected==I)) && OpenSetShot(R,Range))
        return End(G,FSetCall::OpenLook);
    if (!S.Manual && S.Phase+1<Play.Count && G.Phase==EPlay::Carry && G.Owner==I &&
        !G.A[I].Throw.Left && !G.A[I].Hold && !G.A[I].Committed &&
        !G.A[I].Lay && S.Planted<0 && S.AwayTarget<0 &&
        Deadline(G)<=Play.BailS+TimeToFinish(M,S,Age))
        return End(G,FSetCall::ShortClock);
    if (Beat.Trigger == Catch)
    {
        // Recheck until the passer commits. Never redirect a throw in flight.
        if (!S.Manual && (S.Index==BackLeadIndex || S.Index==BackWingIndex) &&
            From>=0 && S.Screens>0 && S.AwayTarget!=S.Slots[Post] && !G.A[I].Throw.Left &&
                BackSlip(M,S.Slots[Post],S.Slots[Beat.Jobs[From].Partner],G.PlayThroughScreens))
        {
            S.AwayTarget=S.Slots[Post];
            S.Break=FSetCall::SlipInside;
        }
        // Allow one extra flash for an entry or a handoff. The clock and
        // advantage reads above still own the possession on every tick.
        const bool Meet = S.Phase==1 || (From>=0 && Beat.Jobs[From].Move==HandOffPass);
        const float Limit = Beat.LimitS + (Meet ? FlashS : 0.f);
        if (M.ThreatState.Holding() && S.Manual) S.Since=M.Live;
        else if (Age>=Limit && !M.A[I].Throw.Left && !G.A[I].Throw.Left)
            End(G,FSetCall::Denied);
        return;
    }
    if (Beat.Trigger == Contact)
    {
        bool Used=false;
        bool CutterClear=false;
        for (int J=0; J<3; ++J)
        {
            if (Beat.Jobs[J].Move!=Pick) continue;
            const int Screen=S.Slots[J];
            const auto& Use=G.Audit.Picks[Screen];
            Used=Use.Active(G.Id) && Use.User==S.Slots[Beat.Jobs[J].Partner] && Use.Passed>=S.Since;
            const auto &P=G.A[Screen];
            CutterClear=Used && !S.Manual && Use.User!=I &&
                (M.Data[Use.User].ArcShot()>=M.T.Defense.ShooterRange || RimFinisher(M,Use.User));
            // If the defense chases the shooter and leaves the big alone,
            // turn the pick into a slip. The passer still has to read help.
            const bool SlipBig=CutterClear && M.Data[Use.User].ArcShot()>=M.T.Defense.ShooterRange && RimFinisher(M,Screen) &&
                !M.Open(Use.User) && M.Open(Screen) && M.MayDunk(Screen);
            const bool Back=!S.Manual && (S.Index==BackLeadIndex || S.Index==BackWingIndex);
            if (Used && Back)
            {
                const int C=Use.User;
                const bool Slip=SlipBig || BackSlip(M,Screen,C,G.PlayThroughScreens);
                const bool Under=ScreenUse::Sagging(M,Use,M.A[Screen].P) || Use.Result==int(EScreenResult::Under);
                S.Break=Slip ? FSetCall::SlipInside :
                    Under && M.Data[C].ArcShot()>=M.T.Defense.ShooterRange ? FSetCall::PopOut : FSetCall::Curl;
                S.AwayTarget=Slip ? Screen : C;
                CutterClear=true;
            }
            else if (Used && (Play.ScreenAway || SlipBig || S.Index==SplitIndex) && S.AwayTarget<0)
            {
                const auto& Defender=G.A[Use.Guard];
                const bool SwitchMark=SlipBig || Use.Switched || Defender.Mark==Screen;
                const bool Sag=ScreenUse::Sagging(G,Use,P.P);
                S.Break=SwitchMark ? FSetCall::SlipInside :
                    (Sag || Use.Result==int(EScreenResult::Under)) ? FSetCall::PopOut : FSetCall::Curl;
                S.AwayTarget=SwitchMark ? Screen : Use.User;
                if (G.Harness)
                    COURT_REPORT(TEXT("AI AWAY_READ id=%d live=%.3f s=%d u=%d target=%d move=%s"),
                        G.Id,G.Live,Screen,Use.User,S.AwayTarget,SwitchMark ? TEXT("slip") :
                        S.Break==FSetCall::PopOut ? TEXT("pop") : TEXT("curl"));
            }
            if ((P.Route!=ERoute::Set && !Use.Human) || P.Velocity.Size()>M.T.PlantSpeed) S.Planted=-1;
            else if (S.Planted<0)
            {
                S.Planted=M.Live;
                if (G.Harness)
                    COURT_REPORT(TEXT("AI SET_PLANT id=%d index=%d phase=%d live=%.3f actor=%d"),
                        S.Trip,S.Index,S.Phase,M.Live,Screen);
            }
        }
        const float HoldTime=Play.ScreenAway ? ScreenUse::PlantS : PlantS;
        if (CutterClear || (Used && S.Planted>=0 && Age>=Beat.MinS && M.Live-S.Planted>=HoldTime))
        {
            ++S.Screens;
            return Advance(G,M);
        }
        // A denied split still has two independent cuts available. Release the
        // setter before the screen hold expires and let the post read both.
        if (S.Index==SplitIndex && !Used && ((S.Planted<0 && Age>=1.8f) ||
            (S.Planted>=0 && M.Live-S.Planted>=ScreenUse::MaxHoldS)))
        {
            S.DoubleCut=true;
            S.Since=M.Live;
            S.Planted=-1;
            auto& Setter=G.A[S.Slots[Lead]];
            Setter.Route=ERoute::Space;
            Setter.RouteTime=0;
            return;
        }
        // Only extend a moving approach with room to turn in the frontcourt.
        // Near half court the outside shoulder can take us over the stripe.
        if (Beat.Read==Turn && S.Planted>=0 && !Used &&
            M.Live-S.Planted<ScreenUse::ApproachCapS &&
            M.InFrontcourt(M.A[I].P-Unit(M.Rim(M.Team))*M.T.Gap))
            for (int J=0; J<3; ++J)
                if (Beat.Jobs[J].Move==Pick && ScreenUse::Hold(G,M,S.Slots[J])) return;
        if (!Used && S.Planted>=0 && M.Live-S.Planted>=ScreenUse::MaxHoldS)
            for (int J=0; J<3; ++J)
                if (Beat.Jobs[J].Move==Pick && S.Slots[Beat.Jobs[J].Partner]!=I &&
                    ScreenUse::Hold(G,M,S.Slots[J])) return;
        if ((Age>=Beat.LimitS && S.Planted<0) ||
            (S.Planted>=0 && M.Live-S.Planted>=ScreenUse::MaxHoldS)) End(G,FSetCall::Denied);
        return;
    }
    bool Done = Age >= Beat.LimitS;
    if (Beat.Trigger == Form && Age >= M.T.Decision.MinHoldS)
    {
        // Start the exchange as soon as the lead or receiver arrives.
        // The third runner fills behind it. A denied entry still has to
        // clear the normal lane checks in the next beat.
        const auto &Next = Play.Beats[S.Phase+1]; // The last beat returns above.
        const int SourceRole = BallRole(Next);
        const int ReceiverRole = SourceRole >= 0 ? int(Next.Jobs[SourceRole].Partner) : int(Nobody);
        const auto Arrived = [&](int J) {
            return Gap(M.A[S.Slots[J]].P, At(M,S,Beat.Jobs[J].Spot)) < ArrivedM;
        };
        const bool Ready = Arrived(Lead) ||
            (ReceiverRole >= 0 && ReceiverRole < Nobody && Arrived(ReceiverRole));
        // Count the catch and the read toward formation. A planted handler
        // can look for the entry while the third player fills the weak side.
        const bool Waiting = M.A[I].Stationary >= M.T.Decision.MinHoldS;
        Done |= !S.Manual && (Ready || Waiting);
        Done |= Age >= Beat.MinS && (Ready || Age >= Beat.MinS + FlashS ||
            (M.Audit.Trio.Id == M.Id && M.Live - M.Audit.Trio.Started >= M.T.Partner.ProbeS));
    }
    if (Done) Advance(G,M);
}

// Read a closing scoring window before a formation hold or setup dribble.
// Walk the same projected lanes as a help kick. Do not take a teammate
// out of a live break, an earned finish or a legal shot of her own.
bool TakeOpenShooter(FMatch &G, const FPlanRead &R)
{
    const auto &M = R.M;
    const auto &S = G.Audit.Set;
    if (M.Phase != EPlay::Carry || M.Owner != R.I || !R.P.Free() ||
        R.P.Post.Active || R.P.Committed || (S.Trip == M.Id && S.Manual) ||
        LastTrip(M) || Deadline(M) <= R.T.Shot.BestLookByS || Transition(M) ||
        Gap(R.P.P,R.Hoop) <= M.DunkLimits.RimAttackM || M.Breakaway(R.I))
        return false;
    // Take a shooter's open arc window before starting another set.
    // Require both the observed look and a clear forecast at release.
    const double Range = Gap(R.P.P,R.Hoop);
    const bool Arc = Range <= R.T.Shot.OrdinaryThreeMaxM && M.BeyondThree(Range,R.P.P.Y) &&
        !Driving(M) && !Crowded(M,R.I,R.T.Pass.PressureM) &&
        ShotOpenness::Read(M,R.I,R.P.P,EFinish::Jumper).Band != ShotOpenness::EBand::Contested;
    bool Candidate = false;
    for (int J : M.Teammates(R.I))
    {
        const V2 At = M.A[J].P;
        const double RangeM = Gap(At,R.Hoop);
        Candidate |= RangeM <= R.T.Shot.OrdinaryThreeMaxM && (OpenOutlet(M,J) ||
            (M.BeyondThree(RangeM,At.Y) && M.CanReceive(J) && M.A[J].Free() &&
             ShotOpenness::Read(M,J,At,EFinish::Jumper).Band != ShotOpenness::EBand::Contested));
    }
    if ((!Arc && !Candidate)) return false;
    const auto Outlet = R.Delivery();
    if (Outlet.Mandatory) return false;
    auto &N = G.Plans[R.I];
    if (Arc)
    {
        FCommands Press;
        Press.Shoot = true;
        const auto Look = R.Look(Press);
        if (Look.OpenThree && !Look.Risk && Look.Hold >= R.T.ReadTime &&
            Look.Release + R.T.Decision.ReleaseMarginS <= Deadline(M) &&
            Look.EV > 0 && (Look.EV >= Look.Floor || R.D.ArcShot() >= R.T.Defense.ShooterRange))
        {
            N.Edge = Look.Cmd;
            N.Hold = Look.Hold;
            N.FollowFake = false;
            N.EscapeUntil = 0;
            if (S.Trip == M.Id && S.Phase >= 0) Book::End(G,FSetCall::OpenLook);
            return true;
        }
    }
    const int To = ScoringOutlet(R, Outlet, -1, &G);
    if (To < 0) return false;
    const auto Feed = Outlet.Receiver == To ? Outlet : R.DeliveryTo(To);
    // This is a voluntary swing, after the mandatory and help reads.
    // Do not abandon a live set for a risky pass worth less than the
    // current shot floor after turnover cost.
    if (S.Trip == M.Id && S.Phase >= 0 && Feed.Risk > 0 && Feed.KickEV < Gate(M, Deadline(M)))
    {
        TraceKick(G,To,TEXT("swing"),TEXT("keepSet"),Feed,Gate(M,Deadline(M)),Feed.KickEV);
        return false;
    }
    const auto Own = R.BestShot();
    if (Own.Utility > 0)
    {
        // Compare actual expected points instead of treating any legal
        // contested attempt as an automatic veto on an open catch.
        const bool Better = BeatsContestedTwo(Feed.KickEV,Own,R.T.Inside);
        TraceKick(G,To,TEXT("swing"),Better ? TEXT("pass") : TEXT("preferOwn"),Feed,
            FMath::Max(Own.Utility > 0 ? Own.EV : 0.f,0.f),Feed.KickEV);
        if (!Better) return false;
    }
    N.Edge = AimKick(R,To);
    CommitKick(G,R.I,N.Edge);
    N.FollowFake = false;
    N.EscapeUntil = 0;
    if (S.Trip == M.Id && S.Phase >= 0) Book::End(G,FSetCall::OpenLook);
    return true;
}

// Use the actual lane forecast here. DeliveryTo can decline to price
// a safe exchange as a shot or a freelance return, leaving Pass.Risk unset.
static bool CleanSetPass(const FMatch &M, const FDelivery &Pass)
{
    const int To=Pass.Receiver;
    return Pass.ExchangeLane && !Pass.Unsafe && Pass.Read.Risk==0 &&
        M.CanReceive(To) && M.A[To].Free() && M.InFrontcourt(M.Lead(M.A[To]));
}

bool RunSet(FMatch &G, const FPlanRead &R)
{
    using namespace Book;
    auto &S = G.Audit.Set;
    const auto &M = R.M;
    const int I = R.I;
    if (S.Trip != M.Id || M.Phase != EPlay::Carry || M.TeamOf(I) != M.Team || !R.P.Free()) return false;
    if (S.Phase < 0)
    {
        if (!S.Manual && S.Exit!=FSetCall::None && SpaceCatch(G,R)) return true;
        // Recheck from the carrier's live feet before committing a pass.
        const int To = EntryOutlet(G,R);
        if (To < 0) return false;
        auto &Cmd = G.Plans[I].Edge;
        Cmd = AimKick(R,To);
        Cmd.Pass = true;
        return true;
    }
    const auto &Beat = CurrentBeat(S);
    const int Role = I == S.Slots[Lead] ? Lead : I == S.Slots[Wing] ? Wing : Post;
    const auto &Job = Beat.Jobs[Role];
    const float Age = M.Live-S.Since;
    auto &N = G.Plans[I];
    auto &Body = G.A[I];
    const bool Has = I == M.Owner;
    // Lift off the catch, before the point defender locks on. Round
    // the slot when the post plants to change the entry angle.
    const auto Drift = [&](FSpot Destination)
    {
        N.Target=At(M,S,Destination);
        // The next slot can be on the far side of the defender. First
        // round her outside hip, then turn toward the slot in open space.
        const V2 Hip=M.A[ClosestRival(M,I,R.P.P)].P-R.P.P;
        const V2 Path=N.Target-R.P.P;
        if (Hip.Size()<M.T.Pass.OpenM && (Path|Hip)>0)
        {
            const V2 Normal=Unit(Hip);
            const V2 Lateral=Across(Normal);
            const double Sign=(Lateral|Path)<0 ? -1. : 1.;
            N.Target=M.Bound(R.P.P+Lateral*(Sign*ClearStepM)-Normal*M.T.Decision.ArrivalM);
        }
        N.Run=N.Urgent=true;
    };
    if (Quick(S.Index))
    {
        const bool Acted=RunQuick(G,R,Role);
        if (Role==Post && BallScreen(S.Index) && !S.Phase &&
            (!Acted || Body.Route==ERoute::Space)) End(G,FSetCall::Denied);
        return Acted;
    }
    const bool PromptFeed=G.PlayThroughScreens && !S.Manual;
    // Space to receive is not necessarily space to score. A planned feed
    // can start early, but a voluntary detour needs a cut or a scoring read.
    if (Has && !S.Manual && !Body.Hold && !Body.Committed && !Body.Post.Active && !ProtectLead(M) && !LastTrip(M) &&
        Gap(R.P.P,R.Hoop) > M.DunkLimits.RimAttackM && !Driving(M) && !M.Open(I))
    {
        const auto Pass = R.Delivery();
        const int To = Pass.Receiver;
        const auto &Entry = Sets[S.Index].Beats[1].Jobs[Lead];
        const bool EarlyEntry = S.Phase<=1 && Role==Lead && Entry.Move==Feed &&
            Entry.Partner!=Nobody && To==S.Slots[Entry.Partner];
        const bool Scripted = Job.Move==Feed && Job.Partner!=Nobody &&
            (To==(S.AwayTarget>=0 ? S.AwayTarget : S.Slots[Job.Partner]) ||
             (S.Index==ScissorsIndex && S.Phase==3 && To==S.Slots[Wing]));
        const bool ScoringPass = Pass.OpenPoints>0 || Pass.OpenEV>0 || Pass.KickEV>0;
        if ((EarlyEntry || Scripted || Pass.Mandatory || Pass.Cut || ScoringPass) &&
            M.IsTeammate(I,To) && M.CanReceive(To) && M.A[To].Free() &&
            Pass.Open && Pass.ExchangeLane && !Pass.Unsafe && Pass.Value > 0 &&
            Pass.Risk <= M.T.Pass.MaxRisk && !Pass.Lob && M.InFrontcourt(Pass.End) &&
            (M.Passer != To || R.P.Caught >= M.T.Pass.ReturnLockS ||
                (PromptFeed && (EarlyEntry || Scripted) && Pass.Read.Risk==0)) &&
            Gap(Pass.End,R.Hoop) <= Gap(R.P.P,R.Hoop) + M.T.Pass.AheadM &&
            Gap(M.A[To].P,M.A[ClosestRival(M,I,M.A[To].P)].P) >= ShotOpenness::WideOpenM &&
            !ScreenInProgress(M.A[To],G.Plans[To]) && !WaitForSeal(M,I,To))
        {
            N.Edge = AimKick(R,To);
            CommitKick(G,I,N.Edge);
            N.FollowFake = false;
            N.EscapeUntil = 0;
            // A lead can spot the planned receiver during formation or
            // while waiting to feed. Only the real catch starts the cut.
            if (EarlyEntry)
            {
                S.EarlyReceiver=To;
                if (S.Phase==0) Advance(G,M);
            }
            else if (!Scripted) End(G,FSetCall::OpenLook);
            return true;
        }
        // A wing relay can leave during formation even if it creates no
        // immediate shot. Post entries and handoffs still need their spots.
        if (PromptFeed && Beat.Trigger==Form && Role==Lead && Entry.Move==Feed &&
            Entry.Partner!=Nobody && Sets[S.Index].Beats[1].Jobs[Entry.Partner].Move==Space)
        {
            const int WingPlayer=S.Slots[Entry.Partner];
            if (!ScreenInProgress(M.A[WingPlayer],G.Plans[WingPlayer]) &&
                CleanSetPass(M,R.DeliveryTo(WingPlayer)))
            {
                N.Edge=AimKick(R,WingPlayer);
                N.Edge.Pass=true;
                S.EarlyReceiver=WingPlayer;
                Advance(G,M); // The cut still starts on the catch.
                return true;
            }
        }
    }
    if (Has && Beat.Trigger == Form && !S.Manual && PassAheadUnderPressure(R, N.Edge))
    {
        End(G,FSetCall::Advance);
        return true;
    }
    if (Beat.Trigger==Contact && Job.Move!=Pick)
    {
        for (const auto& Task:Beat.Jobs)
            if (Task.Move==Pick && Task.Partner==Role)
            {
                // Sell the opposite direction before sprinting off the plant.
                const V2 In=Unit(R.Hoop-R.P.P);
                const V2 Show=At(M,S,Beat.Jobs[Role].Spot);
                const V2 SellSide=Across(In);
                N.Target=Age<ScreenUse::PlantS ?
                    M.Bound(R.P.P-SellSide*FMath::Sign((Show-R.P.P)|SellSide)*ScreenUse::ShowM) : R.P.P;
                // After a perimeter pass, take a lateral dribble toward the
                // approaching pick. A handoff already puts the pair together.
                if (Has && Job.Move==Use && S.Phase>0 && S.Planted<0 &&
                    Age>=ScreenUse::PlantS && Age<FlashS &&
                    Sets[S.Index].Beats[S.Phase-1].Jobs[Job.Partner].Move==Feed)
                {
                    const V2 Normal = Unit(M.A[M.NearestOpponent(I)].P-R.P.P);
                    const V2 Turn = Across(Normal);
                    const double Sign = ((Show-R.P.P)|Turn)<0 ? -1. : 1.;
                    N.Target=M.Bound(R.P.P+Turn*Sign*ClearStepM-Normal*M.T.Decision.ArrivalM);
                    N.Run=N.Urgent=true;
                }
                // Narrow the run-up before the plant, staying on the
                // near side of the mark until the shoulder route takes over.
                if ((S.Index==BackLeadIndex || S.Index==BackWingIndex) && !S.Manual &&
                    S.Planted<0 && !Has && Age>=ScreenUse::PlantS)
                {
                    // A cutter stranded beyond shooting range can meet a sagging
                    // guard. Preserve space for the pick and stop outside the arc.
                    const int D=M.TeamOf(R.P.Mark)==1-M.Team ? R.P.Mark : M.NearestOpponent(I);
                    const V2 To=M.A[D].P-R.P.P;
                    const double Range=Gap(R.P.P,R.Hoop);
                    if ((To|In)>0 && Range>M.T.Shot.OrdinaryThreeMaxM+M.T.Gap && To.Size()>M.T.Pass.OpenM)
                    {
                        const double Pad=M.T.Gap+ScreenUse::HipGapM;
                        const double Run=FMath::Min(To.Size()-Pad,Range-M.ThreeLine()-ScreenUse::ShowM);
                        N.Target=M.Bound(R.P.P+Unit(To)*FMath::Max(0.,Run));
                        N.Run=N.Urgent=true;
                    }
                }
                else if (S.Index==AwayIndex && !S.Manual && S.Planted<0 && Age>=ScreenUse::PlantS)
                {
                    // Meet at the weak elbow instead of chasing a moving mark.
                    N.Target=At(M,S,{5.3,-4.6});
                    N.Run=N.Urgent=true;
                }
                else if (S.Index==SplitIndex && S.Planted<0 && Age>=ScreenUse::PlantS)
                {
                    N.Target=At(M,S,{6.1,4.1});
                    N.Run=N.Urgent=true;
                }
                else if (Sets[S.Index].ScreenAway && S.Planted<0 && Age>=ScreenUse::PlantS)
                {
                    N.Target=Show;
                    const auto& Setter=M.A[S.Slots[Lead]];
                    if (Setter.Route==ERoute::Approach && Gap(Setter.P,R.P.P)<M.T.Partner.SpaceM)
                    {
                        // Meet the pick. Stay on this side until the plant,
                        // then cut before the original guard recovers.
                        const V2 Mark=M.A[M.NearestOpponent(I)].P;
                        const double Pad=M.T.Gap+ScreenUse::HipGapM;
                        if (Gap(R.P.P,Mark)>Pad)
                            N.Target=M.Bound(Mark-Unit(Mark-R.P.P)*Pad);
                    }
                }
                return true;
            }
    }
    if (!Has && Body.Route == ERoute::Set && Job.Move == Pick)
    {
        Body.RouteTime = Body.Velocity.Size()<=M.T.PlantSpeed ? M.T.Partner.ScreenHoldS :
            M.T.Partner.ScreenHoldS+M.T.Partner.SetFeetS;
        N.Target = Body.P;
        return true;
    }
    if (Job.Move == Pick && !Has)
    {
        const int Cutter = S.Slots[Job.Partner];
        const int Guard = M.TeamOf(M.A[Cutter].Mark)==1-M.Team ? M.A[Cutter].Mark :
            ClosestRival(M,Cutter,M.A[Cutter].P);
        const bool OnBall = Cutter == M.Owner;
        V2 Hip;
        if (OnBall)
        {
            // Pin the near hip after a handoff. After a pass, screen
            // toward the next slot. Chasing a dropping guard splits the pair.
            const V2 Ball = M.A[Cutter].P;
            const V2 In = Unit(R.Hoop-Ball);
            const V2 Side = Across(In);
            const bool Handoff = S.Phase>0 && Sets[S.Index].Beats[S.Phase-1].Jobs[Role].Move==HandOffPass;
            const V2 Aim = Handoff ? Body.P : At(M,S,Beat.Jobs[Job.Partner].Spot);
            const double Sign = ((Aim-Ball)|Side)<0 ? -1. : 1.;
            Hip = M.Bound(Ball+In*M.T.Gap*.5+Side*Sign*(Handoff ? ClearStepM : M.T.Gap));
        }
        else if (S.Index==AwayIndex && !S.Manual)
        {
            Hip=At(M,S,{5.3,-3.1});
        }
        else if (S.Index==SplitIndex)
        {
            // Split at the high slot. Don't chase the wing's moving guard
            // into the low block and obstruct the post's passing angle.
            Hip=At(M,S,{6.1,2.6});
        }
        else
        {
            // Lead the chaser by the time it takes to set the feet. Pin
            // the chase lane instead of stopping on the first nearby hip.
            const auto &Q=M.A[Guard];
            const V2 Inside=Unit(R.Hoop-Q.P);
            const V2 Lead=(Q.Velocity*ScreenUse::PlantS).GetClampedToMaxSize(.45);
            const V2 Chase=Unit(Q.P-M.A[Cutter].P);
            const V2 Axis=(Chase|Inside)>0 ? Unit(Inside*2.+Chase) : Inside;
            Hip=M.Bound(Q.P+Lead+Axis*M.T.Gap);
        }
        if (Gap(Body.P,Hip) <= M.T.Decision.ArrivalM ||
            (!OnBall && Gap(Body.P,Hip)<=M.T.Gap &&
             Gap(Body.P,M.A[Guard].P)>=M.T.Body &&
             Gap(Body.P,M.A[Guard].P)<=M.T.Gap+M.T.Decision.ArrivalM))
        {
            if (OnBall)
            {
                // As in PlayScreen, credit the approach against the cooldown.
                const auto &B = M.T.Partner;
                const float Travel = FMath::Max(0.f,Age-1.f/M.T.Decision.Hz);
                G.ScreenWait[M.Team] = FMath::Max(B.SetFeetS+B.ScreenHoldS,B.ScreenCooldownS-Travel);
            }
            Body.Route = ERoute::Set;
            ++G.Audit.Trio.Screens;
            if (G.Harness) COURT_REPORT(TEXT("TRIO PICK id=%d live=%.3f actor=%d"), M.Id,M.Live,I);
        }
        if (Body.Route != ERoute::Set) Body.Route = ERoute::Approach;
        Body.RouteTime = Body.Route==ERoute::Set ? M.T.Partner.SetFeetS+M.T.Partner.ScreenHoldS :
            FMath::Max(M.T.Partner.SetFeetS,Beat.LimitS-Age);
        N.Run = N.Urgent = Body.Route != ERoute::Set;
        N.Target = Body.Destination = N.Run ? M.Bound(Hip) : Body.P;
        return true;
    }
    // Keep the pin through the trailing defender's next stride. A switch
    // or a called slip frees the setter immediately.
    if (!Has && Body.Route==ERoute::Set && Beat.Trigger==Catch &&
        S.AwayTarget!=I && Age<ScreenUse::ChaseS)
    {
        const auto &Pick=G.Audit.Picks[I];
        if (Pick.Active(G.Id) && Pick.Passed>=0 && Pick.User!=Pick.Ball &&
            !Pick.Switched && Pick.Result<0 && M.A[Pick.Guard].Mark==Pick.User)
        {
            N.Target=Body.P;
            Body.RouteTime=M.T.Partner.ScreenHoldS;
            return true;
        }
    }
    Body.Route = Job.Move == Cut || Job.Move == Use ? ERoute::Backdoor : ERoute::Space;
    Body.RouteTime = FMath::Max(0.f,Beat.LimitS-Age);
    // Back and Away both feed a cutter immediately after the pick. Keep
    // a switched screener's slip and a clean lane to the basket intact.
    const int FromRole=BallRole(Beat);
    const bool ScreenFeed=!S.Manual && Beat.Trigger==Catch && FromRole>=0 &&
        Beat.Jobs[FromRole].Partner!=Nobody &&
        Beat.Jobs[Beat.Jobs[FromRole].Partner].Move==Use;
    const int Shooter=ScreenFeed ? S.Slots[Beat.Jobs[FromRole].Partner] : -1;
    const bool Back=ScreenFeed && (S.Index==BackLeadIndex || S.Index==BackWingIndex);
    const bool ShootingCut=ScreenFeed && (!Back || S.Break==FSetCall::PopOut) && (S.AwayTarget<0 || S.AwayTarget==Shooter) &&
        M.Data[Shooter].ArcShot()>=M.T.Defense.ShooterRange;
    if (ShootingCut && Shooter==I && !Has && !M.Breakaway(I))
    {
        // Round the near shoulder into a pull-up, or flare away from help.
        // Price real spacing at each spot; the screen grants no accuracy bonus.
        const V2 Out=Unit(R.P.P-R.Hoop);
        const V2 Side=Across(Out);
        double Best=-UE_BIG_NUMBER;
        for (double Lateral:{-2.,0.,2.})
        for (double Radius:{5.,double(M.ThreeLine())+.25})
        {
            const V2 Spot=M.Bound(R.Hoop+Unit(Out*Radius+Side*Lateral)*Radius);
            double Space=3.5;
            for (int D:M.RivalOrder(I))
            {
                const auto &Q=M.A[D];
                if (Q.Down) continue;
                const V2 Closing=Q.P+(Q.Velocity*.32).GetClampedToMaxSize(1.4);
                Space=FMath::Min(Space,FMath::Min(Gap(Spot,Q.P),Gap(Spot,Closing)));
            }
            const double Value=Space-.26*Gap(Spot,R.P.P)-
                .12*Gap(Spot,M.A[M.Owner].P)+.25*(Radius>M.ThreeLine());
            if (Value>Best) { Best=Value; N.Target=Spot; }
        }
        Body.Destination=N.Target;
        N.Run=N.Urgent=true;
        return true;
    }
    // Show a target on the near side of the rim. If help takes
    // that path, curl into the vacant short corner instead of running
    // into the second defender and waiting under the basket.
    if (ScreenFeed && (S.Index==BackLeadIndex || S.Index==BackWingIndex || Sets[S.Index].ScreenAway) &&
        I==Shooter && !Has && !ShootingCut && Age<ShowS &&
        (S.AwayTarget<0 || (S.AwayTarget==I && S.Break==FSetCall::Curl)))
    {
        const V2 Ball=M.A[M.Owner].P;
        double Best=-UE_BIG_NUMBER;
        for (double Side:{-3.,-1.2,1.2,3.})
        {
            const V2 Spot=At(M,S,{FMath::Abs(Side)>2. ? 2.4 : 1.1,Side});
            if (Back && Ball.Y*Spot.Y<0) continue;
            double Space=3.5, Lane=M.T.Pass.OpenM;
            for (int D:M.RivalOrder(I))
            {
                const auto& Q=M.A[D];
                if (Q.Down) continue;
                const V2 Closing=Q.P+(Q.Velocity*.32).GetClampedToMaxSize(1.4);
                Space=FMath::Min(Space,Gap(Spot,Closing));
                Lane=FMath::Min(Lane,LineGap(Closing,Ball,Spot));
            }
            const double Value=Space+.6*Lane-.32*Gap(Spot,R.P.P)-.18*Gap(Spot,Ball)-.35*Gap(Spot,R.Hoop);
            if (Value>Best) { Best=Value; N.Target=Spot; }
        }
        Body.Destination=N.Target;
        N.Run=N.Urgent=true;
        return true;
    }
    // Clear the opposite wing while the cutter shows on the ball side.
    if (Back && !Has && I==S.Slots[Post] && S.AwayTarget==Shooter)
    {
        N.Target=Body.Destination=At(M,S,{5.1,M.A[M.Owner].P.Y*S.Mirror<0 ? 4.7 : -4.7});
        N.Run=N.Urgent=true;
        return true;
    }
    if (Back && S.Break==FSetCall::SlipInside && I==S.AwayTarget &&
        !Has && M.TeamOf(R.P.Mark)==1-M.Team)
    {
        const auto &Mark=M.A[R.P.Mark];
        const V2 ToBall=Unit(M.A[M.Owner].P-Mark.P);
        const bool Pin=BackPin(M,I);
        const bool Held=Pin && Gap(R.P.P,R.Hoop)<4.5 && Gap(R.P.P,Mark.P)<M.T.Gap+.75 &&
            (Unit(R.P.P-Mark.P)|ToBall)>.35 && R.P.Velocity.Size()<2.;
        Body.Route=Held ? ERoute::PostSeal : Pin ? ERoute::Space : ERoute::Roll;
        N.Target=Body.Destination=Held ? R.P.P : Pin ? M.Bound(Mark.P+ToBall*M.T.Gap) :
            At(M,S,{1.4,M.A[M.Owner].P.Y*S.Mirror<0 ? -1.2 : 1.2});
        N.Run=N.Urgent=!Held;
        return true;
    }
    if (S.AwayTarget>=0 && Beat.Trigger==Catch && !Has)
    {
        const bool Inside=I==S.AwayTarget && S.Break!=FSetCall::PopOut;
        Body.Route=Inside ? ERoute::Backdoor : ERoute::Space;
        // Flare through the screen to the open elbow, never turn
        // straight back toward the pick just crossed.
        const auto& SpotOnPop=Sets[S.Index].FlareSpot;
        const FSpot Flare=SpotOnPop.Depth>0 ? SpotOnPop : FSpot{Pop.Spot.Depth,-Pop.Spot.Side};
        const auto CutSpot=ScreenFeed ? Beat.Jobs[Beat.Jobs[FromRole].Partner].Spot : Beat.Jobs[Post].Spot;
        N.Target=Body.Destination=S.Index==SplitIndex ?
            At(M,S,Inside ? (Role==Lead ? Left.Spot : Right.Spot) :
                Role==Lead ? Corner.Spot : HighWing.Spot) :
            Inside ? At(M,S,CutSpot) :
            At(M,S,!Sets[S.Index].ScreenAway ? Corner.Spot :
                Role==Post && I==S.AwayTarget ? Flare :
                Role==Post || S.Break==FSetCall::PopOut ? Pop.Spot : Beat.Jobs[Lead].Spot);
        // When the curl is covered, come back to the ball-side elbow
        // instead of waiting under the rim for a cross-court feed.
        if (Inside && !S.Manual && Beat.Read==Slip && Age>=ShowS)
        {
            const double Side = M.A[M.Owner].P.Y*S.Mirror < 0 ? -1. : 1.;
            N.Target=Body.Destination=At(M,S,{ShowDepthM,Side*ShowSideM});
        }
        // A finishing big rounds the flare across the lane. Start shedding
        // the retreating component a braking beat before crossing the rim
        // line so the catch can carry down the outside shoulder.
        if (S.Index==AwayIndex && Role==Post && S.PopCatch(M.Id,I) && R.D.InsideShot()>=R.D.ArcShot())
        {
            const double BrakeS=FMath::Abs(Body.Velocity.X)/M.Braking(I);
            const double AcrossAtPlant=(Body.P.Y+Body.Velocity.Y*BrakeS)*S.Mirror;
            if (AcrossAtPlant>=0 && (Body.P.X-R.Hoop.X)*Body.Velocity.X>=0)
                N.Target.X=Body.Destination.X=Body.P.X;
        }
        N.Run=N.Urgent=true;
        return true;
    }
    if (Has && Beat.Trigger==Timed && S.Phase>0 && !S.Manual &&
        Sets[S.Index].Beats[S.Phase-1].Trigger==Catch &&
        Sets[S.Index].Beats[S.Phase-1].Jobs[Role].Move==Use &&
        R.D.ArcShot()>=M.T.Defense.ShooterRange)
    {
        const auto Shot=R.CatchJumper();
        if (Shot.Finish==EFinish::Jumper && !Shot.Contested && !Shot.Risk && !Shot.Hopeless &&
            Shot.EV>0 && (Shot.OpenThree || Shot.EV>=Shot.Floor))
        {
            N.Edge=Shot.Cmd;
            N.Hold=Shot.Hold;
            End(G,FSetCall::OpenLook);
            return true;
        }
        return false;
    }
    if (Has && I==S.AwayTarget && Beat.Trigger==Timed)
        return Gap(R.P.P,R.Hoop)>M.DunkLimits.RimAttackM && DriveToRim(R,N,M.T.DriveSpeed);
    if (Job.Move == Drive)
        return Has && Gap(R.P.P,R.Hoop) > M.DunkLimits.RimAttackM && DriveToRim(R,N,M.T.DriveSpeed);
    if ((Job.Move == Feed || Job.Move == HandOffPass) && !Has) return false;
    if (Has && (Job.Move == Feed || Job.Move == HandOffPass))
    {
        int To = S.AwayTarget>=0 ? S.AwayTarget : S.Slots[Job.Partner];
        const auto Route = Beat.Jobs[Job.Partner].Move;
        if (Back && S.Break==FSetCall::SlipInside &&
            ((BackPin(M,To) && M.A[To].Route!=ERoute::PostSeal && !M.Open(To)) ||
             WaitForSeal(M,I,To) || WaitForSeal(G,I,To)))
        {
            N.Target=R.P.P;
            N.FeedFacing=Unit(M.A[To].P-R.P.P);
            return true;
        }
        const bool InsideRead=ScreenFeed && RimFinisher(M,To) && M.MayDunk(To) &&
            (S.AwayTarget!=To || S.Break!=FSetCall::PopOut);
        if (Job.Move == Feed && (Age >= Beat.MinS || InsideRead) && (Route == Cut || Route == Use) &&
            (M.A[To].Velocity | (R.Hoop-M.A[To].P)) > 0 &&
            M.AlleyOopTarget(I,Unit(M.A[To].P-R.P.P)) == To)
        {
            const float Lob = OopValue(R,G.Audit,To);
            if (Lob > 0 && Lob > R.BestShot().Utility)
            {
                N.Edge = AimKick(R,To,true);
                N.Edge.Pass = true;
                return true;
            }
        }
        auto FeedRead = R.DeliveryTo(To);
        const bool Cross=!S.Manual && S.Index==ScissorsIndex && S.Phase==3;
        if (Cross)
        {
            // Compare both cuts on the same read, before the lead's window closes.
            const int Other=S.Slots[Wing];
            const auto Alt=R.DeliveryTo(Other);
            const auto Viable=[&](int J,const FDelivery& Pass) {
                if (PromptFeed && CleanSetPass(M,Pass)) return true;
                return Pass.ExchangeLane && !Pass.Unsafe && M.CanReceive(J) &&
                    M.InFrontcourt(Pass.End) && (M.Passer!=J || R.P.Caught>=M.T.Pass.ReturnLockS) &&
                    (Pass.Open || Pass.Cut || Pass.Value>=0);
            };
            if (Viable(Other,Alt) && (!Viable(To,FeedRead) ||
                (Alt.Open!=FeedRead.Open ? Alt.Open : Alt.Value>FeedRead.Value)))
            {
                To=Other;
                FeedRead=Alt;
            }
        }
        if (G.Harness && S.Forced>=0 && S.AwayTarget>=0)
            COURT_REPORT(TEXT("AI AWAY_FEED live=%.3f to=%d lane=%d risk=%.3f value=%.2f end=%.2f,%.2f denied=%d"),
                G.Live,To,int(FeedRead.LiveLane),FeedRead.Risk,FeedRead.Value,FeedRead.End.X,FeedRead.End.Y,
                int(!FeedRead.ExchangeLane));
        const bool Close = Job.Move != HandOffPass || Gap(R.P.P,M.A[To].P) <= ExchangeM;
        // A handoff or a V-cut creates a passing window even when the
        // receiver isn't an immediate scorer. Use the same reach, sweep
        // and catch checks as a live help kick.
        const V2 EndPoint=M.Lead(M.A[To]);
        // Give the high post one flash to get inside the arc before
        // abandoning an elbow entry. Pressure and late clocks take priority.
        if (!S.Manual && Route==Seal && !FeedRead.Mandatory &&
            M.BeyondThree(Gap(EndPoint,R.Hoop),EndPoint.Y) && Age<ShowS &&
            Deadline(M)>7.f && !Crowded(M,I,M.T.Pass.PressureM))
        {
            N.Target=R.P.P;
            N.FeedFacing=Unit(EndPoint-R.P.P);
            return true;
        }
        // The wing entry and the reversal in a back screen are relays.
        // Their receiver can be a big without being the intended shooter.
        const bool Swing=Job.Move==Feed && Route==Space;
        const bool BackRelay=PromptFeed && Swing && (S.Index==BackLeadIndex || S.Index==BackWingIndex);
        // Release the automatic set if the post target has drifted outside.
        if (!S.Manual && Job.Move==Feed && InsideFirst(M,To) &&
            M.BeyondThree(Gap(EndPoint,R.Hoop),EndPoint.Y) &&
            !FeedRead.Mandatory && !Crowded(M,I,M.T.Pass.PressureM) &&
            (Deadline(M)<7.f || (!BackRelay && Route!=Use && Route!=Cut && M.Data[To].Handle<60)))
        {
            End(G,FSetCall::Denied);
            // A denied elbow entry can become a ball screen. The receiver
            // still has to reach a guarded shoulder and stop before contact.
            if (Route==Seal && !G.HumanControlled(To) &&
                !G.HumanControlled(I) && M.A[To].Free() && !G.ScreenWait[M.Team] &&
                Gap(M.A[To].P,R.P.P)<=ScreenUse::NearM && !M.Breakaway(I) &&
                Deadline(M)>M.T.Shot.BestLookByS && ScreenUse::HasChaser(M,To))
            {
                auto& Big=G.A[To];
                Big.Route=ERoute::Approach;
                Big.RouteTime=M.T.Partner.ApproachS;
                Big.Destination=G.Plans[To].Target=Big.P;
                N.Target=R.P.P;
                return true;
            }
            return false;
        }
        const bool Showing = OpenOutlet(M,To) || Job.Move==HandOffPass ||
            ((Route==Use || Route==Cut) && (M.A[To].Velocity | (R.Hoop-M.A[To].P))>0);
        // Only a clean called exchange can skip the beat delay and
        // return lock. Under pressure keep the normal delivery rules.
        const bool Ready=PromptFeed && CleanSetPass(M,FeedRead);
        const bool SetupPass = Ready || (FeedRead.ExchangeLane && !FeedRead.Unsafe &&
            M.InFrontcourt(EndPoint) && (M.Passer!=To || R.P.Caught>=M.T.Pass.ReturnLockS));
        const bool QuickExchange = Route!=Use && Showing && !FeedRead.Unsafe &&
            (Route!=Cut || FeedRead.ExchangeLane);
        // Read the back cut as the runner clears the shoulder.
        const bool BackCut=Back && S.Screens>0 &&
            (FeedRead.Open || FeedRead.Cut || FeedRead.Read.OpenAtCatch || FeedRead.Value>=0);
        const bool EarlyFeed=(ShootingCut || BackCut || (Cross && FeedRead.Open && !FeedRead.Risk)) && SetupPass && M.A[To].Free() &&
            Gap(EndPoint,R.Hoop)<=M.T.Shot.OrdinaryThreeMaxM;
        // A screened receiver only has a short window. Strong passers can
        // spend some of the forecast's uncertainty buffer, never hand contact.
        bool ThreadPass = false;
        if (ScreenFeed && Sets[S.Index].ScreenAway && !S.Manual && S.Screens > 0 &&
            FeedRead.LiveLane && !FeedRead.Unsafe && FeedRead.Read.OpenAtCatch &&
            M.InFrontcourt(EndPoint) && (M.Passer != To || R.P.Caught >= M.T.Pass.ReturnLockS))
        {
            const auto& Skills = M.Data[I].Ratings();
            const int Precision = FMath::Min(Skills.Accuracy, Skills.Vision);
            const float Extra = FMath::Clamp((Precision - 70) * .012f, 0.f, .30f);
            ThreadPass = Extra > 0 && FeedRead.Read.Risk > M.T.Pass.MaxRisk &&
                FeedRead.Read.Risk <= M.T.Pass.MaxRisk + Extra;
        }
        const bool Deliver = Swing ? SetupPass : (FeedRead.Value>=0 || QuickExchange || EarlyFeed || ThreadPass);
        const bool EarlyCross=S.HighEntry && S.Phase==3 && Age<.62f;
        const bool OnBeat=(Age>=Beat.MinS || EarlyFeed) && Deliver && (!Back || SetupPass) &&
            (!EarlyCross || (SetupPass && !FeedRead.Risk));
        if (Close && M.CanReceive(To) && FeedRead.LiveLane && (Ready || OnBeat))
        {
            N.Edge = AimKick(R,To);
            N.Edge.Pass = true;
            N.Edge.Move = Unit(EndPoint-R.P.P);
            return true;
        }
        if (Age >= Beat.MinS+FlashS && (Beat.Read == FindCutter || (Beat.Read == Slip && M.Audit.Help.Switched)))
        {
            const auto Alt = R.Delivery();
            if (Alt.Receiver != To && Alt.Open && !Alt.Risk && Alt.Value >= 0 && Alt.ExchangeLane)
            {
                N.Edge = AimKick(R,Alt.Receiver);
                N.Edge.Pass = true;
                End(G,FSetCall::Advance);
                return true;
            }
        }
        // One flash and one perception cycle to see it. If neither the
        // receiver nor the ball is making progress, free the handler for
        // a normal attack on this read. Never cancel a throw or a live cut.
        if (!S.Manual && !Body.Throw.Left && !Body.Committed &&
            Body.Stationary >= M.T.Decision.MinHoldS &&
            Age >= Beat.MinS + FlashS + M.T.Decision.PerceptionS &&
            (Route == Space || Route == Seal) &&
            (Gap(R.P.P,M.A[To].P) <= ExchangeM || M.A[To].Velocity.Size() < M.T.DriveSpeed))
        {
            End(G,FSetCall::Denied);
            return false;
        }
        // Turn with the screened cutter or pop while moving. Facing the
        // observed receiver saves a late pivot without bypassing the sweep.
        if (Swing || Job.Move==HandOffPass || Route==Use || Cross)
            N.FeedFacing = Unit(PassBoundary::Target(M,M.A[To].P)-R.P.P);
        N.Target = R.P.P;
        // Keep the passing angle as the cutter turns the corner.
        if (Back)
            Drift({2.8,R.P.P.Y*S.Mirror<0 ? -5.3 : 5.3});
        else if (InsideRead && !M.InsideDunkArc(R.P.P))
            Drift({4.4,R.P.P.Y*S.Mirror<0 ? -2.6 : 2.6});
        else if (Job.Spot.Depth>0 && Gap(R.P.P,At(M,S,Job.Spot))>M.T.Decision.ArrivalM)
            Drift(Job.Spot);
        else if (Swing || Job.Move == HandOffPass)
        {
            // Slide along the arc toward the receiver without retreating
            // over half court or charging through the point defender.
            if (Age>=Beat.MinS && Age<Beat.MinS+FlashS && Gap(R.P.P,M.A[To].P)>ExchangeM)
                N.Target=M.Bound(R.P.P+V2(0,FMath::Sign(M.A[To].P.Y-R.P.P.Y)*ClearStepM));
        }
        else if (Age>=Beat.MinS && (!FeedRead.LiveLane || (Route==Cut && !FeedRead.ExchangeLane)))
        {
            const auto &Q=M.A[ClosestRival(M,I,R.P.P)];
            const V2 Line=Unit(EndPoint-R.P.P);
            const V2 Step=Across(Line)*(((Q.P-R.P.P)^Line)>0 ? ClearStepM : -ClearStepM);
            N.Target=M.Bound(R.P.P+Step);
        }
    }
    else if (Job.Move == Hold)
    {
        N.Target=R.P.P;
        if (Has && !S.Manual && Beat.Trigger==Contact)
            for (const auto& Task:Beat.Jobs)
            {
                if (Task.Move!=Pick || Task.Partner==Role) continue;
                const int Cutter=S.Slots[Task.Partner];
                const bool Inside=RimFinisher(M,Cutter) && M.Data[Cutter].ArcShot()<M.T.Defense.ShooterRange;
                if (Inside || M.Data[Cutter].ArcShot()>=M.T.Defense.ShooterRange)
                    N.FeedFacing=Unit(PassBoundary::Target(M,M.A[Cutter].P)-R.P.P);
                // Both players must be inside the arc for a lob. Get to
                // the near elbow while the pick is forming, clear of the cut.
                if (Inside && M.MayDunk(Cutter))
                {
                    Drift({4.4,M.A[Cutter].P.Y*S.Mirror<0 ? 2.6 : -2.6});
                    return true;
                }
            }
        // Start the angle while the post sets up. The weak wing is
        // opposite the initial entry in Back 1 and the high post in Back 2.
        if (Has && !S.Manual && Beat.Trigger==Contact && (S.Index==BackLeadIndex || S.Index==BackWingIndex))
        {
            Drift({3.9,S.Index==BackLeadIndex ? -5.3 : 5.3});
            return true;
        }
        if (Has && Job.Spot.Depth>0)
        {
            const auto &Play=Sets[S.Index];
            const bool Lift=Play.LiftS>0 && Age>=Play.LiftS;
            if ((Lift || S.Planted>=0) && S.Phase+1<Play.Count && Play.Beats[S.Phase+1].Jobs[Role].Move==Feed)
            {
                const auto Outlet=Play.Beats[S.Phase+1].Jobs[Role].Spot;
                const auto& Setter=G.A[S.Slots[Lead]];
                const bool Bend=Lift && (Setter.Route==ERoute::Set || S.Planted>=0);
                const FSpot Waypoint=Play.LiftSpot.Depth>0 ? Play.LiftSpot : Outlet;
                const bool AcrossSlot=Lift && Play.TurnWidthM>0 && Body.P.Y*S.Mirror<=-Play.TurnWidthM;
                Drift(AcrossSlot ? Outlet : FSpot{Bend ? Waypoint.Depth : Job.Spot.Depth,Waypoint.Side});
            }
            else Drift(Job.Spot);
        }
    }
    else
    {
        N.Target = At(M,S,Job.Spot);
        // On a late elbow entry the high cutter can arrive at the
        // crossing before the low cutter clears. Round the outside hip.
        if (!S.Manual && S.Index==ScissorsIndex && S.Phase==2 && Role==Lead)
        {
            const V2 Low=M.A[S.Slots[Wing]].P;
            const V2 Out=-Unit(R.Hoop);
            if (Gap(Low,Body.P)<2.8 && ((Low-Body.P)|Unit(N.Target-Body.P))>0 &&
                ((Body.P-Low)|Out)<1.15)
                N.Target=M.Bound(N.Target+Out*1.45);
        }
        // The third runner knows the next exchange. Do not sell the cut
        // so far that braking and coming back would miss the handoff or
        // leave the cutter waiting on a cross-lane screen.
        if (!S.Manual && Role==Post && S.Phase==2 &&
            (S.Index==WeaveIndex || S.Index==BackWingIndex))
        {
            const bool Handoff=S.Index==WeaveIndex;
            const V2 Meet=Handoff ? At(M,S,Sets[S.Index].Beats[3].Jobs[Post].Spot)
                                 : At(M,S,{High.Spot.Depth,Side.Spot.Side-ClearStepM});
            const V2 Out=Unit(N.Target-Meet);
            const double Away=FMath::Max(0.,Body.Velocity|Out);
            const double Window=FMath::Max(0.f,Beat.MinS-Age)+
                (Handoff ? Sets[S.Index].Beats[3].MinS : Gap(M.A[S.Slots[Wing]].P,M.A[S.Slots[Lead]].P)/M.T.PassSpeed);
            const double Return=AdvanceM(M,I,0.,M.Speed(I),FMath::Max(0.,Window-M.StopTime(I,Away)),false);
            const double Room=FMath::Max(0.,Return-M.StopDistance(I,Away));
            N.Target=Meet+(N.Target-Meet).GetClampedToMaxSize(Room);
        }

        // In the passing weave, lift the next receiver toward the second
        // pick while the first is being used. Avoid a trip back to the corner.
        if (!S.Manual && Role==Post && Beat.Trigger==Contact && Beat.Read==Turn &&
            S.Phase==2 && Sets[S.Index].Beats[3].Jobs[Wing].Move==Feed)
            N.Target=At(M,S,{6.5,-2.4});
        const int From=BallRole(Beat);
        if (!Has && From>=0 && Beat.Jobs[From].Partner==Role && Beat.Jobs[From].Move==Feed &&
            Age>=FlashS && (Job.Move==Space || Job.Move==Seal))
        {
            // Present a moving target back toward the ball when denied.
            const V2 Ball=M.A[M.Owner].P;
            if (Job.Move==Space)
            {
                // Lift above the denial instead of sliding up the same line.
                const V2 High=At(M,S,{WingLift.Spot.Depth,Role==Lead ? -ShowSideM : HighWing.Spot.Side});
                N.Target=Age<ShowS ? M.Bound(High+Unit(Ball-High)*FlashM) :
                    M.Bound(Ball+Unit(High-Ball)*ExchangeM);
                N.Urgent=true;
            }
            else
            {
                // A high post must leave the guard a passing lane. Only
                // flash through space that is actually available.
                const double Room = FMath::Max(0.,Gap(Ball,N.Target)-ExchangeM);
                N.Target=M.Bound(N.Target+Unit(Ball-N.Target)*FMath::Min(Room,double(FlashM)));
            }
            N.Run=true;
        }
        if (!Has && From>=0 && Beat.Jobs[From].Partner==Role &&
            Age>=(Beat.Jobs[From].Move==HandOffPass ? FlashS : ShowS))
        {
            // If the through cut is covered, curl back to the ball-side
            // elbow. On a handoff come to the handler's outside shoulder
            // instead of waiting at an exchange spot she cannot reach.
            const V2 Ball=M.A[M.Owner].P;
            if (Job.Move==Use || Job.Move==Cut)
            {
                const double SideSign = Ball.Y*S.Mirror < 0 ? -1. : 1.;
                // After a back screen, show wide of the help defender.
                const double Width = Job.Move==Use && Beat.Read==Slip ? HighWing.Spot.Side : ShowSideM;
                N.Target=Beat.Jobs[From].Move==HandOffPass ?
                    M.Bound(Ball + V2(0,FMath::Sign(Job.Spot.Side)*S.Mirror*ClearStepM)) :
                    At(M,S,{ShowDepthM,SideSign*Width});
                N.Run=N.Urgent=true;
            }
        }
        if (Has && Job.Move==Use && Beat.Trigger==Contact &&
            (S.Planted<0 || M.Live-S.Planted<M.T.Partner.SetFeetS))
            N.Target=R.P.P;
        if (Job.Move == Use && Beat.Read == Fade && ReadScreen(M,S.Slots[Job.Partner]).Attached())
            N.Target = At(M,S,Corner.Spot);
        if (Has && Job.Move == Seal) N.Edge.Post = true;
        if (!Has && Beat.Trigger == Form) N.Run = true;
        if (!Has && (Job.Move == Cut || Job.Move == Use)) N.Run = N.Urgent = true;
    }
    // Let the teammate finish the route. Returning false here used to
    // start a freelance crossover while the opening pass was still forming.
    if (Has && Gap(N.Target,R.P.P) > M.T.Decision.ArrivalM && BlockedDrive(R,N.Target))
        N.Target=R.P.P;
    Body.Destination = N.Target;
    return true;
}
}
