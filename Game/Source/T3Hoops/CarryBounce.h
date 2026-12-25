#pragma once
#include "CoreMinimal.h"
#include "TravelBands.h"

namespace CarryBounce
{
// ACourtHUD draws the 100 cm engine sphere at .27 scale.
constexpr double RadiusCm=13.5;

// For the player, a cut always wins. Keep the last hand when stopped or
// travelling straight and let FBeat commit the change on the next release.
inline bool TravelLeft(bool Left,double LateralSpeed,double ForwardSpeed)
{
    return FMath::Abs(LateralSpeed)>FMath::Max(.25,.2*FMath::Abs(ForwardSpeed)) ? LateralSpeed<0 : Left;
}

// CPU ball handlers also read the defender before releasing the bounce.
constexpr double PressureRangeM=2.2;
inline bool ChooseLeft(bool Left,double LateralSpeed,double MarkSide,double Range,double ForwardSpeed)
{
    if (Range<PressureRangeM && FMath::Abs(MarkSide)>.18) return MarkSide>0;
    if (FMath::Abs(LateralSpeed)>FMath::Max(.65,.2*ForwardSpeed)) return LateralSpeed<0;
    return Left;
}

inline bool Shielded(bool Left,double Side)
{
    return (Left ? Side : -Side)>.42;
}

// Reviews/Anim/DRIBBLE_REF.md. The two steady drives are 19 and
// 16 frames at 30 Hz. Idle and walk are review targets.
inline float Rate(float Speed)
{
    const float Jog=FMath::SmoothStep(1.5f,4.f,Speed);
    const float Sprint=FMath::SmoothStep(4.f,7.f,Speed);
    return FMath::Lerp(FMath::Lerp(1.2f,30.f/19,Jog),30.f/16,Sprint);
}

// Keep authored tricks on their own source rates. During ordinary travel
// the low point marks the same foot once per complete walking cycle.
inline float TravelRate(float Speed)
{
    const float WalkHz=FMath::Lerp(1.05f,1.18f,FMath::SmoothStep(.8f,1.6f,Speed));
    return FMath::Lerp(Rate(Speed),WalkHz,TravelBands::Get().Walk(Speed));
}

// Floor at zero. Both arms have time to meet in front on a transfer.
// From and To stay latched from one palm contact to the next.
struct FBeat
{
    float Phase=.5f;
    bool From=false, To=false;
    void Advance(float Dt,float Speed,bool DesiredLeft,bool& Left)
    {
        const float Old=Phase;
        Phase=FMath::Frac(Phase+Dt*TravelRate(Speed));
        if (Old<.5f && Phase>=.5f)
        {
            From=Left;
            To=DesiredLeft;
        }
        if (Phase<Old) Left=To;
    }
    float Transfer() const
    {
        const float T=Phase>=.5f ? Phase-1 : Phase;
        return FMath::SmoothStep(-.30f,.30f,T);
    }
    float LeftWeight() const
    {
        return FMath::Lerp(float(From),float(To),Transfer());
    }
    float Push() const
    {
        return .5f+.5f*FMath::Cos(2*PI*(Phase-.045f));
    }
    FVector Center(const FVector& RightPalm,const FVector& LeftPalm) const
    {
        FVector Ball=FMath::Lerp(RightPalm,LeftPalm,LeftWeight());
        Ball.Z-=RadiusCm;
        // Attachment lasts through the start of the downstroke. After
        // release, separation grows quadratically up to court impact.
        const double Flight=FMath::Max(0.,(FMath::Abs(Phase-.5)-.14)/.36);
        Ball.Z=FMath::Lerp(Ball.Z,RadiusCm,Flight*Flight);
        return Ball;
    }
};

// Solve only the arm chain. The torso and shoulder come from the final
// locomotion pose. Preserve both bone lengths on short or extended rigs.
inline void Reach(FTransform& Upper,FTransform& Lower,FTransform& Hand,
                  const FVector& Target,const FVector& ElbowPole,const FVector& Fingers)
{
    const FVector A=Upper.GetLocation(), B=Lower.GetLocation(), C=Hand.GetLocation();
    const double U=(B-A).Size(), V=(C-B).Size();
    const FVector Axis=(Target-A).GetSafeNormal();
    const FVector Pole=FVector::VectorPlaneProject(ElbowPole,Axis).GetSafeNormal();
    if (U<1 || V<1 || Axis.IsNearlyZero() || Pole.IsNearlyZero()) return;
    const double D=FMath::Clamp((Target-A).Size(),FMath::Abs(U-V)+.01,U+V-.01);
    const double Along=(U*U-V*V+D*D)/(2*D);
    const FVector Joint=A+Axis*Along+Pole*FMath::Sqrt(FMath::Max(0.,U*U-Along*Along));
    const FVector Wrist=A+Axis*D;
    Upper.SetRotation(FQuat::FindBetweenVectors(B-A,Joint-A)*Upper.GetRotation());
    Lower.SetRotation(FQuat::FindBetweenVectors(C-B,Wrist-Joint)*Lower.GetRotation());
    Lower.SetLocation(Joint);
    Hand.SetLocation(Wrist);
    Hand.SetRotation(FQuat::FindBetweenVectors(Fingers,FVector(0,1,-.12))*Hand.GetRotation());
}
}
