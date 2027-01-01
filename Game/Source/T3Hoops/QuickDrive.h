#pragma once
#include "Match.h"

// The full pound, sell, transfer and exit occupy 57 simulation ticks. The
// legacy take still has 45 source intervals. Both the risk windows and the
// rendered ball should reach the same source frame on the same tick.
namespace QuickDrive
{
inline bool Uses(FName Clip)
{
    static const FName L="OB_Quick_L",R="OB_Quick_R",LR="OB_Quick_L_Repeat",RR="OB_Quick_R_Repeat";
    return Clip==L || Clip==R || Clip==LR || Clip==RR;
}

// Keep the velocity of a moving transfer, including a push cross or
// in-and-out. Stationary fakes and step-backs retain their own brakes.
inline bool CarriesSpeed(FName Clip)
{
    static const FName Transfers[]={
        "OB_Between_L","OB_Between_R","OB_Between_L_Repeat","OB_Between_R_Repeat",
        "OB_Behind_L","OB_Behind_R","OB_Behind_L_Repeat","OB_Behind_R_Repeat",
        "OB_PushCross_L","OB_PushCross_R","OB_PushCross_L_Repeat","OB_PushCross_R_Repeat",
        "OB_InAndOut_L","OB_InAndOut_R","OB_InAndOut_L_Repeat","OB_InAndOut_R_Repeat"
    };
    if (Uses(Clip) || SigMoves::StickTake(Clip)) return true;
    for (FName Take : Transfers) if (Clip==Take) return true;
    return false;
}

// The first stick catch can return or launch. Keep the authored displacement
// at that fork and at the end, but put the fastest part after each plant.
inline float StickProgress(const FMoveTiming& D,float Age)
{
    const float Split=D.ChainCancelEndS;
    if (Split<=0 || Split>=D.BreakResolveS) return D.Progress(Age);
    const float A=Age<Split ? 0.f : Split;
    const float B=Age<Split ? Split : D.BreakResolveS;
    const float T=FMath::Clamp((Age-A)/(B-A),0.f,1.f);
    return FMath::Lerp(D.Progress(A),D.Progress(B),T*(.55f+.45f*T*T*T));
}

// Signed travel along the requested exit. Sink away from the drive, then
// accelerate out of the plant and carry speed across the last sample. The
// area under the ramp and cruise is exactly one authored stride.
inline float Progress(float U)
{
    constexpr float Plant=.5f, Ramp=.32f, Load=.16f;
    if (U<=Plant) return -Load*FMath::SmoothStep(.18f,Plant,U);
    const float T=U-Plant;
    const float Top=(1+Load)/(1-Plant-.5f*Ramp);
    return -Load+Top*(T<Ramp ? .5f*T*T/Ramp : T-.5f*Ramp);
}

// Integrate the incoming momentum separately so a standing move gains
// no extra travel. Re-evaluating a shorter prediction step is additive.
inline float Approach(float Age)
{
    constexpr float Brake=.20f;
    const float T=FMath::Clamp(Age,0.f,Brake);
    return T*(1-.5f*T/Brake);
}

inline void Install(FCourtRules& Rules)
{
    for (auto& Pair : Rules.MoveTiming)
    {
        if (!Uses(Pair.Key)) continue;
        auto& D=Pair.Value;
        constexpr float DurationS=57.f/60.f;
        const float Scale=DurationS/D.DurationS;
        for (float* Marker : {&D.DurationS,&D.GatherS,&D.SetupBounceS,&D.FumbleS,&D.SellS,&D.BiteAtS,
             &D.ChainCancelStartS,&D.ChainCancelEndS,&D.BreakResolveS,
             &D.FirstExposureSStart,&D.FirstExposureSEnd,&D.RepeatExposureSStart,&D.RepeatExposureSEnd})
            *Marker*=Scale;
        // A link has already played the first part of its destination.
        for (auto& E : Rules.HandleBranches)
            if (E.Value.Destination==Pair.Key) E.Value.ResumeS*=Scale;
        for (int N=0; N<D.Root.Num() && D.Root.Num()>1; ++N)
            D.Root[N]=V2(Progress(float(N)/(D.Root.Num()-1)),0);
    }
}
}
