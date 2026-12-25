#pragma once
#include "CoreMinimal.h"
#include "DefensiveContact.h"

enum class EScreenResult : uint8 { Over, Under, Caught, LaidOut };

struct FBowlRules
{
#if WITH_EDITOR
    bool ContactDrill=false;
#endif
    float CheckM=1.2f;
    float CheckReleaseM=1.45f;
    float CheckViewDeg=90.0f;
    float CheckSetS=0.2f;
    float CheckChance=0.8f;
    float CheckMinS=0.6f;
    float CheckMaxS=1.4f;
    float CheckRestMinS=0.8f;
    float CheckRestMaxS=1.8f;
    float CheckInS=0.12f;
    float CheckOutS=0.15f;
    float CheckPlantS=0.133333f;
    float JamContactS=0.2f;
    float JamEndS=0.366667f;
    float JoltEndS=0.5f;
    float LateReachEndS=0.633333f;
    float JamRangeM=1.2f;
    float JamPathDot=0.3f;
    float JamSpeedScale=0.6f;
    float JamSlowS=0.3f;
    float JamMinDeg=15.0f;
    float JamMaxDeg=25.0f;
    float JamRecoveryS=0.15f;
    float JamCost=6.0f;
    float JamRestS=2.0f;
    float JamCutMps=1.5f;
    float JamRimDot=0.5f;
    float JamSideDot=0.8f;
    float CheckHipM=0.95f;
    float CheckOffsetM=0.13f;
    float JamChestM=1.28f;
    float JamSpreadM=0.15f;
    float JamLeanDeg=12.0f;
    float BowlPowerGap=10.0f;
    float BowlClosingMps=3.5f;
    float DriveBase=0.42f;
    float DriveSlope=0.016f, DriveSlopeTrio=0.011f; // per Handle-Guard point; 3v3 ordinary drives use Trio
    float DrivePace=0.005f;
    float MoveBonus=0.12f;
    float RecoverBonus=0.20f;
    float LockChance=0.015f;
    float MinClosingMps=0.35f;
    float FullSpeedMps=7.0f;
    float SpeedWeight=0.7f;
    float PowerPerPoint=0.006f;
    float TurboScale=1.25f;
    float MinStumbleS=0.35f;
    float MaxStumbleS=0.9f;
    float MinKeep=0.6f;
    float MaxKeep=0.85f;
    float SlowS=0.3f;
    float WeakStumbleS=0.45f;
    float WeakKeep=0.69f;
    float SideTravelM=0.86f;
    float PushS=0.22f;
    float ScreenPower=1.0f;
    float ScreenGuard=0.6f;
    float ScreenDefensePower=0.4f;
    float HardCost=15.0f;
    float FightCost=10.0f;
    float HardBonus=16.0f;
    float FightBonus=12.0f;
    float Awareness=8.0f;
    float ScreenViewDeg=60.f, CallRangeM=4.f;
    float EscapeEdge=-12.0f;
    float FlatEdge=45.0f;
    float PeakEdge=60.0f;
    float CaughtMinS=0.5f;
    float CaughtMaxS=0.9f;
    float FlatMinS=1.2f;
    float FlatMaxS=1.6f;
    float SlipS=0.34f;
    float ScreenClearM=1.25f;
    float FallFraction=0.33f;
    float RiseFraction=0.55f;
    void Load();
};

struct FBowlState
{
    FDefensiveTouch Touch;
    // One shoulder read per approach, stored on the defender so help has its own read.
    int Driver=-1, DriveId=-1, BowledBy=-1;
    uint32 Drives=0;
    bool Resolved=false, Recovering=false, Locked=false;
    float Shoulder=0;
    float SlowLeft=0, Keep=1, CarryMps=0, StumbleSpan=0, PushLeft=0;
    FVector2D Travel{};
    FName ImpactClip;
    FVector2D ImpactAxis{};
    float ImpactSpan=0, ImpactLeft=0;
    uint32 ImpactCount=0;
    bool MirrorImpact=false;
    bool BlindScreen=false;
    bool TurboHeld=false, ScreenCalled=false, GoUnder=false, HardScreen=false;
    int ScreenBy=-1, ScreenId=-1;
    float ScreenLeft=0, ScreenSpan=0, HardLeft=0;
    EScreenResult ScreenResult=EScreenResult::Over;
};
