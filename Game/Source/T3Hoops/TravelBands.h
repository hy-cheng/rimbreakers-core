#pragma once
#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"

namespace TravelBands
{
// Shared by the sim presentation clock and the animation proxy. Read once,
// in metres per second, independently of player speed or controller device.
struct FProfile
{
    float WalkEnd=1.8f, JogStart=2.4f, JogEnd=3.1f, RunStart=4.5f, SprintStart=5.85f;

    float Walk(float Speed) const
    {
        return FMath::SmoothStep(.25f,.8f,Speed)*(1-FMath::SmoothStep(WalkEnd,JogStart,Speed));
    }
    float Run(float Speed) const { return FMath::SmoothStep(JogEnd,RunStart,Speed); }
    float Sprint(float Speed) const { return FMath::SmoothStep(RunStart,SprintStart,Speed); }
};

inline const FProfile& Get()
{
    static const FProfile Profile=[] {
        FProfile P;
        auto Load=[](const TCHAR* Key,float& Value) {
            GConfig->GetFloat(TEXT("TravelAnimation"),Key,Value,GGameIni);
        };
        Load(TEXT("WalkEnd"),P.WalkEnd);
        Load(TEXT("JogStart"),P.JogStart);
        Load(TEXT("JogEnd"),P.JogEnd);
        Load(TEXT("RunStart"),P.RunStart);
        Load(TEXT("SprintStart"),P.SprintStart);
        return .8f<P.WalkEnd && P.WalkEnd<P.JogStart && P.JogStart<=P.JogEnd &&
            P.JogEnd<P.RunStart && P.RunStart<P.SprintStart ? P : FProfile{};
    }();
    return Profile;
}
}
