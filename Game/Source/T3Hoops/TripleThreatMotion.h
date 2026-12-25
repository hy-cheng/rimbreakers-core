#pragma once
#include "Match.h"

// Cumulative metres at 30 Hz from TimingV2/TripleThreat/profiles.json.
// Locked takes are sampled in the same phase as the presentation clock.
// The Go take contains a second jab. Enter at its hold to attack immediately.
namespace TripleThreatMotion
{
constexpr double Jab[] = { 0, 0, 0.01, 0.04, 0.09, 0.16, 0.24, 0.32, 0.39, 0.44, 0.47, 0.48, 0.48, 0.48, 0.48 };
constexpr double Return[] = { 0, -0.01, -0.04, -0.09, -0.16, -0.24, -0.32, -0.39, -0.44, -0.47, -0.48 };
constexpr double Jump[] = { 0, 0, 0, 0.01, 0.04, 0.09, 0.15, 0.21, 0.27, 0.33, 0.39, 0.45, 0.51, 0.57, 0.63, 0.69, 0.75 };
constexpr double Land[] = { 0, 0.06, 0.12, 0.17, 0.2, 0.21, 0.21, 0.21, 0.21, 0.21, 0.21, 0.21 };
constexpr double Reset[] = { 0, 0, 0, 0, 0, 0.012, 0.048, 0.108, 0.192, 0.288, 0.384, 0.48, 0.576, 0.672, 0.768, 0.864, 0.948, 1.008, 1.044, 1.056, 1.056, 1.056, 1.056, 1.056 };
constexpr double Go[] = { 0, 0.011667, 0.046667, 0.105, 0.175, 0.245, 0.315, 0.385, 0.455, 0.525, 0.595, 0.665, 0.735, 0.805, 0.875 };

template<int N>
inline double At(const double (&Track)[N],float Phase)
{
    const float Frame=FMath::Clamp(Phase,0.f,1.f)*(N-1);
    const int K=FMath::Min(N-2,FMath::FloorToInt(Frame));
    return FMath::Lerp(Track[K],Track[K+1],Frame-K);
}

inline FVector Reaction(const FHooper::FBite& B,const FDefenderReaction& D,float Age)
{
    const float Into=Age/D.RecoverStart;
    const float Out=(Age-D.RecoverStart)/(D.RecoverEnd-D.RecoverStart);
    if (B.Lunge>0)
        return FVector(0,(At(Jump,Into)+At(Land,Out))*B.Lunge/.96,0);
    const double Offset=(At(Jab,Into)+At(Return,Out))*B.Scale;
    return FVector(Offset*B.CatchSide,Offset*(.07/.48),0);
}

// The take limits the requested pace. Acceleration and braking still
// come from Motor, even on the first step after a successful jab.
inline void LimitTarget(const FMatch& M,float Dt,V2& Target)
{
    const auto& S=M.ThreatState;
    const auto& R=M.ThreatRules;
    if (Dt<=0) return;
    if (S.Move==TripleThreat::EMove::Retreat)
    {
        const double StepM=At(Reset,(S.Age+Dt)/R.RetreatS)-At(Reset,S.Age/R.RetreatS);
        Target=Target.GetClampedToMaxSize(StepM/Dt);
    }
    else if (S.Move==TripleThreat::EMove::BlowBy && S.Age+Dt<=R.ShoulderS)
    {
        const double StepM=At(Go,(S.Age+Dt)/R.ShoulderS)-At(Go,S.Age/R.ShoulderS);
        Target=Target.GetClampedToMaxSize(StepM/Dt*R.LaunchFraction);
    }
}
}
