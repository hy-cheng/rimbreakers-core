#pragma once
#include "SetBook.h"
#include "SetPlay.h"
#include "AITendencies.h"
#include "DribbleRead.h"
#include "AIAdvantage.h"
#include "AIScreens.h"
#include "Scouting.h"

namespace HoopsAI::Book
{
// Aim for four called openings in five genuine opportunities, without
// a repeating pattern or draws from the game's shot and contact stream.
inline bool CallThisTrip(const FMatch& G,int& Balance)
{
    const float Chance=FMath::Clamp(.8f+.05f*Balance,0.f,1.f);
    FRandomStream Draw(HashCombineFast(uint32(G.Id)*0x9e3779b9u,uint32(G.Audit.Seed)));
    const bool Call=Draw.FRand()<Chance;
    Balance+=Call ? -1 : 4;
    return Call;
}

// A slower or weaker on-ball defender must actually be guarding the
// scorer. A cross-match on the assignment sheet alone buys no clear-out.
inline bool IsolationEdge(const FMatch& M,int I,bool Starting=true)
{
    const auto& P=M.A[I];
    const int D=P.Mark;
    if (P.DeadDribble || P.Post.Active || !M.IsPlayer(D) ||
        M.TeamOf(D)==M.Team || D!=M.NearestOpponent(I)) return false;
    const int Containing=M.ContainingDefender(I);
    if (Containing>=0 && Containing!=D) return false;
    const auto& Guard=M.A[D];
    const V2 In=Unit(M.Rim(M.Team)-P.P);
    if (Guard.Broken || Guard.Stun || Guard.Down || Guard.Air ||
        ((Guard.P-P.P)|In)<=0 || Gap(P.P,Guard.P)>(Starting ? M.T.Drive.MoveMaxGapM : M.T.Partner.SpaceM) ||
        Crowded(M,I,M.T.Pass.PressureM)) return false;
    const auto& A=M.Data[I];
    const auto& B=M.Data[D];
    if (A.Handle<M.T.Drive.ChainHandle || DribbleRead::Gap(M,I,D)<M.T.Drive.PowerEdge) return false;
    const bool Burst=M.Speed(I,true)>M.Speed(D,true)*1.08 && M.CanSprint(I);
    const bool Power=A.Power>=B.Power+M.T.Drive.PowerEdge && A.InsideShot()>=75;
    const bool Shoot=A.BestJumper()>=M.T.Defense.ShooterRange &&
        (A.InchesOver(B)>=3 ||
         (A.Ratings().PullUp>=B.Ratings().Navigation+M.T.Drive.PowerEdge && Gap(P.P,Guard.P)>=M.T.Pass.OpenM));
    return Burst || Power || Shoot;
}

inline bool CapableScorer(const FMatch& M,int I)
{
    const auto& A=M.Data[I];
    return A.Handle>=M.T.Drive.ChainHandle && FMath::Max(A.InsideShot(),A.BestJumper())>=75;
}

inline bool PrimaryScorer(const FMatch& M,int I)
{
    // Use the two-level scoring order from PreferredInitiator, including
    // other archetypes. The ball must already be in the scorer's hands.
    const auto& A=M.Data[I];
    if (!CapableScorer(M,I)) return false;
    for (int J:M.Teammates(I))
    {
        if (!CapableScorer(M,J)) continue;
        const auto& B=M.Data[J];
        if (A.Range+A.Finish<B.Range+B.Finish ||
            (A.Range+A.Finish==B.Range+B.Finish && A.Handle<B.Handle)) return false;
    }
    return true;
}

// The call locks the side once. Zero means top of the arc, with a
// teammate in each corner. Inside the arc, stay at the catch point.
inline int IsolationSide(const FMatch& M,int H)
{
    const V2 Ball=M.A[H].P;
    if (FMath::Abs(Ball.Y)<M.T.Partner.LaneClearM &&
        M.BeyondThree(Gap(Ball,M.Rim(M.Team)),Ball.Y)) return 0;
    if (FMath::Abs(Ball.Y)<.5) return -M.Audit.Trio.Side;
    return Ball.Y<0 ? -1 : 1;
}

inline V2 IsolationSpot(const FMatch& M,int H,int Side)
{
    const V2 Hoop=M.Rim(M.Team), Ball=M.A[H].P;
    if (!M.BeyondThree(Gap(Ball,Hoop),Ball.Y)) return Ball;
    if (!Side) return M.Bound(Hoop-Unit(Hoop)*(M.ThreeLine()+.25));
    return M.Bound(Hoop-Unit(Hoop)*5.2+V2(0,Side*4.8));
}

inline bool ClearIsolation(const FMatch& M,const FSetCall& S)
{
    const auto& P=M.A[S.Slots[Lead]].P;
    const double Range=Gap(P,M.Rim(M.Team));
    if (Range>M.T.Shot.OrdinaryThreeMaxM) return false;
    if (S.Mirror && M.BeyondThree(Range,P.Y) && P.Y*S.Mirror<3.) return false;
    for (int Role : {Wing,Post})
    {
        const auto& T=M.A[S.Slots[Role]].P;
        // Let the handler go as soon as both runners are outside the
        // driving lane. They keep going to the corners during the attack.
        if (S.Mirror && T.Y*S.Mirror>-.5) return false;
        if (!S.Mirror && T.Y*(Role==Wing ? 1 : -1)<2*M.T.Partner.LaneClearM) return false;
        if (LineGap(T,P,M.Rim(M.Team))<M.T.Gap) return false;
    }
    return true;
}

// A stretch player keeps the corner even if they are the tallest teammate.
inline bool WeakInside(const FMatch& M,int I)
{
    const auto& D=M.Data[I];
    return !HasThreeRange(M,I) && (InsideFirst(M,I) ||
        (D.InsideShot()>=75 && D.InsideShot()>D.BestJumper()));
}

inline int WeakPost(const FMatch& M,int PostPlayer,int WingPlayer)
{
    const bool A=WeakInside(M,PostPlayer), B=WeakInside(M,WingPlayer);
    if (A!=B) return B ? WingPlayer : PostPlayer;
    return M.Data[WingPlayer].InchesOver(M.Data[PostPlayer])>0 ? WingPlayer : PostPlayer;
}

inline V2 WeakSpot(const FMatch& M,int Side,int B,int Role)
{
    const V2 Hoop=M.Rim(M.Team), Out=-Unit(Hoop);
    if (!Side) return M.Bound(Hoop+Out*1.1+V2(0,Role==Wing ? 6.65 : -6.65));
    const bool Inside=Role==Post && WeakInside(M,B);
    const double Depth=Inside ? 1.35 : Role==Post ? 1. : 5.;
    const double Width=Inside ? 2.25 : Role==Post ? 6.55 : 5.1;
    return M.Bound(Hoop+Out*Depth+V2(0,-Side*Width));
}

inline bool StandBy(FMatch& G,int I,V2 Spot)
{
    auto& P=G.A[I];
    auto& N=G.Plans[I];
    N.Target=P.Destination=Spot;
    P.Route=ERoute::Space;
    P.RouteTime=G.T.Partner.HoldS;
    N.Run=Gap(P.P,Spot)>G.T.Partner.LaneClearM;
    return true;
}

inline bool MidrangeCatch(const FMatch& M,int H)
{
    const auto& P=M.A[H];
    const double Range=Gap(P.P,M.Rim(M.Team));
    return M.IsTeammate(H,M.Passer) && P.Caught<=Sets[IsoIndex].Beats[0].LimitS &&
        Range>=M.T.LayTravel && !M.BeyondThree(Range,P.P.Y);
}

inline bool LivePick(const FMatch& G,int I)
{
    return G.Plans[I].CalledPick || G.A[I].Route==ERoute::Set || G.A[I].Route==ERoute::Approach;
}

// A completed play can deliver the mismatch. Make the same weak-side
// read without starting a second play or overriding the receiver's shot.
inline bool SpaceCatch(FMatch& G,const FPlanRead& R)
{
    const auto& M=R.M;
    const int H=M.Owner, I=R.I;
    if (H==I) return false;
    auto& Spot=G.Audit.Set.Spacing;
    const auto& P=M.A[H];
    const auto& Call=M.Audit.Trio;
    const auto Cancel=[&](){ Spot={}; return false; };
    if (G.Basics || G.HumanControlled(H) || Call.Id!=M.Id || Call.Handler!=H ||
        !M.IsTeammate(H,Call.Roller) || !M.IsTeammate(H,Call.Wing) ||
        Deadline(G)<=M.T.Shot.BestLookByS+M.T.Partner.SwingS ||
        P.Caught>Sets[IsoIndex].Beats[0].LimitS || P.Lay || P.Hold || P.Committed ||
        P.Post.Active || Transition(M)) return Cancel();
    for (int J:M.Teammates(H))
        if (G.HumanControlled(J) || LivePick(G,J)) return Cancel();

    // Commit both runners on the first read. A helper crossing the lane
    // can briefly hide the mismatch or open a kick-out during the run.
    // The handler can always shoot, drive or pass immediately.
    if (Spot.Handler!=H || Spot.Guard!=P.Mark)
    {
        if (!MidrangeCatch(M,H) || !PrimaryScorer(M,H) || !IsolationEdge(M,H)) return Cancel();
        const auto Edge=Advantage(M,H);
        if (Edge.Receiver>=0 || Edge.Continuation || Edge.Beaten) return Cancel();
        const int Big=WeakPost(M,Call.Roller,Call.Wing);
        Spot={H,P.Mark,Big,IsolationSide(M,H)};
    }
    if (P.P.Y*Spot.Side < -M.T.Partner.LaneClearM) return Cancel();
    return StandBy(G,I,WeakSpot(M,Spot.Side,Spot.Inside,I==Spot.Inside ? Post : Wing));
}

inline bool CanPop(const FMatch& M,int I)
{
    const auto& A=M.Data[I];
    return HasThreeRange(M,I) || (A.MidShot()>=M.T.Defense.ShooterRange && A.Ratings().CatchShoot>=60);
}

inline int QuickChoice(const FMatch& G,const FMatch& M,const FSetCall& S,bool& Reverse)
{
    const int H=S.Slots[Lead], P=S.Slots[Post], W=S.Slots[Wing];
    const auto& Handler=M.A[H];
    if (Handler.DeadDribble || !Handler.Free() || Handler.Post.Active || G.HumanControlled(H)) return -1;
    FRandomStream Draw(HashCombineFast(uint32(M.Audit.Seed)^0x5049434bu,uint32(M.Id)));
    const bool Room=Deadline(G)>M.T.Partner.AttackS;
    const bool Screening=LivePick(G,P) || LivePick(G,W);
    const bool Caught=MidrangeCatch(M,H);
    const int Side=IsolationSide(M,H);
    if ((Room || Caught) && !Screening && S.Previous[M.Team]!=IsoIndex && PrimaryScorer(M,H) &&
        IsolationEdge(M,H) && Gap(Handler.P,M.Rim(M.Team))<=M.ThreeLine()+3. &&
        ETA(M,H,IsolationSpot(M,H,Side),ArrivedM)<=Sets[IsoIndex].Beats[0].LimitS &&
        (Caught || Draw.FRand()<.55f))
    {
        // Assign the nearer corner to each teammate so they never have to cross.
        Reverse=Side ? WeakPost(M,P,W)==W : M.A[W].P.Y<M.A[P].P.Y;
        return IsoIndex;
    }
    // Give longer actions a share of full possessions. Late starts can
    // use a nearby shoulder or go straight to the handler's own read.
    // Give the weak side a turn after a ball screen, especially if the
    // same big would immediately run out to the guard again.
    const float PickShare=BallScreen(S.Previous[M.Team]) && !Screening ? .45f : .87f;
    if ((Room && Draw.FRand()>=PickShare) || !WantsScreen(G,M) ||
        Gap(Handler.P,M.Rim(M.Team))<M.T.Partner.SpaceM) return -1;
    const auto Point=M.ContainingDefender(H);
    const auto Guard=M.A[Point>=0 ? Point : M.NearestOpponent(H)].P;
    float BestRoll=-1.f,BestPop=-1.f;
    int Roller=-1, Shooter=-1;
    for (int J : {P,W})
    {
        const auto& Body=M.A[J];
        if (!Body.Free() || Body.Cut || Body.Route==ERoute::Roll || Body.Route==ERoute::Pop ||
            G.Plans[J].CalledPick || G.HumanControlled(J)) continue;
        if (Screening && !LivePick(G,J)) continue;
        const auto& A=M.Data[J];
        // Near the cutoff, budget the actual shoulder, plant and one read
        // to turn the corner. Over a full clock the relative cost is enough.
        if (!Room && ScreenArrival(M,J)+M.T.Partner.SetFeetS+1.f/M.T.Decision.Hz >
            Deadline(G)-M.T.Shot.BestLookByS-M.T.Partner.SwingS) continue;
        const float Arrival=ETA(M,J,Guard,M.T.Gap);
        if (Arrival>M.T.Partner.ApproachS+M.T.Partner.SetFeetS) continue;
        const float Screen=A.Ratings().Screening+A.Power-70.f*Arrival;
        const float Roll=Screen+A.InsideShot();
        const float Pop=Screen+A.BestJumper()+A.Ratings().CatchShoot*.5f;
        if (Roll>BestRoll) { BestRoll=Roll; Roller=J; }
        if (CanPop(M,J) && Pop>BestPop) { BestPop=Pop; Shooter=J; }
    }
    if (Roller<0 && Shooter<0) return -1;
    const bool Fade=Shooter>=0 && (Roller<0 || Draw.FRand()<2*BestPop/(2*BestPop+BestRoll));
    Reverse=(Fade ? Shooter : Roller)==W;
    return Fade ? PickPopIndex : PickRollIndex;
}

// Keep the wing, the rolling lane and the ball on distinct lines. A
// shooting screener can lift behind the drive instead of running to the rim.
inline V2 ScreenExit(const FMatch& M,const FSetCall& S)
{
    const int Setter=S.Slots[Post];
    const V2 Hoop=M.Rim(M.Team);
    const V2 Out=-Unit(Hoop), Side(0,S.Mirror);
    if (S.Index==PickRollIndex) return M.Bound(Hoop+Out*.7+Side*1.5);
    const double Range=HasThreeRange(M,Setter) ? M.ThreeLine()+.35 : 5.0;
    const auto& Ball=M.A[M.Owner];
    V2 Best=Hoop+Out*Range;
    double Value=-UE_BIG_NUMBER;
    for (double Width : {.0,.45,.8,.99})
    {
        const V2 Spot=M.Bound(Hoop+(Out*FMath::Sqrt(1.-Width*Width)+Side*Width)*Range);
        const auto Guard=M.A[ClosestRival(M,Setter,Spot)].P;
        const double Room=FMath::Min(3.,Gap(Spot,Guard));
        const double Separation=FMath::Min(3.5,Gap(Spot,Ball.P));
        const double Score=Room+Separation-.45*Gap(Spot,M.A[Setter].P);
        if (Score>Value) { Value=Score;Best=Spot; }
    }
    return Best;
}

// Either the team read or the setter can see the end of a pick first.
// Preserve the original plant for the handler's remaining turn.
inline void StartScreenExit(FMatch& G,const FMatch& M,const FSetCall& Call)
{
    const int I=Call.Slots[Post];
    auto& P=G.A[I];
    auto& N=G.Plans[I];
    auto& Pick=G.Audit.Picks[I];
    Pick.ReleaseAt=G.Live;
    Pick.Plant=P.P;
    P.Route=Call.Index==PickPopIndex ? ERoute::Pop : ERoute::Roll;
    P.RouteTime=M.T.Partner.CutS;
    P.Cool=M.T.Partner.CutCooldownS;
    N.Target=P.Destination=ScreenExit(M,Call);
    N.Run=N.Urgent=true;
    N.CalledPick=false;
}

// PlanTeam assigns the usual big before the call. For this decision
// only, price the roll and lob against the teammate who sets the pick.
inline void MatchScreenRoles(FMatch& View,const FSetCall& S)
{
    auto& Call=View.Audit.Trio;
    if (S.Trip!=View.Id || S.Manual || S.Phase<0 || !BallScreen(S.Index) ||
        View.Phase!=EPlay::Carry || View.Owner!=S.Slots[Lead] ||
        Call.Id!=View.Id || Call.Handler!=View.Owner) return;
    Call.Roller=S.Slots[Post];
    Call.Wing=S.Slots[Wing];
}

inline bool RunQuick(FMatch& G,const FPlanRead& R,int Role)
{
    const auto& M=R.M;
    auto& S=G.Audit.Set;
    const int I=R.I, H=S.Slots[Lead], Setter=S.Slots[Post];
    auto& P=G.A[I];
    auto& N=G.Plans[I];
    const auto& B=M.T.Partner;
    if (M.Owner!=H) return false;
    if (S.Index==IsoIndex)
    {
        if (I!=H) return StandBy(G,I,WeakSpot(M,S.Mirror,Setter,Role));
        if (!S.Phase)
        {
            N.Target=IsolationSpot(M,H,S.Mirror);
            N.Run=Gap(P.P,N.Target)>M.T.Decision.ArrivalM;
            return true;
        }
        // The scorer still owns the shot, attack and kick decisions.
        if (!IsolationEdge(M,I,false)) return false;
        const auto Shot=R.BestShot();
        if (!Shot.Contested && Shot.Utility>0 && !Shot.Risk) return false;
        if (!N.Crosses && !P.CrossAge && Dribble(R,N,Shot,R.Lane(0))) return true;
        return DriveToRim(R,N,M.Speed(I,true));
    }
    if (Role==Wing)
    {
        // Keep a non-shooting big on the weak baseline when the picker
        // pops. A shooter stays wide and the roll lane stays empty.
        if (S.Index==PickPopIndex && InsideFirst(M,I))
            return StandBy(G,I,M.Bound(R.Hoop-Unit(R.Hoop)*1.35+V2(0,-S.Mirror*2.25)));
        return StandBy(G,I,M.Bound(R.Hoop-Unit(R.Hoop)*1.25+V2(0,-S.Mirror*6.65)));
    }
    if (Role==Post)
    {
        if (S.Phase || P.Route==ERoute::Roll || P.Route==ERoute::Pop)
        {
            N.Target=P.Destination;
            N.Run=N.Urgent=true;
            return true;
        }
        const V2 Exit=ScreenExit(M,S);
        // ClearLane uses the outside target if the defender leaves
        // before the pick. An abandoned approach must not become a cut.
        const V2 Reset=M.Bound(R.Hoop-Unit(R.Hoop)*5.0+V2(0,S.Mirror*5.1));
        return PlayScreen(G,R,true,Exit,S.Index==PickPopIndex ? Exit : Reset,M.T.Pass.PressureM,B.PopEdge);
    }
    const auto& Screen=G.A[Setter];
    if (S.Phase || (Screen.Route==ERoute::Set && Screen.Stationary>=ScreenUse::PlantS)) return false;
    // Move the mark toward the arriving pick. ScreenUse owns the turn
    // once the setter plants. Do not stop a live downhill step.
    const V2 In=Unit(R.Hoop-P.P), Side=Across(In);
    const auto& Guard=M.A[M.NearestOpponent(H)];
    const double Sign=((M.A[Setter].P-Guard.P)|Side)<0 ? -1. : 1.;
    // Leave space for the plant. Marching into the defender's reach
    // before the screen is ready forces a pickup or early escape pass.
    const double Cushion=FMath::Clamp(Gap(Guard.P,P.P),double(M.T.Gap),double(M.T.Pass.PressureM));
    N.Target=M.Bound(Guard.P-In*Cushion+Side*Sign*ScreenUse::ShowM);
    return true;
}
}
