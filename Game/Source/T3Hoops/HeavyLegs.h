#pragma once
#include "CoreMinimal.h"

struct FHeavyLegsRules
{
    float TurboCost=10, IntervalS=3, HeightLoss=.12f, ReachLoss=.12f, TakeoffS=.04f, LandingS=.15f;
    float DriveBonus=.15f, ReservePerStack=50;
    int MaxStacks=3;

    void Load()
    {
        auto Read=[](const TCHAR* Key,float& Value,float Upper)
        {
            GConfig->GetFloat(TEXT("HeavyLegs"),Key,Value,GGameIni);
            Value=FMath::Clamp(Value,0.f,Upper);
        };
        Read(TEXT("TurboCost"),TurboCost,100);
        Read(TEXT("IntervalS"),IntervalS,60);
        IntervalS=FMath::Max(.01f,IntervalS);
        Read(TEXT("HeightLoss"),HeightLoss,1);
        Read(TEXT("ReachLoss"),ReachLoss,1);
        Read(TEXT("TakeoffS"),TakeoffS,1);
        Read(TEXT("LandingS"),LandingS,2);
        Read(TEXT("DriveBonus"),DriveBonus,2);
        Read(TEXT("ReservePerStack"),ReservePerStack,100);
        GConfig->GetInt(TEXT("HeavyLegs"),TEXT("MaxStacks"),MaxStacks,GGameIni);
        MaxStacks=FMath::Clamp(MaxStacks,0,3);
    }
};

// Live is regulation time including dead balls. Lock the jump's load at takeoff
// so a decay boundary cannot change an airborne defender's trajectory.
struct FBlockHistory
{
    float Last=-1;
    int Stacks=0, Load=0;

    int Count(float Live,const FHeavyLegsRules& Rules) const
    {
        if (!Stacks) return 0;
        return FMath::Max(0,Stacks-FMath::FloorToInt(FMath::Max(0.f,Live-Last)/Rules.IntervalS));
    }
    int Next(float Live,const FHeavyLegsRules& Rules) const
    {
        const bool Repeat=Last>=0 && Live-Last<Rules.IntervalS;
        return FMath::Min(Rules.MaxStacks,Count(Live,Rules)+int(Repeat));
    }
    void Jump(float Live,const FHeavyLegsRules& Rules)
    {
        Stacks=Load=Next(Live,Rules);
        Last=Live;
    }
};
