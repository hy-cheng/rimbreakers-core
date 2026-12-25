#pragma once
#include "Match.h"

// The shot motor owns the release tick. The ability pose owns the ball
// before it, including the two finishes whose Shot phase starts early.
namespace AbilityGrip
{
enum class EHand : uint8 { None, Right, Left, Helper };

inline bool Signature(const FHooper& P) { return P.Comet || P.FloatShot || P.Hook; }

inline float Gather(const FMatch& M,int I,float Release)
{
    const auto& P=M.A[I];
    if (P.Hook) return FMath::Max(0.f,Release-P.Wind);
    return Release*FMath::Min(1.f,P.Hold/FMath::Max(.001f,M.ShotTarget(I)));
}

inline EHand Hand(const FMatch& M)
{
    if (!M.IsPlayer(M.Owner) || M.StopLeft) return EHand::None;
    const auto& P=M.A[M.Owner];
    if (M.Phase==EPlay::Carry)
    {
        if (Signature(P) || P.Margin) return EHand::Right;
        if (P.ReadTimer>0 && P.Hold && !P.Lay) return EHand::Helper;
    }
    if ((M.Phase==EPlay::Tell || (M.Ultimate && M.Phase==EPlay::Shot)) && M.Caller==M.Owner)
    {
        const auto& D=M.Data[M.Owner];
        const bool Tell=M.Phase==EPlay::Tell;
        if (D.UltimatePrimary=="ApexThree" && (Tell || M.Elapsed<M.Duration-D.UltimateFlightS+D.UltimateApexReleaseS))
            return Tell && M.Elapsed<.6f ? EHand::Right : EHand::Left;
        if (D.UltimatePrimary=="DoubleSpinFade" && (Tell || M.Elapsed+D.UltimateTellS<D.UltimateTiming.BallRelease))
            return EHand::Helper;
    }
    return EHand::None;
}

// The attachment bones are at the palm. Project the centre one ball
// radius along the authored grip direction, even on a scaled mesh.
inline FVector Center(FVector Palm,FVector Guide)
{
    return Palm+(Guide-Palm).GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector)*CarryBounce::RadiusCm;
}
}
