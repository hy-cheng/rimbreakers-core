#pragma once
#include "CoreMinimal.h"

struct FMatch;
struct FPassSpill;
namespace LooseRace
{
    constexpr double RimRadius=.315, ContactRadius=.135;
    // Short misses bounce up more steeply than long ones.
    inline double CaromPop(double DistanceM) { return FMath::Clamp(3.3-.5*DistanceM,1.6,3.); }
    bool Advance(const FMatch& M,FPassSpill& Flight,FVector2D& Ball,float& Z,float Dt);
    FVector2D Pursuit(const FMatch& M);
    // Preserve existing flight across a loss of control.
    void ContinueFlight(FMatch& M,FVector Velocity);
    void Launch(FMatch& M,FVector Exit);
}
