#pragma once
#include "Match.h"

// A normal shot with the backdown still engaged always leaves the same
// way. Turbo and stick direction cannot replace this pivot with a drive.
namespace PostShot
{
struct FExit
{
    bool Hook;
    float TurnS;
};

inline FExit Resolve(const FMatch& M, int I, double Range, V2 In)
{
    if (Range<=M.PostRules.HookM && !(M.SeatRules[I].ForceFade && !M.Ultimate))
        return {true,0};
    const auto& P=M.A[I];
    if (!P.Post.Backing()) return {false,0};
    const double Degrees=FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(P.Face^In,P.Face|In)));
    return {false,FMath::CeilToInt(Degrees*60./FMath::Max(1.,M.TurnRate(I)))/60.f};
}
}
