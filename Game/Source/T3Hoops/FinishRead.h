#pragma once
#include "Scouting.h"

namespace HoopsAI
{
// Shared by the help rotation and the block planner. Only use the
// observed gather and its remaining travel, never the shot outcome.
inline V2 LayReleaseSpot(const FMatch& M,const FHooper& H,V2 Hoop)
{
    if (!H.Lay) return H.P+(Hoop-H.P).GetClampedToMaxSize(M.T.LayTravel);
    if (H.MidDrive!=EMidDrive::None) return Hoop-H.Lean*.6;
    const auto& Profile=M.MoveTiming(H.MoveClip);
    const V2 Rest=Profile.Travel(Profile.LayTime)-Profile.Travel(H.Lay);
    return H.P+(H.Lean*Rest.X+Across(H.Lean)*Rest.Y)*H.TravelM;
}
}
