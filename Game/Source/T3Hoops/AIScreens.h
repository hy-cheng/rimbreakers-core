#pragma once
#include "CoreMinimal.h"

struct FMatch;
struct FHooper;
struct FIntent;
struct FTrioMotionRequests;
namespace HoopsAI
{
struct FPlanRead;
bool ScreenSpecialist(FName Id);
// Derived solely from G5 contact visible in the delayed court. A switch
// can move the original defender away from the handler's current mark.
struct FScreenRead
{
    int Guard = INDEX_NONE, Screener = INDEX_NONE;
    bool Won = false;
    bool Attached() const { return Guard >= 0 && !Won; }
};
FScreenRead ReadScreen(const FMatch &View, int Screener = INDEX_NONE);
// Called once when gameplay accepts the pick edge, before the next read.
void CallPick(FMatch &Game, FVector2D Request = {});
bool FollowCalledPick(FMatch &Game, const FPlanRead &Read);
void PlanPressBreak(FMatch &Game, const FMatch &View);
bool PressBreakSupport(FMatch &Game, const FPlanRead &Read);
// Setup and support share the same eligibility and live-route priority.
bool IsScreenRoller(const FMatch &View, int I);
void ScreenOnCatch(FMatch &Game, const FMatch &View);
bool PreferNearPick(const FMatch &Game, const FMatch &View, int Roller, int Wing);
bool HasScreenOutlet(const FMatch &View, int Screener);
bool ScreenInProgress(const FHooper &Player, const FIntent &Plan);
float ScreenArrival(const FMatch &View, int Screener);
bool WantsScreen(const FMatch &Game, const FMatch &View, bool Show = false, float PressureM = 0);
bool PlayScreen(FMatch &Game, const FPlanRead &Read, bool Show, FVector2D Roll, FVector2D Pop,
                float PressureM = 0, float PopEdge = 0);
void ObserveScreenPressure(const FMatch &Game, FTrioMotionRequests &Audit);
}
