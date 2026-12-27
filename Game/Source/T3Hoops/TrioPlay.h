#pragma once
#include "Scouting.h"

namespace HoopsAI
{
double DriveApproachSpeed(const FMatch &M, const FIntent &Plan, V2 From, V2 Dir, double Speed);
bool ComparableTrioFeeds(const FPlanRead &Read, const FDelivery &A, const FDelivery &B);
V2 RetreatSpot(const FMatch &M, const FTrioCall &Call, int I);
int PaintRunner(const FMatch &M);
void InboundRetreat(FMatch &M);
int OpenRimCutter(const FMatch &Game, const FMatch &View);
bool RunRimCut(FMatch &Game, const FPlanRead &Read);
void PlanTeam(FMatch &Game, FMatch &View);
V2 OutletSpot(const FMatch &M, const FTrioCall &Call);
}
