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

// A brace has a low every ~35 ticks at 60 Hz. A committed first
// step or a tight moving handle takes ~25-29. Blend by actual range,
// preserving a clear walk and the separate authored handle clock.
inline float DriveRate(float Speed,float Range,float Launch)
{
    const float Close=1.f-FMath::SmoothStep(1.25f,float(PressureRangeM),Range);
    const float Run=FMath::SmoothStep(TravelBands::Get().WalkEnd,4.5f,Speed);
    const float Open=FMath::Lerp(TravelRate(Speed),1.9f+.15f*TravelBands::Get().Sprint(Speed),Run);
    const float Tight=FMath::Lerp(60.f/35,2.35f,FMath::SmoothStep(.3f,3.8f,Speed));
    const float Travel=FMath::Lerp(Open,Tight,Close);
    return FMath::Lerp(Travel,FMath::Max(Travel,2.25f),Launch);
}

// Floor at zero. Both arms have time to meet in front on a transfer.
// From and To stay latched from one palm contact to the next.
struct FBeat
{
    float Phase=.5f;
    bool From=false, To=false;
    float Hz=0;
    void Advance(float Dt,float Speed,bool DesiredLeft,bool& Left)
    {
        AdvanceAtRate(Dt,TravelRate(Speed),DesiredLeft,Left);
    }
    void AdvanceAtRate(float Dt,float RateHz,bool DesiredLeft,bool& Left)
    {
        Hz=RateHz;
        const float Old=Phase;
        Phase=FMath::Frac(Phase+Dt*Hz);
        if (Old<.5f && Phase>=.5f)
        {
            From=Left;
            To=DesiredLeft;
        }
        if (Phase<Old) Left=To;
    }
    // Arrive high for the gather without restarting a split at the palm.
    // The fractional first cycle is the part still owed to the live ball.
    float RateToGather(float Seconds) const
    {
        const float Owed=.5f-Phase;
        const int Cycles=FMath::RoundToInt(2.6f*Seconds-Owed);
        return (Cycles+Owed)/Seconds;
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

// Steering may change at any time. Once a ball leaves the hand it
// belongs to one stroke, including the entire rise on the other side.
struct FTurn
{
    enum EMove { None, Load, Split, Retreat, BackSplit };
    EMove Move=None;
    FVector2D Line{};
    double Sweep=0;
    float Neutral=0;
    bool Low=false, Left=false, Keep=false;

    bool Active() const { return Move!=None; }
    bool Started() const { return Move!=None && Move!=Load; }

    bool Received(float Phase)
    {
        if (Phase<.36f) Low=true;
        return (Move==Load || Low) && Phase>=.36f && Phase<=.64f;
    }

    // A rolling thumbstick may describe a decisive cut in several small
    // samples. Compare against the approach without lagging the input itself.
    void Track(const FVector2D& Next,float Dt)
    {
        if (Line.IsNearlyZero() || (Line|Next)<.86) Line=Next;
        else Line=(Line+(Next-Line)*(1.-FMath::Exp(-8.*Dt))).GetSafeNormal();
    }

    // Return true while gathering over the old post. A new direction is
    // sampled on receipt, so a quick flick never launches a stale drive.
    bool Read(FVector2D Stick,FVector2D Forward,bool Close,const FBeat& Beat,bool Palm,float Dt)
    {
        const bool Held=Stick.SizeSquared()>=.24*.24;
        const FVector2D Next=Held ? Stick.GetSafeNormal() : FVector2D::ZeroVector;
        Neutral=Held ? 0 : Neutral+Dt;
        const bool Grip=Beat.Phase>=.36f && Beat.Phase<=.64f;
        const bool Turn=Held && !Line.IsNearlyZero() && (Next|Line)<.86;
        if (Started())
        {
            if (!Received(Beat.Phase))
            {
                // The drive follows the current stroke. A new steer
                // checks that stride but cannot reverse the live transfer.
                if (Turn) return true;
                // A smooth pull can cross the angle gate mid-release.
                // Treat its continuous downswing as one cut across +/-180.
                if (Held && !Low && Beat.Phase<.86f && (Line^Next)*Sweep>0) Line=Next;
                else if (Held) Track(Next,Dt);
                return false;
            }
            Move=None;
        }
        if (!Held)
        {
            Move=None;
            if (Neutral>.20f) { Line={}; Keep=false; }
            return false;
        }
        if (!Close && Move!=Load) Keep=false;
        if ((Turn || (Line.IsNearlyZero() && (Next|Forward)<-.48)) && (Close || Move==Load))
        {
            if (!Grip)
            {
                Move=Load;
                return true;
            }
            const bool Back=(Next|Forward)<-.48;
            Move=!Back ? Split : FMath::Abs(Next^Forward)<.32 ? Retreat : BackSplit;
            Left=Move==Retreat ? Palm : !Palm;
            Keep=true;
            Low=false;
            Sweep=Line^Next;
            Line=Next;
            return false;
        }
        Move=None;
        Track(Next,Dt);
        return false;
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
