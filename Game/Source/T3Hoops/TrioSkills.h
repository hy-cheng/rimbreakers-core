#pragma once

#include "Match.h"

namespace TrioSkills
{
// Immediate match events only. Use the source's team and the current possession.
enum class EEvent : uint8 { Gain, Overtime };
struct FEvent
{
    EEvent Type;
    int Source, Target, Team, Id;
};

void OnBasketballEvent(FMatch& M,FEvent Event);

// Remaining automatic hand time when the defender isn't holding hands-up.
float HighHands(const FMatch& M,int Defender);
bool TrailsRunner(const FMatch& M,int Defender);

}
