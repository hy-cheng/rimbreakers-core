#pragma once
#include "Scouting.h"

namespace HoopsAI
{
// CrossMove carries the original stride through the earned step. A pure
// sidestep already earned separation and should not also earn rim progress.
inline double WonStepProgress(const FPlanRead &R, V2 End, V2 Stride)
{
    return Gap(End, R.Hoop) - Gap(End + Stride * R.T.BonusStepM, R.Hoop);
}

// Use both the current hip and the relative sweep until the next observation.
// A defender crossing the lane can plant before the handler can react again.
inline bool InDrivePath(const FPlanRead &R, const FHooper &Q, V2 To)
{
    const V2 From = R.P.P;
    const V2 Path = To - From;
    const V2 Hip = Q.P - From;
    if (Q.Air || Q.Bowl.StumbleSpan > 0 || Q.LaidOutByScreen() || (Hip | Path) <= UE_SMALL_NUMBER)
        return false;
    const double Width = R.T.Gap + R.T.Drive.CushionM;
    if (LineGap(Q.P, From, To) < Width)
        return true;
    const double Speed = R.M.Speed(R.I, true);
    const double Notice = R.T.Decision.PerceptionS + 1 / R.T.Decision.Hz;
    const double Time = FMath::Min(Notice, Path.Size() / Speed);
    return LineGap({}, Hip, Hip + (Q.Velocity - Unit(Path) * Speed) * Time) < Width;
}

// A delayed observation can show a guard in the way even before a stance
// animation starts. Only risk one such body and only on a clear run to the rim.
// This is intent selection. The motor sweep still owns actual contact.
inline bool BlockedDrive(const FPlanRead &R, V2 Target)
{
    const auto &Rules = R.T.Drive;
    const auto &M = R.M;
    const V2 From = R.P.P;
    const V2 To = From + (Target - From).GetClampedToMaxSize(R.T.Drive.MoveMaxGapM);
    int Body = INDEX_NONE;
    bool Protected = false;
    for (int J : M.RivalOrder(R.I))
    {
        const auto &Q = M.A[J];
        if (Q.Bowl.StumbleSpan > 0 || Q.LaidOutByScreen())
            continue;
        // Sweep still slides off a grounded, beaten guard. A bowl-through
        // cannot clear that body, even for a stronger handler. Turn the hip
        // before it recovers. An active G5 stumble is already clear.
        if (Q.Down || Q.Stun || Q.Broken || Q.Landing)
        {
            if (InDrivePath(R, Q, To))
                return true;
            continue;
        }
        Protected |= Gap(Q.P, R.Hoop) <= R.T.OpenGap;
        if (!InDrivePath(R, Q, To))
            continue;
        if (Body != INDEX_NONE)
            return true;
        Body = J;
    }
    if (Body == INDEX_NONE)
        return false;
    const bool Edge = R.D.Power - M.Data[Body].Power >= Rules.PowerEdge ||
                      R.P.Fuel - M.A[Body].Fuel >= Rules.TurboEdge;
    return !Edge || Protected || M.IsContained(R.I) || Gap(To, R.Hoop) >= Gap(From, R.Hoop);
}
} // namespace HoopsAI
