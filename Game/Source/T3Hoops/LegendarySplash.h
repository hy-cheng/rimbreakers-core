#pragma once
#include "CoreMinimal.h"

// Presentation time is independent of the simulation freeze and time dilation.
struct FLegendarySplash
{
    int32 Athlete=INDEX_NONE;
    float Phase=1, Duration=1;
    bool Active() const { return Phase<1 && Athlete!=INDEX_NONE; }
    static FString ArtPath(FName HeroId);
    bool Start(const struct FMatch& Game,int32 Index);
    void Tick(float Delta)
    {
        Phase=FMath::Min(1.f,Phase+Delta/Duration);
        if (Phase>=1.f-UE_KINDA_SMALL_NUMBER) Phase=1;
    }
    float Hold() const { return FMath::Clamp((Phase-.15f)/.70f,0.f,1.f); }
    float Strength() const { return FMath::SmoothStep(0.f,.15f,FMath::Min(Phase,1-Phase)); }
    float Slash() const { return (Phase<.5f ? -1 : 1)*(1-Strength()); }
    float Zoom() const { return 1+.15f*(1-FMath::SmoothStep(.15f,.29f,Phase)); }
};
