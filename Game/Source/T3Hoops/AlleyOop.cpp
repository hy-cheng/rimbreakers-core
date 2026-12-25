#include "AlleyOop.h"
#include "DunkFlight.h"
#include "PassBoundary.h"
#include "Match.h"
#include "CourtReport.h"
#include "AlleyLayers.inl"

const FAlleyLayer& FAlleyOopPlan::Layer(float Time,float Rate,float& Age,float& Weight) const
{
    const auto& Receive=AlleyLayers::Clips[Grip];
    const float Frame=(Time-Apex)*Rate*Receive.FPS+Receive.Marker;
    const auto& Clip=Frame<0 ? AlleyLayers::Clips[3] : Receive;
    const float Sample=FMath::Clamp(Frame<0 ? Time*Rate*Clip.FPS : Frame,0.f,float(Clip.Weight.Num()-1));
    const int K=int(Sample);
    Age=Sample/Clip.FPS;
    Weight=FMath::Lerp(Clip.Weight[K],Clip.Weight[FMath::Min(K+1,Clip.Weight.Num()-1)],Sample-K);
    return Clip;
}

// Pose time stays in authored seconds. Scale its clock to the real throw.
void FAlleyOopPlan::SetFeed(FVector2D Start,FVector2D Basket,float Height,float Plant,float Contact)
{
    Hoop=Basket;
    RunStart=Start;
    RimZ=Height;
    ContactS=Contact;
    PlantS=Plant;
    const V2 Out=(Start-Basket).GetSafeNormal();
    V2 Side=Out;
    if (Side.X*Basket.X>0) Side=V2(0,Side.Y<0 ? -1 : 1);
    Catch=FVector(Hoop+Side*.68,3.26);
    BurstEnd=Hoop+Out*FMath::Min(2.08,V2::Distance(Start,Hoop));
    const double Pass=V2::Distance(V2(Release),V2(Catch));
    const double Run=V2::Distance(Start,BurstEnd);
    const double Seconds=FMath::Clamp(FMath::Max(.56+.032*Pass,.52+.083*Run),.56,.85);
    FlightSeconds=FMath::Clamp(float(Seconds)/FlightRate,.55f,.85f);
    PlantFraction=FMath::Clamp(float(.33+.08*Run),.33f,.67f);
}

FVector FAlleyOopPlan::Projectile(double Fraction) const
{
    return DunkFlight::Relay(Release,Catch,FMath::Clamp(Fraction,0.,1.));
}

FVector FAlleyOopPlan::Carry(double Time) const
{
    const double U=FMath::SmoothStep(double(Apex),double(ContactS),Time);
    return FMath::Lerp(Catch,FVector(Hoop,RimZ),U);
}

FVector FAlleyOopPlan::Reach(double Time) const
{
    if (Time>=Apex) return Carry(Time);
    const double U=FMath::Clamp((Time-PlantS)/(Apex-PlantS),0.,1.);
    FVector Hand=FMath::Lerp(FVector(BurstEnd,2.),Catch,U);
    Hand.Z=Catch.Z-(Catch.Z-2.)*FMath::Square(1.-U);
    return Hand;
}

FVector FAlleyOopPlan::Flight(float Time,const FAlleyOopRules& Rules,FVector Original) const
{
    if (RimFeed() && Time>Apex) return Carry(Time);
    if (Time<=Apex) return At(Time,Rules.GravityMps2);
    float Age, Weight;
    Layer(Time,Rules.LayerRate,Age,Weight);
    return Original+GripOffset*Weight;
}


void FAlleyOopRules::Load()
{
    GConfig->GetInt(TEXT("AlleyOop"),TEXT("LongLobRating"),LongLobRating,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("MaxCatchM"),MaxCatchM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("MinStartM"),MinStartM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("MaxStartM"),MaxStartM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("TurboCost"),TurboCost,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("BasePct"),BasePct,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("RatingMid"),RatingMid,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("FinishPct"),FinishPct,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("HandlePct"),HandlePct,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("StandingPct"),StandingPct,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("PosterNarrowScale"),PosterNarrowScale,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("PosterWideScale"),PosterWideScale,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("BlockWindowS"),BlockWindowS,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("RipReachM"),RipReachM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("RepeatPct"),RepeatPct,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("RepeatWindowS"),RepeatWindowS,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("MinCatchPct"),MinCatchPct,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("MaxCatchPct"),MaxCatchPct,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("StumbleS"),StumbleS,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("LaneRadiusM"),LaneRadiusM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("ReactionS"),ReactionS,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("BurstMps"),BurstMps,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("FaceGuardM"),FaceGuardM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("PathM"),PathM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("GatherMaxM"),GatherMaxM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("RunInGatherM"),RunInGatherM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("MaxLobMps"),MaxLobMps,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("GravityMps2"),GravityMps2,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("MinLeadS"),MinLeadS,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("BlockLiftM"),BlockLiftM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("LayerRate"),LayerRate,GGameIni);
    LayerRate=FMath::Max(1.f,LayerRate);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("MissDriftM"),MissDriftM,GGameIni);
    GConfig->GetFloat(TEXT("AlleyOop"),TEXT("Points"),Points,GGameIni);
    GConfig->GetArray(TEXT("AlleyOop"),TEXT("TwoHand"),TwoHand,GGameIni);
    GConfig->GetArray(TEXT("AlleyOop"),TEXT("LeftHand"),LeftHand,GGameIni);
    MaxCatchPct=FMath::Clamp(MaxCatchPct,0.f,99.99f);
    MinCatchPct=FMath::Clamp(MinCatchPct,0.f,MaxCatchPct);
    GravityMps2=FMath::Max(UE_KINDA_SMALL_NUMBER,GravityMps2);
}

// Chance uses percentage points in data and returns a probability for AI utility.
float FMatch::AlleyChance(int I,bool Screened,int Target,float PosterEdge) const
{
    Target=PassChoice(I,{},Target);
    if (Target<0) return 0;
    const auto& R=AlleyRules;
    float P=R.BasePct+(Data[Target].Finish-R.RatingMid)*R.FinishPct+(Data[I].Handle-R.RatingMid)*R.HandlePct;
    // A rotating helper replaces the beaten guard's partial contest.
    if (Screened) P-=R.StandingPct;
    else if (PosterEdge>=0)
    {
        const float Lead=FMath::GetRangePct(FVector2f(T.MaxTurbo*PosterMarginPct*.01f,T.MaxTurbo),PosterEdge);
        P-=R.StandingPct*FMath::Lerp(R.PosterNarrowScale,R.PosterWideScale,FMath::Clamp(Lead,0.f,1.f));
    }
    for (float At:AlleyAttempts[TeamOf(I)])
        if (Live-At<R.RepeatWindowS) P-=R.RepeatPct;
    const float CatchPct=FMath::Clamp(P,R.MinCatchPct,R.MaxCatchPct)*.01f;
    // The alley uses a socket-bound take and one placement roll. Weight
    // its miss probability instead of displacing the grip or rolling twice.
    const double Miss=1.-CatchPct;
    return float(FMath::Max(0.,1.-PlacementError(I,Miss,true)));
}

bool FMatch::AlleyLane(int I,int Target,int Ignore,bool SetOnly) const
{
    if (!IsTeammate(I,Target)) Target=PassChoice(I);
    if (Target<0) return true;
    const V2 From=A[Target].P, Delta=Rim(TeamOf(I))-From;
    for (int J:RivalOrder(I))
    {
        const auto& Q=A[J];
        if (J==Ignore || Q.Down || Q.Air) continue;
        if (SetOnly && (Q.Stun || Q.Whiff || Q.Broken || Q.Velocity.Size()>DefenseRules.SetSpeedMps)) continue;
        const double U=((Q.P-From)|Delta)/FMath::Max(Delta.SizeSquared(),UE_DOUBLE_SMALL_NUMBER);
        if (U>=0 && U<=1 && V2::Distance(Q.P,From+Delta*U)<=AlleyRules.LaneRadiusM) return true;
    }
    return false;
}

int FMatch::AlleyOopTarget(int I,V2 Aim) const
{
    if (!IsPlayer(I)) return INDEX_NONE;
    const int Preferred=PassChoice(I,Aim);
    if (Aim.Size()<T.InputMin && TeamSize==3)
    {
        for (int J:Teammates(I))
            if (A[J].Route==ERoute::Roll && OopDecision(I,J)!=EOopDecision::Pass) return J;
        if (Preferred>=0 && OopDecision(I,Preferred)==EOopDecision::Pass)
            for (int J:Teammates(I))
                if (J!=Preferred && OopDecision(I,J)!=EOopDecision::Pass) return J;
    }
    if (Preferred>=0) return Preferred;
    // Both teammates are down. Still throw a regular pass at the aimed
    // outlet. PassFlight handles recovery or an unattended loose ball.
    int Best=INDEX_NONE;
    double Alignment=-2;
    for (int J:Teammates(I))
    {
        const double Dot=Aim|(A[J].P-A[I].P).GetSafeNormal();
        if (Dot>Alignment) { Best=J; Alignment=Dot; }
    }
    return Best;
}

bool FMatch::InCatchRange(V2 Point) const
{
    return InsideDunkArc(Point) && V2::Distance(Point,Rim(Team))<=AlleyRules.MaxCatchM;
}

EOopDecision FMatch::OopDecision(int I,int Receiver,FAlleyOopPlan* OutPlan,V2 Aim) const
{
    if (OutPlan) *OutPlan={};
    if (I!=Owner || !IsTeammate(I,Receiver) || A[Receiver].Down) return EOopDecision::Pass;
    const auto Plan=SolveAlleyOop(I,Aim,Receiver);
    if (!Plan.Valid()) return EOopDecision::Pass;
    if (OutPlan) *OutPlan=Plan;
    return Plan.PosterMark>=0 ? EOopDecision::PosterOop : EOopDecision::Oop;
}

FAlleyOopPlan FMatch::SolveAlleyOop(int I,V2 Aim,int Requested,bool HumanCut) const
{
    FAlleyOopPlan Plan;
    if (Phase!=EPlay::Carry || Owner!=I || Ultimate || A[I].Feed) return Plan;
    const auto& R=AlleyRules;
    const int Target=PassChoice(I,Aim,Requested);
    Plan.HumanCut=HumanCut && TeamSize==3;
    if (Target<0 || !MayDunk(Target) || !InsideDunkArc(A[Target].P) ||
        !(Plan.HumanCut ? InFrontcourt(A[I].P) : InsideDunkArc(A[I].P))) return Plan;
    const auto& Q=A[Target];
    const V2 Delta=Rim(TeamOf(I))-Q.P, Dir=Delta.GetSafeNormal();
    const double Range=Delta.Size();
    if (!Q.Free() || Q.Stun || Q.Whiff || Q.Landing || Q.Sealed || Q.Fuel<R.TurboCost ||
        Range<R.MinStartM || Range>R.MaxStartM ||
        (Aim.Size()>=T.InputMin && (Aim|(Q.P-A[I].P))<=0)) return Plan;

    // Every obstacle must be beatable. Pair the closest live obstacle.
    double NearestM=T.Length;
    const float Paid=Q.Fuel-(Q.Hot ? 0.f : R.TurboCost);
    for (int J:Opponents(I))
    {
        const auto& Guard=A[J];
        if (Guard.Down) continue;
        const double Gap=V2::Distance(Guard.P,Q.P);
        if (Gap>R.FaceGuardM && FMath::PointDistToSegment(FVector(Guard.P,0),
            FVector(Q.P,0),FVector(Rim(Team),0))>R.PathM) continue;
        if (!MayDunk(Target,true) || !PosterFuel(Paid+Data[Target].PosterEdge(Data[J]),Guard.Fuel)) return {};
        if (Gap<NearestM) { Plan.PosterMark=J; NearestM=Gap; }
    }
    const bool Paired=Plan.PosterMark>=0;
    // Launch and pass share frame zero. Solve the projectile velocity to the actual
    // scaled distance correction and bind at the authored apex, never to the rim.
    const auto& Pass=Data[I].Ratings();
    Plan.ScreenFlight=ScreenPassBonus(*this,Target,true);
    Plan.FlightRate=Pass.PassSpeed()*(Plan.ScreenFlight ? FScreenPassWindow::SpeedScale : 1.f);
    Plan.RipBonusM=Pass.PickExposureM()-(Plan.ScreenFlight ? FScreenPassWindow::ReachM : 0.f);
    Plan.Release=FVector(A[I].P,T.PassHeight);
    auto GripFor=[&](const PowerDunks::FTiming& K)
    {
        return R.TwoHand.Contains(K.Clip) ? 2 : R.LeftHand.Contains(K.Clip) ? 1 : 0;
    };
    double Gather=FMath::Min(Range,double(Paired ? T.DunkRadius : R.GatherMaxM));
    auto Socket=[&](const PowerDunks::FTiming& K,V2& Plant)
    {
        const auto& Grip=K.Rig[Q.ForwardRig].CatchM[GripFor(K)];
        const V2 Start=Rim(TeamOf(I))-Dir*K.RimM;
        const V2 At=Start+Dir*Grip.Y+V2(Dir.Y,-Dir.X)*Grip.X+(Q.P-Start)*K.OriginWeight(K.Apex);
        const double Reach=FMath::Max(0.,(At-Q.P)|Dir);
        const double Run=FMath::Max(Range-Gather,Reach*(K.Takeoff/K.Apex));
        Plant=Q.P+Dir*FMath::Min(R.BurstMps*(K.Takeoff-R.ReactionS),Run);
        return FVector(At,DunkFlight::Peak(T.RimHeight,V2::Distance(Plant,Rim(TeamOf(I)))));
    };
    auto Fits=[&](const PowerDunks::FTiming& K)
    {
        if (K.Takeoff<=R.ReactionS || K.Contact-K.Apex<R.MinLeadS ||
            Range-Gather>R.BurstMps*(K.Takeoff-R.ReactionS)) return false;
        if (Paired && (K.Impact<K.Apex || K.Impact>=K.Contact)) return false;
        if (DunkLimits.GroundClips.Contains(K.Clip)) return false;
        if (DunkLimits.Enabled && DunkLimits.LongClips.Contains(K.Clip) &&
            (Q.Fuel<T.DunkCost || !LongDunkLane(Target) ||
             FMath::Max(Data[Target].Finish,Data[Target].Power)<R.LongLobRating)) return false;
        // The trio feed now owns plant and grip. Distant authored hand
        // offsets no longer reject a legal rim-side trajectory.
        if (TeamSize==3) return true;
        V2 Plant;
        const FVector Grip=Socket(K,Plant);
        if ((TeamSize==3 && !InCatchRange(Plant)) || !InCatchRange(V2(Grip)) || V2::Distance(Q.P,V2(Grip))>R.BurstMps*(K.Apex-R.ReactionS)) return false;
        const double Gravity=FAlleyOopPlan::LobGravity(Grip.Z-Plan.Release.Z,K.Apex,R.GravityMps2);
        const FVector Velocity=(Grip-Plan.Release)/K.Apex+FVector(0,0,.5*Gravity*K.Apex);
        return Velocity.Size()<=R.MaxLobMps;
    };
    Plan.Draw=DunkRolls;
    auto Pick=[&](){ return PowerDunks::Pick(0,R.BurstMps,Gather,FinishHistory,Plan.Draw,false,false,Fits); };
    Plan.Index=Pick();
    // A distant receiver without C/G eligibility may sprint into a shorter
    // take if the plant and apex are both reachable on the authored clock.
    if (Plan.Index==INDEX_NONE && !Paired && Gather>R.RunInGatherM)
    {
        Gather=R.RunInGatherM;
        Plan.Index=Pick();
    }
    if (const auto* K=PowerDunks::Timing(Plan.Index))
    {
        Plan.Apex=K->Apex;
        Plan.Grip=GripFor(*K);
        Plan.Catch=Socket(*K,Plan.BurstEnd);
        Plan.Reaction=R.ReactionS;
        Plan.GripOffset=Plan.Catch-K->Ball(Rim(TeamOf(I))-Dir*K->RimM,Dir,Q.ForwardRig,K->Apex,Q.P);
        if (TeamSize==3) Plan.SetFeed(Q.P,Rim(Team),T.RimHeight,K->Takeoff,K->Contact);
        Plan.ScreenedChance=AlleyChance(I,true,Target);
        const float Edge=Paired ? Paid-A[Plan.PosterMark].Fuel : -1.f;
        Plan.Chance=AlleyLane(I,Target,Plan.PosterMark) ? Plan.ScreenedChance : AlleyChance(I,false,Target,Edge);
    }
    return Plan;
}

void FMatch::ReleaseCutLob(int I,int J)
{
    if (!CanReceive(J) || !InFrontcourt(A[I].P) || !InsideDunkArc(A[J].P))
    {
        BeginPass(I,false,{},J);
        return;
    }
    // No second stick cone after the turn. A bad read still sends the
    // ball into the lane, where the ordinary lob sweep can pick or tip it.
    const auto Plan=SolveAlleyOop(I,{},J,true);
    const auto Lane=ReadRelease(I,A[J].P);
    float Risk=Lane.ErrorChance;
    for (int D:RivalOrder(I))
    {
        const auto Hand=ReadPassHand(A[D]);
        if (!Hand.Eligible || D==Plan.PosterMark) continue;
        const double Reach=PickReach(I,D,Hand.Swipe,Plan.ScreenFlight);
        const double Gap=FMath::PointDistToSegment(FVector(A[D].P,0),FVector(Lane.Hand,0),FVector(A[J].P,0));
        if (Gap>Reach) continue;
        const float Skill=(Data[D].Steal-Data[I].Handle)*AlleyRules.HandlePct*.01f;
        Risk=FMath::Max(Risk,FMath::Clamp(float(1.-Gap/Reach)+Skill,0.f,1.f));
    }
    const bool ShortPass=Risk>0 && PassRolls.FRand()<Risk;
    if (Plan.Valid() && !ShortPass)
    {
        LaunchAlleyOop(I,J,Plan);
        return;
    }
    // A guarded, tired or low-Finish cutter can still collect a lob
    // and go up off the catch. Keep real pass sweeps and shot grading.
    const bool Lay=!ShortPass && !DunkOnly(J) && InCatchRange(A[J].P);
    if (Lay) A[J].Velocity={};
    BeginPass(I,true,{},J,true);
    LayLob=Lay && Phase==EPlay::Pass && LobFlight;
    if (LayLob && TeamSize==3)
    {
        LayFeed={};
        LayFeed.Release=FVector(Origin,Z);
        LayFeed.Apex=1;
        LayFeed.SetFeed(A[J].P,Rim(Team),T.RimHeight,.56f,1.2f);
        LayFeed.PlantS=LayFeed.PlantFraction;
        Goal=V2(LayFeed.Catch)+ReleaseLane.Error;
        Duration=LayFeed.ToCatch();
        A[J].Face=(Rim(Team)-A[J].P).GetSafeNormal();
    }
    MissedLob=!Lay && Phase==EPlay::Pass && LobFlight;
    Underthrown=MissedLob && ShortPass;
}

bool FMatch::StartAlleyOop(int I,V2 Aim,int Requested)
{
    const int J=IsTeammate(I,Requested) ? Requested : AlleyOopTarget(I,Aim);
    FAlleyOopPlan Plan;
    // Use the same timed arc as the preview, even on a risky human read.
    // No legal trajectory means the ordinary pass to this outlet.
    AlleyOopForecast(I,J,{},&Plan,Aim);
    if (!Plan.Valid()) return false;
    LaunchAlleyOop(I,J,Plan);
    return true;
}

void FMatch::LaunchAlleyOop(int I,int J,const FAlleyOopPlan& Plan)
{
    // A cached plan must still be legal at release, before ownership or fuel changes.
    auto LegalPasser=[&](V2 At){return Plan.HumanCut ? InFrontcourt(At) : InsideDunkArc(At);};
    if (!InsideDunkPlant(Plan.BurstEnd) || (TeamSize==3 && (!LegalPasser(A[I].P) || !LegalPasser(V2(Plan.Release)) ||
        !InsideDunkArc(A[J].P) || !InCatchRange(Plan.BurstEnd) || !InCatchRange(V2(Plan.Catch)))))
    {
        BeginPass(I,false,{},J);
        return;
    }
    PassReceiver=J;
    Phase=EPlay::Pass;
    Oop=PoweredPass=BounceFlight=false;
    LobFlight=true;
    PassBoundary::Throw(*this,I,J,V2(Plan.Release),V2(Plan.Catch),TEXT("alley"));
    JumpFlight=false;
    ScreenFlight=Plan.ScreenFlight;
    PassRate=T.LobSpeed*Plan.FlightRate;
    Gain(J);
    Spend(J,AlleyRules.TurboCost);
    A[J].Finish=EFinish::Power;
    DunkRolls=Plan.Draw;
    Launch(J,false,Plan.Index,true);
    Points=FMath::RoundToInt(AlleyRules.Points);
    Alley=Plan;
    // Forced replay plans also join the new curve at the authored catch.
    const double HeightAtCatch=DunkFlight::Path(*this).Top();
    Alley.GripOffset.Z+=HeightAtCatch-Alley.Catch.Z;
    if (!Alley.RimFeed()) Alley.Catch.Z=HeightAtCatch;
    AlleyCaught=false;
    AlleyScreened=AlleyLane(I,J,Plan.PosterMark);
    auto& History=AlleyAttempts[TeamOf(I)];
    History.RemoveAll([&](float At){return Live-At>=AlleyRules.RepeatWindowS;});
    History.Add(Live);
    Ball=V2(Plan.Release);
    Z=Plan.Release.Z;
    auto& P=A[I];
    P.Pose="Pass_Lob";
    P.PoseTime=T.Recovery;
    P.Face=(A[J].P-P.P).GetSafeNormal();
    P.ReadTimer=0;
    A[J].Route=ERoute::Space;
    A[J].RouteTime=0;
    ReportFramePass(I,TEXT("throw"));
    Event(TEXT("OOP"),J);
    if (AlleyProbe==EAlleyProbe::Off) COURT_REPORT(TEXT("ALLEY lob passer=%d receiver=%d clip=%s apex=%.4f rim=%.4f chance=%.4f"),I,J,DunkTrack()->Clip,Alley.Apex,Duration,Alley.Chance);
}

bool FMatch::AlleyBlock(int J,float At) const
{
    if (!Alley.Valid() || J==Alley.PosterMark || TeamOf(J)==Team || FMath::Abs(Alley.ToCatch(At))>AlleyRules.BlockWindowS+UE_KINDA_SMALL_NUMBER ||
        !BlockActive(A[J])) return false;
    // Keep the fatigue-limited hand height and reach, but never give a rip
    // the full shot-block radius. Gap is the 3D hand-to-catch distance.
    float Gap;
    return HandGap(J,A[J],Alley.Catch,Alley.Catch,false,Gap)<=Alley.RipBonusM &&
        Gap<=AlleyRules.RipReachM+Alley.RipBonusM+UE_SMALL_NUMBER;
}

// Called after applying the attacker's root, before ordinary poster/block tests.
// Return false to stop the dunk path while the ball is still a pass or was lost.
bool FMatch::AdvanceAlleyOop()
{
    if (!AlleyCaught) AlleyScreened |= AlleyLane(Passer,Owner,Alley.PosterMark);
    FBlockContact Hit;
    int Rejector=INDEX_NONE;
    for (int J:RivalOrder(Owner))
        if (AlleyBlock(J,Elapsed) && Hit.Sweep(*this,J,FVector(Ball,Z),FVector(Ball,Z))) { Rejector=J; break; }
    if (Rejector>=0 && AlleyProbe!=EAlleyProbe::Off)
    {
        AlleyProbe=EAlleyProbe::Ripped;
        return false;
    }
    if (Rejector<0 && Elapsed+UE_KINDA_SMALL_NUMBER<Alley.Apex) return false;
    if (Rejector<0 && AlleyCaught) return true;
    if (Rejector<0)
    {
        if (AlleyScreened) Alley.Chance=Alley.ScreenedChance;
        if (!InCatchRange(Ball)) Alley.Chance=0;
        // Evaluate the slam conditional on a catch. Preserve the exact
        // screened probability and never inspect the future catch draw.
        if (AlleyProbe!=EAlleyProbe::Off) { AlleyCaught=true; return true; }
        if (Alley.Chance>0 && CatchRolls.FRand()<Alley.Chance)
        {
            AlleyCaught=true;
            ReportFramePass(Passer,TEXT("catch"));
            A[Owner].Caught=0;
            COURT_REPORT(TEXT("ALLEY catch clip=%s at=%.4f chance=%.4f rimM=%.4f"),DunkTrack()->Clip,Elapsed,Alley.Chance,V2::Distance(Ball,Rim(Team)));
            return true;
        }
    }
    const bool Reject=Rejector>=0;
    COURT_REPORT(TEXT("ALLEY miss block=%d at=%.4f chance=%.4f"),Rejector,Elapsed,Alley.Chance);
    ReportFramePass(Passer,Reject ? TEXT("rip") : TEXT("miss"),Rejector);
    A[Passer].Turnovers++;
    // The receiver loses the ball, not her elevation. Preserve her root through
    // hitstop, then let gravity finish the flight before the brief ground stun.
    const int Receiver=Owner;
    const float Lift=FMath::Max(0.f,Height(Receiver));
    if (Reject) Hit.Resolve(*this);
    else Loose(Owner,false);
    if (EarnedSpecials() && !Reject) BlockedAttempt=false; // Dropped catch, no board.
    auto& Q=A[Receiver];
    Q.AlleyLift=Lift;
    Q.Pose="Charge_Stumble";
    Q.Lock=Q.Stun=FMath::Sqrt(2*Lift/AlleyRules.GravityMps2)+AlleyRules.StumbleS;
    Q.PoseTime=0;
    Goal=Bound(Rim(Team)-DunkDir*AlleyRules.MissDriftM);
    if (!Reject) Event(TEXT("MISSED CATCH"),Owner);
    return false;
}


// Conditional on the supplied reads, rip and slam contact are deterministic.
// Run the actual flight on a private match, including marker crossings, jump
// costs and regeneration. No policy tick, event broadcast or live RNG draw.
float FMatch::AlleyOopForecast(int I,int Dunker,const FAlleyDefense& Defense,
                               FAlleyOopPlan* OutPlan,V2 Aim) const
{
    if (OutPlan) *OutPlan={};
    FAlleyOopPlan Plan;
    if (OopDecision(I,Dunker,&Plan,Aim)==EOopDecision::Pass) return 0;
    if (OutPlan) *OutPlan=Plan;
    return ForecastAlleyFlight(I,Dunker,Plan,Defense);
}

float FMatch::ForecastAlleyFlight(int I,int Dunker,const FAlleyOopPlan& Plan,const FAlleyDefense& Defense) const
{
    if (!Plan.Valid()) return 0;
    FMatch M=*this;
    M.Harness=M.Audit.Tracking=false;
    M.AlleyProbe=EAlleyProbe::Running;
    M.LaunchAlleyOop(I,Dunker,Plan);
    if (M.Phase!=EPlay::Dunk) return 0;

    const float Dt=1.f/T.Verification.SimulationHz;
    const V2 Hoop=M.Goal;
    auto Participants=Opponents(I);
    int Protector=Participants[0];
    for (int J:Participants)
        if (V2::DistSquared(A[J].P,Hoop)<V2::DistSquared(A[Protector].P,Hoop)) Protector=J;
    Participants.Insert(Dunker,0);
    bool Jumped[MaxPlayers/2]={};
    while (M.Elapsed/M.Duration<1-UE_KINDA_SMALL_NUMBER && !M.PosterLocked && M.AlleyProbe==EAlleyProbe::Running)
    {
        M.Live+=Dt;
        for (int J:Participants)
        {
            auto& Q=M.A[J];
            Q.Rest=FMath::Max(0.f,Q.Rest-Dt);
            M.RecoverTurbo(Q,Dt);
            if (J==Dunker || J==Plan.PosterMark) continue;
            const int Slot=J%TeamSize;
            if (Q.Air)
            {
                Jumped[Slot]=true;
                M.Act(J,{},Dt);
                continue;
            }
            for (float* Timer:{&Q.Lock,&Q.Stun,&Q.Down,&Q.Arm,&Q.Whiff})
                *Timer=FMath::Max(0.f,*Timer-Dt);
            auto Read=Defense.Read[Slot];
            if (Read==EAlleyRead::Auto) Read=J==Protector ? EAlleyRead::Rim : EAlleyRead::Apex;
            if (Jumped[Slot] || Read==EAlleyRead::Hold || !Q.Free() || Q.Stun || Q.Whiff ||
                M.Elapsed+UE_KINDA_SMALL_NUMBER<T.Decision.PerceptionS+FMath::Max(0.f,Defense.DelayS[Slot])) continue;
            const bool RimRead=Read==EAlleyRead::Rim;
            const V2 Target=RimRead ? Hoop : V2(M.Alley.Catch);
            const float Meet=RimRead ? M.Duration : M.Alley.Apex;
            M.Turn(Q,Target,Dt);
            const V2 Delta=Target-Q.Face*T.HandOffset-Q.P;
            const float JumpLead=T.Jump*.5f+M.Legs.TakeoffS*Q.Blocks.Next(M.Live,M.Legs);
            if (Meet-M.Alley.Apex+M.Alley.ToCatch(M.Elapsed)<=JumpLead+UE_KINDA_SMALL_NUMBER)
            {
                const V2 Stick=(Delta/(M.AirSpeed(Q)*T.Jump*.5f)).GetClampedToMaxSize(1);
                M.BeginJump(J,Stick,Dt,false);
                Jumped[Slot]=true;
            }
            else
            {
                const V2 Desired=(Delta/Dt).GetClampedToMaxSize(M.Speed(J));
                Q.Velocity=M.Motor(J,Q.Velocity,Desired,Dt);
                M.MoveBy(J,Q.Velocity*Dt,Q.Velocity.Size()*Dt);
            }
        }
        M.Travel(Dt);
    }
    const float Rip=M.AlleyProbe==EAlleyProbe::Ripped ? 1.f : 0.f;
    const float Block=M.AlleyProbe==EAlleyProbe::Blocked ? 1.f : 0.f;
    return M.Alley.Chance*(1-Rip)*(1-Block);
}
