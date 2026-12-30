#pragma once
#include "Match.h"
#include "FirstStep.h"

// Price discretionary running against the player's full tank. Changing
// possession, assignments or focus never credits fuel or resets a cooldown.
namespace HoopsAI::Turbo
{
inline float Reserve(const FMatch& M,int I)
{
    const int Side=M.TeamOf(I);
    const auto Focus=M.TurboFocus[Side];
    const bool Attack=Side==M.Team;
    const bool Balanced=Focus==ETurboFocus::Balanced;
    const bool Priority=Attack ? Focus==ETurboFocus::Offense : Focus==ETurboFocus::Defense;
    const auto& Style=M.Data[I].Style;
    const int Effort=FMath::Clamp(Attack ? Style.OffensiveEffort : Style.DefensiveEffort,0,100);
    // At 70 effort, spend 1, 2/3 or 1/3 of capacity. A low motor can
    // save more. The team still protects two thirds on the opposite end.
    const float Share=Priority ? 1.f : Balanced ? 2.f/3 : 1.f/3;
    const float Spend=FMath::Min(Priority || Balanced ? 1.f : 1.f/3,Share*Effort/70.f);
    return M.TurboCapacity(I)*(1.f-Spend);
}

// Use the last defensive read, never a future catch or an opponent's input.
// Urgent alone also covers routine spacing and getting back in transition.
inline bool ImmediatePlay(const FMatch& M,int I,int BallDefender)
{
    const auto& P=M.A[I];
    const auto& Plan=M.Plans[I];
    if (M.TeamOf(I)!=M.Team)
    {
        // The press replaces the old assignments, including who splits outlets.
        if (BallDefender>=0) return BallDefender==I;
        const auto& Call=M.Audit.Trio;
        if (Call.Id==M.Id && (Call.PaintRunner==I ||
            (M.Phase==EPlay::Carry && Call.PaintGuard==I))) return true;
        if (Plan.Id==M.Id && Plan.Owner==M.Owner &&
            (M.Phase==EPlay::Carry || M.Phase==EPlay::Dunk || M.Phase==EPlay::Shot) &&
            (Plan.ContestRun || Plan.ChaseShot || (Plan.Palm && Plan.JumpAt>=0))) return true;
        if (M.Phase!=EPlay::Carry) return false;
        if (Call.Id==M.Id && Call.Retreating && Call.Stopper>=0) return Call.Stopper==I;
        return P.Mark==M.Owner;
    }

    // The throw was priced for the receiver's actual reach. Don't pull
    // the trigger out from under an accepted pass or a committed drive.
    if (M.Phase==EPlay::Pass && I==M.PassReceiver) return true;
    if (M.Phase!=EPlay::Carry || Plan.Id!=M.Id || Plan.Owner!=M.Owner) return false;
    if (I==M.Owner && FMath::Min(M.Clock,M.Time)<=M.T.Shot.DesperationBelowS) return true;
    const V2 Rim=M.Rim(M.Team);
    if (V2::Distance(Plan.Target,Rim)>M.T.Close || ((Plan.Target-P.P)|(Rim-P.P))<=0) return false;
    if (I==M.Owner)
        return !P.DeadDribble && (Plan.AdvantageUntil>M.Live || Plan.RimRunUntil>M.Live ||
            (V2::Distance(P.P,Rim)<=M.DunkLimits.RimAttackM && Plan.Run && Plan.Urgent));
    return Plan.Run && (P.Route==ERoute::Backdoor || P.Route==ERoute::Roll);
}

inline bool CanFund(const FMatch& M,int I,float Seconds,bool Starting,int BallDefender)
{
    const auto& P=M.A[I];
    if (P.Hot || ImmediatePlay(M,I,BallDefender)) return true;
    const float Bank=Reserve(M,I);
    if (Bank<=0) return true;
    const auto& Rules=M.SeatRules[I];
    const float Scale=Rules.SprintCostScale*(Rules.SprintMode==2 ? 1.f-Rules.SprintPower : 1.f);
    // A paid turn can brake below the launch threshold after the commitment.
    const double Age=Starting || M.FirstStepReady(I,P.Velocity.SizeSquared(),P.Sprinting) ? 0. : M.Live-P.LaunchAt;
    const double Paid=M.FirstStepEnabled ? FirstStep::Cost(Age,Seconds) : Seconds;
    return P.Fuel>=Bank+Paid*M.T.SprintCost*Scale;
}
}
