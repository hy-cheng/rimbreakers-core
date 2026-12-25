#include "Match.h"
#include "HeightGroups.h"
#include "AIScreenUse.h"

namespace
{
bool CommittedTurbo(const FHooper& P,float Cost)
{
    return P.Bowl.TurboHeld && P.Fuel>=Cost;
}

bool UnderScreen(const FMatch& M,int S,int D)
{
    return M.A[D].Bowl.GoUnder || ((M.A[D].P-M.A[S].P)|(M.Rim(M.Team)-M.A[S].P))>0;
}
}

bool FMatch::ScreenVisible(int S,int D) const
{
    const double Limit=FMath::Cos(FMath::DegreesToRadians(double(BowlRules.ScreenViewDeg)));
    const V2 To=A[S].P-A[D].P;
    return !To.IsNearlyZero() && (A[D].Face.GetSafeNormal()|To.GetSafeNormal())>=Limit-UE_SMALL_NUMBER;
}

bool FMatch::CanCallScreen(int S,int D) const
{
    const int HelpDefender=A[S].Mark;
    return IsPlayer(HelpDefender) && HelpDefender!=D && TeamOf(HelpDefender)==TeamOf(D) &&
        !A[HelpDefender].Down && !A[HelpDefender].Stun && V2::Distance(A[HelpDefender].P,A[S].P)<=BowlRules.CallRangeM &&
        ScreenVisible(S,HelpDefender);
}

bool FMatch::ScreenAware(int S,int D) const
{
    // A warning is cosmetic. Only the defender's own view can prepare them.
    return ScreenVisible(S,D);
}

float FMatch::ScreenEdge(int S,int D) const
{
    const auto& R=BowlRules;
    const bool Aware=ScreenAware(S,D);
    return Data[S].Ratings().ScreenEdge(Data[D].Ratings())+
        Data[S].Power*R.ScreenPower+(CommittedTurbo(A[S],R.HardCost) ? R.HardBonus : 0)
        -Data[D].Steal*R.ScreenGuard-Data[D].Power*R.ScreenDefensePower
        -(CommittedTurbo(A[D],R.FightCost) ? R.FightBonus : 0)-(Aware ? R.Awareness : 0);
}

namespace
{
void StartImpact(FMatch& M,int S,int D,bool Flat)
{
    auto& B=M.A[D].Bowl;
    const V2 Axis=(M.A[S].P-M.A[D].P).GetSafeNormal();
    // Isolate cosmetic choices from the possession, shooting and AI rolls.
    FRandomStream Roll(HashCombineFast(HashCombineFast(M.Audit.Seed,M.Id),
        HashCombineFast(D,++B.ImpactCount)));
    const bool Left=(M.A[S].Face^(-Axis))<0;
    const FName Falls[]={Left ? FName("Trio_LaidOutAMirror") : FName("Trio_LaidOutA"),
        "Trio_LaidOutB","Trio_LaidOutC"};
    const FName Catches[]={"Trio_CaughtA","Trio_CaughtB"};
    const FName Clip=Flat ? Falls[Roll.RandRange(0,2)] : Catches[Roll.RandRange(0,1)];
    const auto* Take=M.T.Trio.Find(Clip);
    if (!Take) return;
    const auto* Partner=M.T.Trio.Find(Take->Pair);
    if (!Partner) return;
    const bool Mirror=Left && Clip!=Falls[0];
    // The prone fall travels forward, so start it facing away from the pick.
    const auto& Track=M.MoveTiming(Clip);
    const V2 Travel=Track.Travel(Take->RecoverS())-Track.Travel(Take->ContactS);
    auto Start=[&](int I,FName Name,V2 Facing,float Span)
    {
        auto& State=M.A[I].Bowl;
        State.ImpactClip=Name;
        State.ImpactAxis=Facing;
        State.MirrorImpact=Mirror;
        State.ImpactLeft=State.ImpactSpan=Span;
    };
    Start(D,Clip,Travel.Y>0 ? -Axis : Axis,B.ScreenSpan);
    Start(S,Take->Pair,-Axis,Partner->RecoverS()-Partner->ContactS);
    if (M.Harness) UE_LOG(LogTemp,Display,TEXT("SCREEN PAIR live=%.3f defender=%s screener=%s start=%.3f mirror=%d"),
        M.Live,*Clip.ToString(),*Take->Pair.ToString(),Take->ContactS,Mirror);
}
}

FTrioMotion::FPose FTrioMotion::ScreenImpact(int Slot) const
{
    const auto& P=Match.A[Slot];
    const auto& B=P.Bowl;
    FPose Pose;
    const auto* Timing=Profiles.Find(B.ImpactClip);
    if (!Timing || B.ImpactSpan<=0) return Pose;
    const float End=Timing->RecoverS();
    const float At=FMath::Lerp(Timing->ContactS,End,1-B.ImpactLeft/B.ImpactSpan);
    const auto& Track=Match.MoveTiming(B.ImpactClip);
    const V2 Local=Track.Travel(At)-Track.Travel(Timing->ContactS);
    Pose.Clip=B.ImpactClip;
    Pose.Forward=B.ImpactAxis;
    Pose.ForwardRig=P.ForwardRig;
    Pose.Mirror=B.MirrorImpact;
    Pose.NormalizedTime=At/End;
    Pose.PlantMask=Timing->PlantMaskAt(At,Pose.Mirror);
    Pose.RootM=Pose.Forward*Local.Y+V2(-Pose.Forward.Y,Pose.Forward.X)*(Pose.Mirror ? -Local.X : Local.X);
    const float Exit=B.ScreenResult==EScreenResult::Caught && B.ScreenLeft>0 ?
        Timing->ReleaseS : End-Timing->BlendOutS;
    Pose.Blend=1-FMath::SmoothStep(Exit,End,At);
    return Pose;
}

void FMatch::UpdateScreen(int I,float Dt)
{
    auto& B=A[I].Bowl;
    if (B.ImpactLeft>0)
    {
        const FTrioMotion Motion(*this,T.Trio);
        const auto Before=Motion.ScreenImpact(I);
        B.ImpactLeft=FMath::Max(0.f,B.ImpactLeft-Dt);
        const V2 Delta=Motion.ScreenImpact(I).RootM-Before.RootM;
        MoveBy(I,Delta,Delta.Size());
        if (!B.ImpactLeft) B.ImpactClip=NAME_None;
    }
    B.HardLeft=FMath::Max(0.f,B.HardLeft-Dt);
    if (!B.HardLeft) B.HardScreen=false;
    B.ScreenLeft=FMath::Max(0.f,B.ScreenLeft-Dt);
    if (B.ScreenBy>=0 && !B.ScreenLeft && (B.ScreenId!=Id || !IsPlayer(B.ScreenBy) ||
        V2::Distance(A[I].P,A[B.ScreenBy].P)>BowlRules.ScreenClearM))
        B.ScreenBy=-1;
}

EScreenResult FMatch::ResolveScreen(int S,int D)
{
    auto& P=A[D];
    auto& B=P.Bowl;
    if (B.ScreenId==Id && (B.ScreenLeft>0 || B.ScreenBy==S)) return B.ScreenResult;
    const auto& R=BowlRules;
    const float Edge=ScreenEdge(S,D);
    const bool Under=UnderScreen(*this,S,D);
    const bool Hard=CommittedTurbo(A[S],R.HardCost);
    const bool Fight=CommittedTurbo(P,R.FightCost);
    if (Hard) Spend(S,R.HardCost);
    if (Fight) Spend(D,R.FightCost);
    B.ScreenBy=S;
    B.ScreenId=Id;
    B.BlindScreen=!ScreenAware(S,D);
    if (!B.BlindScreen && Edge<=R.EscapeEdge)
    {
        B.ScreenResult=Under ? EScreenResult::Under : EScreenResult::Over;
        B.ScreenSpan=R.SlipS;
    }
    else
    {
        // Size changes the force of a hit, after navigation has failed.
        // Keep the shared ScreenEdge used for defensive jams unchanged.
        const int SizeGap=TeamSize==3 ? CourtHeight::Tier(Data[S].CourtInches())-
            CourtHeight::Tier(Data[D].CourtInches()) : 0;
        const int Up=FMath::Max(0,-SizeGap);
        const float BlindBonus=SizeGap==2 && B.BlindScreen ? (Hard ? 8.f : 2.f) : 0.f;
        const float Impact=Edge-8.f*Up+BlindBonus;
        const bool Flat=Up<2 && Impact>=R.FlatEdge;
        B.ScreenResult=Flat ? EScreenResult::LaidOut : EScreenResult::Caught;
        if (Flat)
            B.ScreenSpan=FMath::Lerp(R.FlatMinS,R.FlatMaxS,FMath::GetRangePct(R.FlatEdge,R.PeakEdge,FMath::Min(Impact,R.PeakEdge)));
        else
        {
            // Let a larger defender recover from a blind bump below the
            // usual minimum. A small setter can delay a big but never drop one.
            const float Floor=R.CaughtMinS*(1.f-.2f*Up);
            const float Weight=FMath::GetRangePct(R.EscapeEdge,R.FlatEdge,FMath::Min(Impact,R.FlatEdge));
            B.ScreenSpan=FMath::Max(Floor,FMath::Lerp(R.CaughtMinS,R.CaughtMaxS,Weight));
        }
        // The cached result returns above. Repeated sweep ticks and
        // unimpeded over/under routes cannot extend the pass window.
        HoopsAI::ScreenUse::OpenPassWindow(*this,S,D);
        StartImpact(*this,S,D,Flat);
        P.Cancel();
        P.Brace=P.Sprinting=false;
        P.Stance=P.Whiff=0;
        P.Velocity={};
        P.Lock=P.Stun=B.ScreenSpan;
        P.GuardState.RunTarget=-1;
    }
    B.ScreenLeft=B.ScreenSpan;
    if (B.ScreenResult==EScreenResult::Caught) Audit.TrioMotion.Impact(*this,S,D);
    A[S].Bowl.HardScreen=Hard;
    A[S].Bowl.HardLeft=A[S].Bowl.ImpactLeft>0 ? A[S].Bowl.ImpactLeft : R.SlipS;
    if (B.ScreenResult==EScreenResult::LaidOut) UI_LaidOut.Broadcast(S,D);
    if (Harness) UE_LOG(LogTemp,Display,TEXT("SCREEN CONTACT live=%.3f s=%d d=%d edge=%.2f result=%d span=%.3f hard=%d fight=%d blind=%d"),
        Live,S,D,Edge,int(B.ScreenResult),B.ScreenSpan,Hard,Fight,B.BlindScreen);
    return B.ScreenResult;
}

#if WITH_EDITOR
// Two repetitions of the same matchup in a controlled practice lane. Contact,
// rating comparison, turbo debit, animation and recovery use the match path.
void FMatch::ScreenProof(int I,FCommands& C)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("ScreenProof"));
    if (!Enabled || !Harness || TeamSize!=2 || Phase!=EPlay::Carry || Id!=1 || Live>8) return;
    const int S=Owner^1,D=1;
    if (Owner!=2) return;
    A[Owner].Mark=D;
    A[D].Mark=Owner;
    A[D^1].Mark=S;
    A[S].Mark=D^1;
    auto& P=A[I];
    C={};
    const V2 In=Rim(Team).GetSafeNormal(),Side=V2(.8,-.6);
    const V2 Pick=In*3;
    if (Live<1.55f)
    {
        const V2 At=I==Owner ? Pick+Side*1.7-In*.6 : I==S ? Pick :
            I==D ? Pick-Side*2.4 : Pick+In*3+Side*3;
        MoveBy(I,At-P.P,V2::Distance(At,P.P));
        P.Face=I==D ? Side : I==S ? -Side : In;
        P.Velocity={};
    }
    if (I==S)
    {
        P.Route=ERoute::Set;
        P.RouteTime=T.Partner.ScreenHoldS;
        if (int(Live*60)%15==0)
            UE_LOG(LogTemp,Display,TEXT("PICK DRILL live=%.2f D=%s S=%s"),Live,*A[D].P.ToString(),*P.P.ToString());
        C.Turbo=Live>=3.5f;
    }
    if (I==D && Live>=1.8f && P.Free())
    {
        if (Live<2.9f || Live>=3.7f) C.Move=(A[S].P-P.P).GetSafeNormal();
        else if (((P.P-Pick)|Side)>-2.3) C.Move=-Side;
    }
}
#endif
