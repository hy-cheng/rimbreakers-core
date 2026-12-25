#pragma once
#include "CoreMinimal.h"

struct FMatch;
struct FCommands;

namespace TripleThreat
{
enum class EMove : uint8 { None, Catch, Settle, Jab, Pump, BlowBy, Rip, Shoot, Pass, Retreat };

struct FRules
{
    float PerimeterM=5.5f;
    float StandingMps=1.f, VisibleS=.30f;
    float HighHandle=75.f;
    float HighUse=0.84f;
    float LowUse=0.09f;
    float ReadUse=0.55f;
    float SettleS=0.46f;
    float MaxReadS=0.90f;
    // AI sizing-up time is separate from the physical catch/strip window.
    static constexpr float TrioReadMinS=1.2f, TrioReadMaxS=2.2f, QuickClockS=5.f;
    float PumpS=0.29f;
    float JabS=0.29f;
    float ReadS=0.1f;
    float ChainChance=0.37f;
    float RangeFloor=51.f;
    float RangeFull=78.f;
    float DeepPenaltyPerM=12.f;
    float PumpChance=0.53f;
    float DisciplineGuard=70.f;
    float DisciplineSlope=1.3f;
    float StancePenalty=5.f;
    float SpentBonus=9.f;
    float FakeQuality=0.80f;
    float TimingBonus=0.05f;
    float RepeatScale=0.55f;
    float WindowMinS=0.35f;
    float WindowMaxS=0.6f;
    float SagM=0.34f;
    float RetreatS=0.46f;
    float DriveS=0.74f;
    float ShoulderS=0.23f;
    float ShoulderBias=0.72f;
    float LaunchFraction=1.f;
    float LungeM=0.96f;
    void Load();
};

struct FState
{
    EMove Move=EMove::None;
    int Mark=-1, Side=1, Fakes=0;
    float Age=0, InitialGap=0;
    bool Rolled=false, Bit=false, Past=false;
    float WaitS=0, StartS=0, NextLookS=0;
    bool TryFake=true;
    FVector2D PopStride=FVector2D::ZeroVector;
    bool Holding() const { return Move==EMove::Settle || Move==EMove::Jab || Move==EMove::Pump; }
};

EMove Choose(const FMatch& M,int I,FCommands& Exit,bool* CanSettle=nullptr, float* ShotHold=nullptr);
const TCHAR* Label(EMove Move);
bool Guarded(const FMatch& M,int I);
float Threat(const FMatch& M,int I);
bool Resolve(FMatch& M,int I,FCommands& Command,float Dt);
#if WITH_EDITOR
void Practice(FMatch& M,int I,FCommands& Command);
#endif
}
