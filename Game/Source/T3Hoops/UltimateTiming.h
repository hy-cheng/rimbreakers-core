#pragma once

#include "CoreMinimal.h"
#include "UltimateTiming.generated.h"

// Seconds from clip start (activation for Dani, tell end for Ji-Yeon). Distances are in court metres.
USTRUCT()
struct FUltimateTiming
{
    GENERATED_BODY()
    UPROPERTY() FName Clip;
    UPROPERTY() FName Reaction;
    UPROPERTY() float HalfSpinStart{};
    UPROPERTY() float HalfSpinEnd{};
    UPROPERTY() float Spin1Start{};
    UPROPERTY() float Spin1End{};
    UPROPERTY() float Spin2Start{};
    UPROPERTY() float Spin2End{};
    UPROPERTY() float Ready{};
    UPROPERTY() float FakeStart{};
    UPROPERTY() float FakePeak{};
    UPROPERTY() float PivotPlant{};
    UPROPERTY() float StepThrough{};
    UPROPERTY() float BallRelease{};
    UPROPERTY() float ScoreTime{};
    UPROPERTY() float SpinStart{};
    UPROPERTY() float SpinEnd{};
    UPROPERTY() float Takeoff{};
    UPROPERTY() float Apex{};
    UPROPERTY() float RimContact{};
    UPROPERTY() float RimHangEnd{};
    UPROPERTY() float Land{};
    UPROPERTY() float ReactionLand{};
    UPROPERTY() float StartDistanceM{};
};
