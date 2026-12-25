#pragma once
#include "CoreMinimal.h"
#include "ChargeRules.generated.h"

// Cooked from design/CHARGE.json. No economy defaults in game code.
USTRUCT()
struct FChargeTrack
{
    GENERATED_BODY()
    UPROPERTY() int32 Cost=0;
    UPROPERTY() int32 TeamLimit=0; // zero means uncapped
};

USTRUCT()
struct FChargeRules
{
    GENERATED_BODY()
    UPROPERTY() FChargeTrack Signature;
    UPROPERTY() FChargeTrack Ultimate;
    UPROPERTY() int32 PowerSegments=0;
    UPROPERTY() double PowerScale=0;
    int PowerGain(int Base) const { return int(Base*PowerScale+0.5); }
    UPROPERTY() float AssistWindowS=0;
    UPROPERTY() int32 Make=0;
    UPROPERTY() int32 Assist=0;
    UPROPERTY() int32 Stop=0;
    UPROPERTY() int32 DefensiveBoard=0;
    UPROPERTY() int32 OffensiveBoard=0;
    UPROPERTY() int32 Contest=0;
    UPROPERTY() int32 ScreenAssist=0;
    UPROPERTY() int32 SupportPair=0;
    UPROPERTY() int32 SupportTrio=0;
    UPROPERTY() float RefillMultiplier=1; // float keeps FMatch's layout; quarter steps are exact
    UPROPERTY() int32 FirstTrioMultiplier=1;
    UPROPERTY() int32 FirstTrioByS=0; // 0: no first-use guarantee (19 Dec: about two Ultimates per 3v3 game)
    UPROPERTY() int32 TrioPlay=0;
    UPROPERTY() int32 TrioPlayStartS=0;
    UPROPERTY() int32 TrioPlayRefillMin=0;
    UPROPERTY() double PairScale=1;
    UPROPERTY() double TrioScale=1;
    // Defensive kits come back less often (19 Dec), the same for AI and humans. Defense-archetype Ultimates
    // refill their meter at DefenseAvailability (x0.7) on top of RefillMultiplier. RB skills spent while
    // defending cost Signature.Cost / DefenseSkillAvailability POWER (0.62, 81 POWER: -30% defensive skill
    // activations per defensive possession vs r13, interpolated between r14's 71 and r15's 91).
    UPROPERTY() double DefenseAvailability=1;
    UPROPERTY() double DefenseSkillAvailability=1;
    int32 DefenseSkillCost() const { return int32(Signature.Cost/DefenseSkillAvailability+0.5); }

    double FormatScale(int TeamSize) const { return TeamSize==3 ? TrioScale : PairScale; }
    int32 UltimateGain(int TeamSize,int32 Base,bool Refill=false,bool Defense=false) const
    {
        // 3v3 (19 Dec, studio head: about two Ultimates per game, big moments rather than the bulk of
        // scoring): format scale 0.135, first charge x2 (0.27), refill x1.5 (0.2025; RefillMultiplier is shared
        // with 2v2, which keeps 1.5), no 60 s first-use guarantee.
        // Round once after combining the effort, format, refill and defense multipliers
        // (left to right, as Tools/MeasureBasketball.py charge_audit replays them).
        const int32 First=TeamSize==3 ? FirstTrioMultiplier : 1;
        double Gain=Base*FormatScale(TeamSize)*(Refill ? RefillMultiplier : First);
        if (Refill && Defense) Gain*=DefenseAvailability;
        return int32(FMath::Min(double(Ultimate.Cost),Gain+0.5));
    }

    const FChargeTrack& Track(bool Super) const { return Super ? Ultimate : Signature; }
#if WITH_EDITOR
    bool Import();
#endif
};

template<int Count>
struct TSpecialEconomy
{
    bool Enabled=false;
    int Power[2]{}, Uses[Count][2]{};
    int Blocker=-1, Challenger=-1;
    int RimRunner=-1;
    bool ClearRun=false;
    int Screener=-1;
    float ScreenAt=0;
    float OffBallM[Count]{};
    bool Any=false, Direct=false, PoweredAssist=false;
    int LastAward[Count]{};
    float LastAt[Count]{};
};
