#pragma once
#include "Scouting.h"

namespace HoopsAI
{
// Preserve radial depth when the corner line cuts across the launch
// circle. Clipping Y alone can put a short-band finish below its floor.
inline V2 InsideArcTarget(const FMatch &M, V2 At, double Inset, int Side=INDEX_NONE)
{
    const V2 Hoop = M.Rim(Side==INDEX_NONE ? M.Team : Side);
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
    using Zone = FUltimateActivation::EZone;
    const auto Rule = M.ActivationFor(I);
    const int Side = M.ActivationSide(I);
    const V2 Hoop = M.Rim(Side);
    const V2 Ray = At == Hoop ? -Unit(Hoop) : Unit(At - Hoop);
    const double Arrival=M.T.Decision.ArrivalM;
    const double Padding=Rule.MaxM>0 ? FMath::Min(Arrival,(Rule.MaxM-Rule.MinM)*.5) : Arrival;
    const double Range=Gap(At,Hoop);
    if (Range<Rule.MinM) At=Hoop+Ray*(Rule.MinM+Padding);
    if (Rule.MaxM>0 && Range>Rule.MaxM) At=Hoop+Ray*(Rule.MaxM-Padding);
    if (Rule.Zone==Zone::Paint)
    {
        const double X=M.T.Length*.5;
        At.X=(Side ? -1 : 1)*FMath::Clamp(Side ? -At.X : At.X,X-M.KeyLengthM+Arrival,X-Arrival);
        At.Y=FMath::Clamp(At.Y,-M.KeyHalfWidthM+Arrival,M.KeyHalfWidthM-Arrival);
        return M.Bound(At);
    }
    if (Rule.Zone==Zone::Frontcourt && At.X*Hoop.X<=0) At.X=FMath::Sign(Hoop.X)*Arrival;
    if (Rule.Zone!=Zone::StrictInsideArc && Rule.Zone!=Zone::InsideArc) return At;
    const double Inset=FMath::Min(Arrival,FMath::Max(0.,(M.ThreeLine()-Rule.MinM)*.5));
    // Some finish tracks need almost the whole arc for the gather.
    // Let the same physical reach test as the press choose the approach.
    if (!M.UltimateNear(I,Rule.MinM))
        return InsideArcTarget(M,Hoop+Ray*M.ThreeLine(),.05,Side);
    // Leave an already legal catch point alone. Re-normalizing its direction
    // can move a target by a fraction of a millimetre on every delayed read.
    if (Rule.Zone==Zone::InsideArc && !M.ShotSetup[I] && M.UltimateLocationBlock(I,At)==FMatch::EActivationBlock::None)
        return At;
    return InsideArcTarget(M,At,Inset,Side);
}
}
