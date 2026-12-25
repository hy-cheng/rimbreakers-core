#pragma once
#include "HoopsData.h"

// Both the editor importer and Web bridge use the same policy constraints
// before deriving the simulation constants from the authored sections.
inline bool ValidateAndDerivePolicy(FCourtRules& R)
{
    if (R.Pass.OopAppetite < 0 || R.Pass.OopSoftCap < 0 ||
        R.Pass.OopMinForecast < 0 || R.Pass.OopMinForecast > 1 || R.Pass.OopReadHz <= 0 || R.Pass.OopReadHz > 10)
        return false;
    const auto& Spacing = R.Partner;
    if (Spacing.SetRangeM <= 0 || Spacing.SpaceM <= 0 || Spacing.ProbeS <= 0 ||
        Spacing.SwingS <= 0 || Spacing.AttackS <= Spacing.ProbeS ||
        R.Drive.ApproachS <= 0 || R.Drive.HipRoomM < 0 || R.Drive.CushionM < 0 ||
        R.Drive.PowerEdge <= 0 || R.Drive.TurboEdge <= 0 ||
        R.Defense.SwitchM <= 0 || R.Defense.MatchWeightS < 0 ||
        R.Defense.ShooterGapM <= 0 || R.Defense.LowGapM <= 0)
        return false;
    const auto& Pump = R.Defense;
    if (Pump.AngleStrength < 0 || Pump.AngleStrength > 1 || Pump.CloseoutDistanceM < Pump.CushionM ||
        Pump.MinCushionM <= 0 || Pump.CushionM < Pump.MinCushionM || Pump.ShooterRange <= 0)
        return false;
    if (Pump.FakeHoldS <= 0 || Pump.FakeHoldS >= R.ReadTime || Pump.FakeChance < 0 ||
        Pump.FakeChance + Pump.FakePowerBonus > 1 || Pump.BiteMin < 0 || Pump.BiteMax > 1 ||
        Pump.BiteMin > Pump.BiteMax || Pump.FakeTiredScale < 0 || Pump.FakeTiredScale > 1)
        return false;
    const auto& S = R.SharedReference;
    const auto& M = R.Ability;
    const auto& D = R.Decision;
    if (M.MeterCost <= 0 || !M.MeterBankOverflow || M.MeterRechargeDelayS || D.Hz <= 0 ||
        D.PerceptionS < .15f || D.PerceptionS + 1 / D.Hz > .2001f || D.RolloutStepS <= 0 ||
        D.RolloutS <= 0 || D.ArrivalM <= 0 || R.Pass.RiskBufferM <= 0 || R.Verification.SimulationHz <= 0)
        return false;
    for (int I = 2; I < R.Shot.EvByTimeS.Num(); I += 2)
        if (R.Shot.EvByTimeS[I] <= R.Shot.EvByTimeS[I-2])
            return false;
    if (S.PassSpeedMpsChest <= 0 || S.PassSpeedMpsBounce <= 0 || S.PassSpeedMpsLob <= 0)
        return false;
    R.PassSpeed = S.PassSpeedMpsChest;
    R.BounceSpeed = S.PassSpeedMpsBounce;
    R.LobSpeed = S.PassSpeedMpsLob;
    R.MeterMax = M.MeterCost;
    R.Shared = M.MeterShared;
    R.MakeAward = M.MeterMake;
    R.AssistAward = M.MeterAssist;
    R.PerfectAward = M.MeterPerfect;
    R.StopAward = M.MeterStop;
    R.BoardAward = M.MeterDefensiveBoard;
    R.ChargeAward = M.MeterForcedStumble;
    R.AssistTime = M.MeterAssistWindowS;
    return true;
}
