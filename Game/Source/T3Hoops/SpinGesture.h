#pragma once
#include "CoreMinimal.h"

struct FCommands;
struct FCourtRules;

// Both input backends deliver screen coordinates, positive Y down.
struct FSpinGesture
{
    FVector2D First{}, Previous{};
    double Age=0, NeutralAge=0, Arc=0, Peak=0;
    bool Sweeping=false, Latched=false;
    void Sample(const FCourtRules& Rules,FVector2D Stick,float Dt,bool Keyboard,FCommands& Out);
};
