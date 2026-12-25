#pragma once

#include "CoreMinimal.h"

// Inward vectors point from the court towards the hoop. Work in metres.
namespace RimPlane
{
using FPoint=FVector2D;
inline FPoint Approach(FPoint Start,FPoint Hoop)
{
    const FPoint Front(Hoop.X<0 ? -1 : 1,0);
    FPoint In=(Hoop-Start).GetSafeNormal();
    if (In.IsNearlyZero()) return Front;
    // A catch under the glass still has to finish from the court side.
    if ((In|Front)<0) In.X=-In.X;
    return In;
}

inline FPoint PivotHeading(FPoint In,FPoint Axis)
{
    // The sampled pivot track uses +X right. The imported bind's lateral
    // axis is reversed. Reflect only the mesh yaw, never gameplay travel.
    return In*(2.*(In|Axis))-Axis;
}

struct FCorrection
{
    double Degrees=0;
    FPoint Shift{};
    FPoint Apply(FPoint Relative) const { return Relative.GetRotated(Degrees)+Shift; }
};

inline FCorrection Solve(FPoint In,FPoint Front,FPoint Hip,FPoint Root)
{
    // Rotate the gripped pose around the cylinder into the intersection of
    // the two front half-planes. This keeps a hand on the rim fixed there.
    const FPoint Mid=(In+Front).GetSafeNormal();
    const double Half=FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Mid|Front,0.,1.)));
    const FPoint Reach=-Hip;
    const double Angle=FMath::RadiansToDegrees(FMath::Atan2(Mid^Reach,Mid|Reach));
    FCorrection Out;
    const double Limit=FMath::Max(0.,Half-3.);
    if (Reach.SizeSquared()>.0001)
    {
        // Behind the cylinder atan2 wraps between +180 and -180. Both
        // limits must converge to the same point, not opposite sidelines.
        // Fold the rear sector back toward the bisector without increasing
        // angular speed or changing any already legal approach.
        const double Rear=FMath::Max(0.,180.-FMath::Abs(Angle));
        const double Bound=FMath::Min(Limit,Rear);
        Out.Degrees=FMath::Clamp(Angle,-Bound,Bound)-Angle;
    }
    // A zero-length reach (some paired clips) has no useful yaw. Reserve a
    // centimetre at the plane for both the component and the evaluated hip.
    for (const auto& Axis : {Front,In})
    {
        const double Beyond=FMath::Max(Out.Apply(Hip)|Axis,Out.Apply(Root)|Axis);
        if (Beyond>-.01) Out.Shift-=Axis*(Beyond+.01);
    }
    return Out;
}
}
