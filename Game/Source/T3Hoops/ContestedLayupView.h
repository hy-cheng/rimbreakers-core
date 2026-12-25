#pragma once

#include "ContestedLayup.h"
#include "CoreMinimal.h"

namespace ContestedLayup
{
// Zero-based 30 Hz samples in the source. Match owns launch and release.
struct FWindow
{
    ETake Picked;
    const TCHAR* Name;
    int32 Launch, Release;
    bool Left;
};
inline constexpr FWindow Windows[] = {
    {ETake::Reverse, TEXT("OB_CL_Reverse"), 24, 43, true},
    {ETake::Hang,    TEXT("OB_CL_Hang"),     5, 59, false},
    {ETake::Contact, TEXT("OB_CL_Contact"), 14, 23, false},
    {ETake::Scoop,   TEXT("OB_CL_Scoop"),    6, 42, true}
};

struct FLayer
{
    double Time;
    float Weight;
};

inline FLayer Sample(const FWindow& W, float Age, float LaunchS, float ReleaseS, float AfterS)
{
    if (Age<=0)
    {
        const float Tail=FMath::Clamp(AfterS,0.f,.15f);
        return {W.Release/30.+Tail,1.f-FMath::SmoothStep(0.f,.15f,Tail)};
    }
    const float Plant=FMath::Clamp(Age/FMath::Max(.001f,LaunchS),0.f,1.f);
    const float Air=FMath::Clamp((Age-LaunchS)/FMath::Max(.001f,ReleaseS-LaunchS),0.f,1.f);
    const double Frame=W.Launch*Plant+(W.Release-W.Launch)*Air;
    return {Frame/30.,FMath::SmoothStep(0.f,.45f,Plant)};
}
}
