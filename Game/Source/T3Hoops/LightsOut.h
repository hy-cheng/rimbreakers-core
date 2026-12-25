#pragma once
#include "CoreMinimal.h"

struct FMatch;
namespace LightsOut
{
    // Enter and leave on the moving host. The exchange itself (frames
    // 4 through 10) retains the complete traced two-hand transfer.
    inline double SwitchWeight(double Seconds)
    {
        const double F=Seconds*30.;
        return FMath::SmoothStep(0.,4.,F)*(1.-FMath::SmoothStep(10.,14.,F));
    }
    float RecoveryStart();
    float RecoveryEnd();
    void Follow(FMatch& M,float Before,float Age);
    void Launch(FMatch& M);
    void Seek(FMatch& M,int I,float Time);
    float LocalTime(int Index,float Age,bool Dani=false);
    float Contact(int Index,bool Dani);
    bool DoubleTakeFits(double Distance);
    // Ankle Tax has a Lights Out finish from Distance (Launch would not fall back to the generic dunk).
    bool ShammgodFits(double Distance);
    bool Eligible(int Index,double Distance,bool Dani=false);
    // Root offset of an Ultimate dribble clip from frame 0, attack right and forward metres.
    bool DribbleRoot(FName Clip,bool Forward,double Time,FVector2D& RightForwardM);
}

namespace UltimateTracks
{
    int Defender(const FMatch& M,int I,FVector2D At);
    bool FadeFits(const FMatch& M,int I,FVector2D Start,FVector2D Rim);
    // Double Helix is mid-range only: the share of the authored fade kept so the release
    // lands at least FadeInsideM inside the three-point line (1 = full fade).
    constexpr double FadeInsideM=.5;
    double FadeScale(const FMatch& M,int I,FVector2D Origin,FVector2D Axis,FVector2D Rim);
    // Release point of a Double Helix started at Start, after the clamp.
    FVector2D FadeRelease(const FMatch& M,int I,FVector2D Start,FVector2D Rim);
}
