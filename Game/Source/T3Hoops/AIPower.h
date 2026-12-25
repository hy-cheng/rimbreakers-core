#pragma once

struct FMatch;
struct FCommands;
struct FLook;

namespace HoopsAI
{
struct FPlanRead;
struct FDelivery;
bool PowerAtRisk(const FMatch &M, int Side);
bool PowerShot(const FLook &Skill, const FLook &Ordinary);
bool UsePowerWindow(FMatch &Game, const FPlanRead &Read, const FDelivery &Pass);
void ChoosePower(FMatch &M, FCommands *Commands, const bool *Done, float Dt);
}
