#pragma once
#include "Scouting.h"

namespace HoopsAI
{
// Preserve radial depth when the corner line cuts across the launch
// circle. Clipping Y alone can put a short-band finish below its floor.
inline V2 InsideArcTarget(const FMatch &M, V2 At, double Inset)
{
    if (M.TeamSize != 3) return At;
    const V2 Hoop = M.Rim(M.Team);
    const double Radius = FMath::Min(double(Gap(At, Hoop)), M.ThreeLine() - Inset);
    V2 Offset = Unit(At - Hoop) * Radius;
    if (M.CornerThreeM > 0 && FMath::Abs(Offset.Y) > M.CornerThreeM - Inset)
    {
        Offset.Y = FMath::Sign(Offset.Y) * (M.CornerThreeM - Inset);
        Offset.X = -FMath::Sign(Hoop.X) * FMath::Sqrt(FMath::Max(0., Radius*Radius - Offset.Y*Offset.Y));
    }
    return Hoop + Offset;
}

inline V2 UltimatePocket(const FMatch &M, int I, V2 At)
{
    const auto &K = M.Data[I].UltimatePrimary;
    if (M.TeamSize != 3 || !M.UltimateDunks(K) || K == "SplitLaser") return At;
    if (K != "ShammgodDunk") return InsideArcTarget(M, At, M.T.Decision.ArrivalM);
    // The ordinary arrival margin can consume Tala's entire launch band.
    // Aim just inside the arc, then let the normal variant probe decide.
    const V2 Hoop = M.Rim(M.Team);
    const V2 Ray = At == Hoop ? -Unit(Hoop) : Unit(At - Hoop);
    return InsideArcTarget(M, Hoop + Ray * M.ThreeLine(), .05);
}
}
