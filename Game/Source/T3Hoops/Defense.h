#pragma once
#include "CoreMinimal.h"

struct FLockdownRules
{
    void Load();
    float StickRangeM=2.0f;
    float StickGuard=0.0016f;
    float StickPace=0.0012f;
    float StickCap=0.27f;
    float FollowGain=1.0f;
    float BaselineHelp=0.45f;
    float SealCapMps=1.2f;
    float SwingCapMps=1.6f;
    float TurnCapMps=2.0f;
    float SealS=0.15f;
    float SwingS=0.20f;
    FName Def_Seal_L="Def_AngleShow_L";
    FName Def_Seal_R="Def_AngleShow_R";
    FName Def_Swing_L="Def_DropStep_L";
    FName Def_Swing_R="Def_DropStep_R";
    float StopRangeM=2.91f;
    float StopLaneM=0.55f;
    float StopSpeedMps=1.5f;
    float ProtectM=0.8f;
    float RetreatM=1.5f;
    float RedirectM=1.8f;
    float RedirectLaneM=0.7f;
    float ExitStick=0.55f;
    float MinStick=0.35f;
    float SpinPlantCW=23.0f;
    float SpinPlantCCW=22.0f;
    float SpinHz=30.0f;
    FName Cutoff_Decel_L="Cutoff_Decel_L";
    FName RetreatDribble_L="RetreatDribble_L";
    FName Redirect_R_Probe="Redirect_R_Probe";
    FName Redirect_L_Drive="Redirect_L_Drive";
    // EnterM is the shared spot plus reach tolerance, derived on load.
    float EnterM=1.2f;
    float ScoringRangeM=8.f;
    float PoorShooterBelow=60.f;
    TArray<FName> ScoutedDrivers;
    float ExitM=1.8f;
    float EngageM=2.5f;
    float SpotM=0.93f;
    float LaneM=0.62f;
    float SetSpeedMps=1.6f;
    float ShadeM=0.36f;
    float DropM=0.85f;
    float ReleaseDot=0.8f;
    float AssistM=0.56f;
    float ShowM=0.17f;
    float Redirect=0.52f;
    float Brake=0.21f;
    float LockSpotM=.78f;
    float LockSpeedScale=1.2f;
    float LockAccelScale=1.2f;
    float LockFollowM=.38f;
    float LockFineTune=.5f;
    float LockBaseChance=.90f;
    float LockReserveS=.55f;
    float LockBankS=2.f;
    float LockThreatBonus=.15f;
    float LockExposedBonus=.05f;
    float LockLateBonus=.20f;
    float LockHotBonus=.25f;
    float LockLateS=6.0f;
    float LockThreatRating=85.0f;
    float DrainPerS=8.0f;
    float CloseoutCost=6.0f;
    float BlowByCost=20.0f;
    float BurstM=0.55f;
    float BurstS=0.18f;
    float FumbleScale=2.5f;
    float PokeScale=1.5f;
    float SmotherPct=35.0f;
    float MotionMps=0.3f;
    float CloseBrakeM=.7368f, CloseArrivalM=.1f, ShuffleLimit=2.f;
    float ShuffleCapMps=3.f, RunGapM=1.95f, RunLagM=.72f, ResetLagM=.32f;
    FVector2D LimitSlide(FVector2D Face,FVector2D Velocity,bool Paid=false) const;
    FName Def_Stance_Idle="Def_Stance_Idle";
    FName Def_Shuffle_L="Def_Shuffle_L";
    FName Def_Shuffle_R="Def_Shuffle_R";
    FName Def_Closeout="Def_Closeout";
    FName Def_AngleShow_L="Def_AngleShow_L";
    FName Def_AngleShow_R="Def_AngleShow_R";
    FName Def_DropStep="Def_DropStep";
    FName Def_Retreat="Def_Retreat";
    FName Cutoff_Decel="Cutoff_Decel";
    FName BallProtect_L="BallProtect_L";
    FName BallProtect_R="BallProtect_R";
    FName RetreatDribble="RetreatDribble";
    FName Redirect_L="Redirect_L";
    FName Redirect_R="Redirect_R";
};

struct FGuardState
{
    int Handler=-1, RunTarget=-1;
    float PlaybackRate=0;
    bool Assisting=false;
    float SealLeft=0, SwingLeft=0;
    bool Closing=false, Exhausted=false;
    // A pressure request can start on a planted guard. Only moving feet
    // earn the handler a closeout bonus, even on the first assist tick.
    bool MovingCloseout(double Speed,double PlantSpeed) const
    {
        return Closing && Speed>PlantSpeed;
    }
    float Shade=0, CloseRemaining=0, LateralMps=0, ShufflePhase=0;
    float ChaseAge=-1;
    int ChaseSide=0;
    FVector2D ChaseBasis{};
    bool Recovering=false;
    struct FReaction
    {
        FName Clip;
        FVector2D Axis{};
        float Age=0;
        int Threat=-1;
    } Reaction;
    int LastStop=-1, LastContact=-1;
    bool ExitHeld=false;
    // Snapshot the risk at the accepted move, before authored travel separates the pair.
    bool Pressured=false, Burst=false;
};
