#pragma once
#include "CoreMinimal.h"

struct FMatch;
struct FPassSpill;
namespace LooseRace
{
    constexpr double RimRadius=.315, ContactRadius=.135;
    bool Advance(const FMatch& M,FPassSpill& Flight,FVector2D& Ball,float& Z,float Dt);
    FVector2D Pursuit(const FMatch& M);
    // Preserve existing flight across a loss of control.
    void ContinueFlight(FMatch& M,FVector Velocity);
    void Launch(FMatch& M,FVector Exit);
}
