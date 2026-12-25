#pragma once
#include "Match.h"

// Opt-in controller script. All state changes beyond floor setup use FMatch::Step.
struct FRegulation
{
    int Frame = 0, Failed = 0, Contact = -1, CallTicks = 0, StartId = 0, FirstRing = -1, LaunchAt = -1,
        LiftAt = -1;
    float Slide = 0, Peak = 0, Step = 0, Stumble = 0, Gap = 0, Chance = 0, Jump = 0, Rank = 0, Rival = 0,
          Speed = 0, Cost = 0, Run = 0;
    bool Set = false, Roll = false, Flash = false, Plant = false, Played = false, Cue = false, Board = false,
         Observed = false, Finished = false;
    V2 CutFrom{};
    TSet<FName> Seen;
    void Input(FMatch &M);
    void Observe(const FMatch &B, const FMatch &M);
    void Check(const FMatch &M, FName Key, int Actor, float Start, bool Ok, FString Evidence);
    void End(const FMatch &M);
};
