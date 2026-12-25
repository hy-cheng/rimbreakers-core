#pragma once
#include "CoreMinimal.h"

struct FSkillBanners
{
    static constexpr float Enter=.16f, Hold=1.4f, Exit=.12f, Life=Enter+Hold+Exit;
    struct FSlot
    {
        int Hero=-1;
        float Start=-100;
        bool Visible(float Now) const { return Hero>=0 && Now>=Start && Now<Start+Life; }
        bool Held(float Now) const { return Hero>=0 && Now>=Start+Enter && Now<Start+Enter+Hold; }
    };
    FSlot Slots[2][2];

    void Activate(int Hero, bool Ultimate, float Now, int TeamSize=2)
    {
        if (Ultimate || Hero<0 || Hero>=2*TeamSize) return;
        auto& Pair=Slots[Hero/TeamSize];
        if (!Pair[0].Visible(Now) || Pair[1].Visible(Now)) Pair[0]=Pair[1];
        Pair[Pair[0].Visible(Now) ? 1 : 0]={Hero,Now};
    }

    static float Slide(float Seconds)
    {
        if (Seconds<.12f) return FMath::Lerp(20.f,-632.f,FMath::Square(1-Seconds/.12f));
        if (Seconds<Enter) return 20*(1-FMath::SmoothStep(.12f,Enter,Seconds));
        return -632*FMath::Square(FMath::Clamp((Seconds-Enter-Hold)/Exit,0.f,1.f));
    }

    static float Lift(float BallFromEdge, float BallFromFloor, float ComicHeight, bool Stacked)
    {
        const bool Corner=BallFromEdge<665 && BallFromFloor<(Stacked ? 342 : 195);
        // Leave a gutter above the full comic burst, including the exit zoom.
        return FMath::Max(Corner ? 120.f : 0.f, ComicHeight-20.f);
    }
};
