#pragma once
#include "ShotOpenness.h"
#include "ActionBanner.h"

struct FTopGrade
{
    enum class ETier : uint8 { Great, Open, Tough, Bad };
    ETier Tier=ETier::Open;
    bool Layup=false;
    float Started=-100;
    void Release(const FMatch& Game,FShotGrade::EBand Timing,const ShotOpenness::FRead& Read,float Now);
    FString Label() const;
    float Alpha(float Now) const { return FComicPulse::Opacity(Now-Started); }
    // 1920-wide portrait coordinates. Leave space for the counter warning when active.
    static constexpr float CenterY(bool Warning) { return Warning ? 306.f : 156.f; }
    static constexpr float Bottom(bool Warning) { return CenterY(Warning)+27; }
    void Draw(class UCanvas* Canvas,float Now,bool Warning) const;
};
