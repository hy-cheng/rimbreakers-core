#pragma once
#include "CoreMinimal.h"

// Only retain the last visible pips during the fade. Gameplay owns all decay.
struct FHeavyLegsChip
{
    static constexpr float FadeS=.22f;
    int Pips=0;
    float Alpha=0;

    void Update(int Stacks,float Dt)
    {
        if (Stacks>0)
        {
            Pips=Stacks;
            Alpha=1;
        }
        else if (Pips)
        {
            Alpha=FMath::Max(0.f,Alpha-Dt/FadeS);
            if (Alpha==0) Pips=0;
        }
    }
};
