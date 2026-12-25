#pragma once

#include "Match.h"

namespace TrioSkills
{
// Immediate match events only. Use the source's team and the current possession.
// A failed resolution is never permission to choose a different target.
enum class EEvent : uint8 { FalseExit, OutletRelease, Gain, Overtime };
struct FEvent
{
    EEvent Type;
    int Source, Target, Team, Id;
};

int ResolveTarget(const FMatch& M,FEvent Event);
void OnBasketballEvent(FMatch& M,FEvent Event);

// Remaining automatic hand time when the defender isn't holding hands-up.
float HighHands(const FMatch& M,int Defender);
bool TrailsRunner(const FMatch& M,int Defender);

// HUD samples by slot. Only entries in the returned mask are valid.
// BestContest and Grade still decide the actual shot at release.
struct FRead
{
    int Mask=0;
    V2 Projected[FMatch::MaxPlayers]{};
};
FRead LeftMargin(const FMatch& M);
}
