#include "Match.h"

// Materialize the MoveTiming lookup once on the match copy. Data assets retain
// authored seconds and prediction snapshots copy the already scaled profiles.
void FCourtRules::InitializeMoveTiming()
{
    for (auto& Pair : MoveTiming)
    {
        auto& D=Pair.Value;
        for (float* Marker : {&D.DurationS,&D.GatherS,&D.SetupBounceS,&D.FumbleS,&D.SellS,&D.BiteAtS,
            &D.ChainCancelStartS,&D.ChainCancelEndS,&D.FumbleDurationS,&D.BreakResolveS,
            &D.FirstExposureSStart,&D.FirstExposureSEnd,&D.RepeatExposureSStart,&D.RepeatExposureSEnd,
            &D.LayTime,&D.LaneOpenS,&D.ClipDurationS,&D.ReleaseS})
            *Marker*=HandleMoveTimeScale;
    }
    for (auto& Pair : HandleBranches)
    {
        Pair.Value.DurationS*=HandleMoveTimeScale;
        Pair.Value.ResumeS*=HandleMoveTimeScale;
    }
    for (auto& Pair : StepBacks)
    {
        auto& D=Pair.Value;
        D.GatherScale=HandleMoveTimeScale;
        const float Delay=D.HopStartS*(HandleMoveTimeScale-1);
        for (float* Marker : {&D.HopStartS,&D.LandS,&D.ShotReleaseS,&D.ContactS,&D.DurationS})
            *Marker+=Delay;
    }
}

static V2 StepWorld(V2 In,V2 Local)
{
    return In*Local.Y+V2(-In.Y,In.X)*Local.X;
}

static bool UsableStepBack(FName Clip,const FStepBackProfile& D)
{
    return !Clip.IsNone() && Clip==D.Clip && D.Root.Num()>=2 && D.GatherScale>0 && D.HopDistanceM>0 &&
        D.HopStartS>=0 && D.HopStartS<D.LandS && D.LandS<D.ShotReleaseS && D.ShotReleaseS<=D.DurationS;
}

const FStepBackProfile* FMatch::StepBackProfile(int I,V2 Stick) const
{
    const auto& P=A[I];
    const V2 In=(Rim(TeamOf(I))-P.P).GetSafeNormal();
    const double Side=In^Stick.GetSafeNormal();
    const bool LeftPush=FMath::Abs(Side)>T.StepSideDeadZone ? Side>0 : !P.StrongLeft;
    const bool Staggered=P.Velocity.Size()>=T.StaggeredSpeedMps;
    for (const auto& Pair : T.StepBacks)
        if (Pair.Value.LeftPush==LeftPush && Pair.Value.Staggered==Staggered &&
            UsableStepBack(Pair.Key,Pair.Value)) return &Pair.Value;
    ensureMsgf(false,TEXT("Missing step-back profile actor=%d left=%d staggered=%d seed=%d"),
        I,int(LeftPush),int(Staggered),Audit.Seed);
    return nullptr;
}

V2 FMatch::StepBackTarget(int I,const FStepBackProfile& D) const
{
    const auto& P=A[I];
    return Bound(P.P+StepWorld((Rim(TeamOf(I))-P.P).GetSafeNormal(),D.HopDisplacementM));
}

void FMatch::BeginStepBack(int I,V2 Stick,bool CardHop)
{
    auto& P=A[I];
    const auto* Profile=StepBackProfile(I,Stick);
    if (!Profile)
    {
        // No hop has started. Keep the shot input as a stationary jumper,
        // or leave a Circuit flick in possession without granting separation.
        P.MoveClip=NAME_None;
        if (!CardHop) P.Finish=EFinish::Jumper;
        UE_LOG(LogTemp,Warning,TEXT("Skipping step-back actor=%d card=%d live=%.3f"),I,int(CardHop),Live);
        return;
    }
    P.MoveClip=Profile->Clip;
    P.Face=P.Lean=(Rim(TeamOf(I))-P.P).GetSafeNormal();
    P.SupportS=P.StepBonusS=P.StepButtonS=0;
    if (CardHop)
    {
        P.CardHopActive=true;
        P.CrossAge=UE_SMALL_NUMBER;
        P.Repeat=false;
        P.LastCross=Live;
        Event(TEXT("STEP BACK"),I);
    }
}

void FMatch::AdvanceStepBack(int I,float Dt,bool CardHop)
{
    auto& P=A[I];
    const auto* Profile=T.StepBacks.Find(P.MoveClip);
    if (!ensureMsgf(Profile && UsableStepBack(P.MoveClip,*Profile),
        TEXT("Lost step-back clip actor=%d clip=%s seed=%d live=%.3f"),I,*P.MoveClip.ToString(),Audit.Seed,Live))
    {
        // Never switch feet or replay root displacement partway through a gather.
        UE_LOG(LogTemp,Warning,TEXT("Cancelled step-back actor=%d card=%d hold=%.3f"),I,int(CardHop),P.Hold);
        P.Cancel();
        P.StepBonusS=0;
        P.Finish=EFinish::Jumper;
        if (!CardHop) P.DeadDribble=true;
        return;
    }
    const auto& D=*Profile;
    if (CardHop) P.CrossAge+=Dt;
    const float Age=CardHop ? P.CrossAge : P.Hold;
    const float End=CardHop ? D.LandS : D.ShotReleaseS;
    // Only the first hop needs the opposite hand. Keep the shot clock and
    // button age live. Spend the overlapping stride on a short grounded pull.
    const float before=P.SupportS;
    if (!CardHop && Split.I==I && Split.Stage>=1 && Split.Stage<=4 && Age>D.HopStartS)
        P.SupportS=Age-D.HopStartS;
    const FVector Delta=D.Sample(FMath::Min(Age,End)-P.SupportS)-D.Sample(Age-Dt-before);
    const double Scale=CardHop ? P.CardDistanceM/D.HopDistanceM : 1.;
    V2 local(Delta.X,Delta.Y);
    if (P.SupportS>0)
    {
        // Subtract the loaded distance from the subsequent authored retreat.
        const float span=D.LandS-D.HopStartS;
        const auto load=[&](float t) { return .10*t/(span+t); };
        local=local*(1.-load(P.SupportS))+D.HopDisplacementM*(load(P.SupportS)-load(before));
    }
    const V2 Before=P.P;
    Sweep(I,StepWorld(P.Lean,local)*Scale,Dt);
    if (P.Stun || P.MoveClip.IsNone()) return;
    if (Dt>0 && !P.Down && Owner==I) P.Velocity=(P.P-Before)/Dt;
    if (P.StepBackCard && Age>=D.LandS && Age-Dt<D.LandS) P.StepBonusS=P.CardWindowS;
    if (Age+UE_KINDA_SMALL_NUMBER<End) return;
    if (CardHop)
    {
        P.CardHopActive=false;
        P.CrossAge=0;
        P.MoveClip=NAME_None;
        P.StepBonusS=P.CardWindowS;
    }
    else
    {
        // Hand exit is the green target. Holding through it is still a timeout.
        if (!P.StepButtonS && HumanControlled(I) && !Ultimate) P.StepButtonS=ShotLimit(I);
        Shoot();
    }
}

bool FMatch::ShotContested(int I,V2 At,bool Jumper) const
{
    return BestContest(I,At,Jumper)>=0;
}

int FMatch::BestContest(int I,V2 At,bool Jumper) const
{
    int Best=-1;
    double MarginM=-DBL_MAX;
    const auto& P=A[I];
    for (int J:Opponents(I))
    {
        const auto& Q=A[J];
        const double Gap=V2::Distance(Q.P,At);
        if (Jumper && P.StepBackCard && P.StepBonusS>0 && Gap>P.CardGapM) continue;
        const float Range=Q.Palm && !Q.Air ?
            (Q.Plant>=T.PlantTime && Data[J].MoveRadiusM>0 ? Data[J].MoveRadiusM : T.HandRange) : T.ContestRadius;
        if (InContestRange(I,J,At,Range,Jumper ? EFinish::Jumper :
            P.Finish==EFinish::Fade ? EFinish::Fade : EFinish::Lay) && Range-Gap>MarginM)
        {
            Best=J;
            MarginM=Range-Gap;
        }
    }
    return Best;
}
