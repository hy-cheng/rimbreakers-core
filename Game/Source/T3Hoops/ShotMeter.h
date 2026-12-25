#pragma once
#include "ShotOpenness.h"

namespace ShotMeter
{
    constexpr bool DebugDefault(bool Shipping,bool TestMatch) { return !Shipping || TestMatch; }

    // Anchor the halo to the first visible projection in this view. Its centre
    // still follows the ball, including the short post-release feedback.
    struct FHaloSize
    {
        int Shooter=INDEX_NONE;
        bool Behind=false;
        double Radius=0;
        double Read(int I,bool BehindPlay,double Projected)
        {
            if (Shooter!=I || Behind!=BehindPlay)
            {
                Shooter=I;
                Behind=BehindPlay;
                Radius=Projected;
            }
            return Radius;
        }
        void Reset() { Shooter=INDEX_NONE; }
    };

    constexpr double Reach(double BallRadius) { return 1.75*BallRadius; }
    inline float Opacity(float Fraction,float Peak)
    {
        return Peak*(1-FMath::SmoothStep(0.f,1.f,Fraction));
    }
    enum class EGlow : uint8 { Red, Yellow, Green };

    inline EGlow HoldGlow(const ShotOpenness::FWindows& W,float Elapsed)
    {
        const float Score=ShotOpenness::TimingPct(W,Elapsed-W.TargetS);
        return Score>0 ? EGlow::Green : Score==0 ? EGlow::Yellow : EGlow::Red;
    }

    inline EGlow ReleaseGlow(FShotGrade::EBand Band)
    {
        return Band==FShotGrade::EBand::Perfect ? EGlow::Green :
            Band==FShotGrade::EBand::Good ? EGlow::Yellow : EGlow::Red;
    }

    inline FColor Ink(EGlow Glow)
    {
        return Glow==EGlow::Green ? FColor(111,255,194) :
            Glow==EGlow::Yellow ? FColor(255,222,68) : FColor(255,51,85);
    }

    inline FString Describe(const FMatch& Game,int I,const FShotGrade& Grade,const ShotOpenness::FRead& Open)
    {
        using namespace ShotOpenness;
        const TCHAR* Kind=Game.HookFlight ? TEXT("HOOK") : Game.Floater ? TEXT("FLOATER") :
            Game.Scoop ? TEXT("LAYUP") : Game.Fading ? TEXT("FADE") :
            Game.A[I].Finish==EFinish::StepBack ? TEXT("STEPBACK") :
            Game.Points==3 ? TEXT("THREE") : TEXT("JUMPER");
        const TCHAR* Space=Open.Band==EBand::WideOpen ? TEXT("WIDE OPEN") :
            Open.Band==EBand::OpenIsh ? TEXT("OPEN-ISH") : TEXT("CONTESTED");
        // Match the Scout grade's precision, keeping whole percentages compact.
        FString Percent=FString::Printf(TEXT("%.1f"),Game.ChancePct);
        Percent.RemoveFromEnd(TEXT(".0"));
        FString Line=FString::Printf(TEXT("%s %.1f m \u00b7 %s%% \u00b7 %s"),Kind,Game.Distance,*Percent,Space);
        if (Open.WideOpen) Line+=FString::Printf(TEXT(" +%.0f"),WideOpenPct);
        if (Game.IsPlayer(Open.Defender))
            Line+=FString::Printf(TEXT(" (%s %.1f m, hand %s)"),*HeroUI::DisplayName(Game.Data[Open.Defender],false),
                Open.GapM,Open.HandUp ? TEXT("up") : TEXT("down"));
        if (Open.Earned && Open.EarnedSource && *Open.EarnedSource)
            Line+=FString::Printf(TEXT(" (%s)"),Open.EarnedSource);
        if (Grade.Band!=FShotGrade::EBand::Untimed)
        {
            const TCHAR* Label=Grade.Band==FShotGrade::EBand::Perfect ? TEXT("GREEN (PERFECT)") :
                Grade.Band==FShotGrade::EBand::Good ? TEXT("GOOD") :
                Grade.Band==FShotGrade::EBand::Early ? TEXT("RED (EARLY)") : TEXT("RED (LATE)");
            Line+=FString::Printf(TEXT(" \u00b7 %s \u00b7 GREEN \u00b1%d ms"),Label,
                FMath::RoundToInt(Open.Release.GreenS*1000));
        }
        return Line;
    }
}
