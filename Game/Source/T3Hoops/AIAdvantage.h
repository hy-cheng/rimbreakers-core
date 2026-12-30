#pragma once

struct FMatch;
struct FIntent;
struct FCommands;
namespace HoopsAI
{
struct FAdvantage
{
    bool Beaten = false, Continuation = false;
    int Defender = -1, Receiver = -1;
    float EarnedUntil = 0;
};

// Supply the same delayed court used for the rest of the decision.
struct FPlanRead;
bool IsKickCatch(const FMatch &View, int Handler);
bool RecentCrossExit(const FMatch &View, int Handler, float Window);
FAdvantage Advantage(const FMatch &View, int Handler);
bool TurnedGuard(const FMatch &View, int Handler);
// Aim from the delayed view. Carry the intended outlet on the command until
// the motor accepts a throw. A cancelled or redirected pass earns no credit.
FCommands AimKick(const FPlanRead &Read, int Receiver, bool Lob = false);
void CommitKick(FMatch &Game, int From, FCommands &Pass);
void AcceptPass(FMatch &Game, int From, const FCommands &Pass);
bool TurnCorner(const FPlanRead &Read, FIntent &Plan, bool Attack, int Receiver = -1);
bool RunShoulder(const FMatch &Game, const FPlanRead &Read, FIntent &Plan);
bool DriveToRim(const FPlanRead &Read, FIntent &Plan, double Wanted);
bool ClearRimRun(const FPlanRead &Read);
bool OpenPaintStep(const FPlanRead &Read);
bool CanDeclineReset(const FPlanRead &Read);
bool DriveKickAvailable(const FMatch &View, int Handler);
// Use the same open finish on receipt and at each subsequent handler read.
bool TakeOpenPaint(const FPlanRead &Read, FCommands &Cmd, float &Hold);
bool PlayAdvantage(FMatch &Game, const FPlanRead &Read, FAdvantage Edge);
void RedirectDrive(FMatch &Game, const FPlanRead &Read);
} // namespace HoopsAI
