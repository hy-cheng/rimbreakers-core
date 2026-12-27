#pragma once
#include "CoreMinimal.h"

struct FMatch;
struct FPassSpill;
namespace LooseRace
{
    constexpr double RimRadius=.315, ContactRadius=.135;
    bool Advance(const FMatch& M,FPassSpill& Flight,FVector2D& Ball,float& Z,float Dt);
    FVector2D Pursuit(const FMatch& M);
    void Launch(FMatch& M,FVector Exit);
}
