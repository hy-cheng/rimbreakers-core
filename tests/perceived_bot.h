#pragma once
#include "TrioPlay.h"

// Direct, already perceived fixture for the rule tests.
inline FCommands PerceivedBot(FMatch& M, int I, float Dt)
{
    HoopsAI::PlanTeam(M, M);
    M.Decide(I, M, Dt);
    return M.Steer(I, Dt);
}
