#pragma once
#include "CoreMinimal.h"
struct FMatch;

namespace HoopsAI
{
struct FAdvantage;
struct FPlanRead;
struct FDelivery;
bool Driving(const FMatch &M);
bool ClearForDrive(const FMatch &M);
bool OpenOutlet(const FMatch &M, int To);
bool OpenFinish(const FMatch &M);
void TraceKick(const FMatch &G, int To, const TCHAR *Stage, const TCHAR *Reason,
               const FDelivery &Feed, float Keep, float Offer);
int ScoringOutlet(const FPlanRead &Read, const FDelivery &Outlet, int Vacated, const FMatch *Game = nullptr);
bool SpaceDrive(FMatch &Game, const FPlanRead &Read, const FAdvantage &Edge);
void ReportDriveKick(const FMatch &Game, const FMatch &View);
}
