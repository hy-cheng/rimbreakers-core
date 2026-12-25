#pragma once
#include "ContextPicker.h"
#include "Scouting.h"

namespace HoopsAI
{
// Sample once from the shared move pool without advancing any simulation RNG.
// A replan at the same spot in the same touch must not fish for a better move.
inline FRandomStream HandleRolls(const FPlanRead &R)
{
    const uint32 Game = HashCombine(GetTypeHash(R.M.Audit.Seed), GetTypeHash(R.M.Id));
    const uint32 Touch = HashCombine(GetTypeHash(R.I), GetTypeHash(R.P.LastCross));
    return FRandomStream(HashCombine(Game, Touch));
}

SigMoves::FSpotRead HandleSpot(const FPlanRead &R);
bool PlayInterior(const FPlanRead &R, FIntent &N);
void RecordHandle(FMatch &G, const FPlanRead &R, const FCommands &C);
}
