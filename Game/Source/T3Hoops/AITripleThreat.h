#pragma once
#include "TripleThreat.h"

namespace HoopsAI
{
TripleThreat::EMove PlanTripleThreat(const FMatch &M, int I, FCommands &Exit, bool* CanSettle=nullptr, float* ShotHold=nullptr);
}
