#pragma once
#include "CoreMinimal.h"

struct FPostState
{
    // Packed flags keep the inline match and the Age offset unchanged.
    bool Active:1=false, Armed:1=false, Drop:1=false, Hook:1=false;
    bool PivotOut:1=false; // Backdown handed off to a pressure reaction.
    enum class EStyle : uint8 { Base, Bump, Power, Under, Baseline, Middle, Pump, DropL, DropR };
    EStyle Style=EStyle::Base;
    int8 Contact=-1;
    float Age=0;
    static constexpr float BeatS=.6f;
    bool Backing() const { return Active && !Drop && !Hook; }
    float Impact() const
    {
        const float Phase=Age-BeatS*int(Age/BeatS);
        return FMath::Max(0.f,1.f-FMath::Abs(Phase-.34f)/.20f);
    }
};

static_assert(sizeof(FPostState)==8);

struct FPostRules
{
    void Load();
    float RangeM=0;
    float MarkM=0;
    float StopM=0;
    float BaseMps=0;
    float PerPowerMps=0;
    float MinMps=0;
    float MaxMps=0;
    float BackDot=0;
    float StickMin=0;
    float SpinSide=0;
    float DriveDeg=0;
    float DropM=0;
    float DropS=0;
    float HookM=0;
    float HookS=0;
    float FollowS=0;
};
