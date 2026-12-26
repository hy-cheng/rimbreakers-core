#pragma once

#include "CoreMinimal.h"

// Seconds from clip start (activation for Dani, tell end for Ji-Yeon). Distances are in court metres.
struct FUltimateTiming
{
    FName Clip;
    FName Reaction;
    float HalfSpinStart{};
    float HalfSpinEnd{};
    float Spin1Start{};
    float Spin1End{};
    float Spin2Start{};
    float Spin2End{};
    float Ready{};
    float FakeStart{};
    float FakePeak{};
    float PivotPlant{};
    float StepThrough{};
    float BallRelease{};
    float ScoreTime{};
    float SpinStart{};
    float SpinEnd{};
    float Takeoff{};
    float Apex{};
    float RimContact{};
    float RimHangEnd{};
    float Land{};
    float ReactionLand{};
    float StartDistanceM{};
};
