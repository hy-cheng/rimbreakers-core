#include "AIPower.h"
#include "Scouting.h"

namespace HoopsAI
{
bool PowerAtRisk(const FMatch &M, int Side)
{
    if (M.TeamSize == 3 || !M.EarnedSpecials() || !M.PowerSegmentsFull(Side)) return false;
    const auto &R = M.ChargeRules();
    const int Room = R.PowerSegments * R.Signature.Cost - M.TeamPower(Side);
    // A basket and its assist refill the same bar. G4 rounds each award separately.
    const int Next = Side == M.Team ? R.PowerGain(R.Make) + R.PowerGain(R.Assist) : R.PowerGain(R.Stop);
    return Room < Next;
}

bool PowerShot(const FLook &Skill, const FLook &Ordinary)
{
    return Skill.Utility > 0 && !Skill.Risk && !Skill.Hopeless &&
        Skill.EV >= Skill.Floor && Skill.EV >= Ordinary.EV;
}

bool UsePowerWindow(FMatch &G, const FPlanRead &R, const FDelivery &Pass)
{
    const auto &M = R.M;
    if (!PowerAtRisk(M, M.Team) || ProtectLead(M) || Pass.Mandatory || Pass.CreatesUltimate ||
        Deadline(M) <= M.T.Shot.BestLookByS || NeedAdvanceTarget(M))
        return false;
    const auto Shot = R.BestShot();
    const auto Skill = R.BestShot(true);
    const bool Ready = M.CanSpendPower(R.I) && PowerShot(Skill, Shot);
    auto &N = G.Plans[R.I];
    // Catch pricing already includes the swept pass and release window.
    // The receiver must qualify again on the catch. Nothing is reserved.
    if (Pass.PowerValue > FMath::Max(Shot.Utility, Ready ? Skill.Utility : 0.f) &&
        Pass.Open && !Pass.Risk && M.IsTeammate(Pass.Receiver, R.I) && M.CanSpendPower(Pass.Receiver))
    {
        N.Edge.Pass = true;
        N.Edge.PassTarget = Pass.Receiver;
        N.Edge.Move = Unit(Pass.End - R.P.P);
        return true;
    }
    if (!Ready || (Pass.Open && Pass.Value > Skill.Utility)) return false;
    N.Edge = Skill.Cmd;
    N.Hold = Skill.Hold;
    return true;
}

namespace
{
// The position-specific planners have already judged the opportunity on
// their delayed read. Prefer preventing a basket over chasing the miss.
float Priority(const FMatch &M, int I)
{
    const auto &D = M.Data[I];
    if (D.SignatureArchetype == "Glass" && M.TeamOf(I) != M.Team)
        return 0;
    return D.SignatureImpact * D.SignatureReliability;
}
}

void ChoosePower(FMatch &M, FCommands *Commands, const bool *Done, float Dt)
{
    if (M.TeamSize == 3 || !M.EarnedSpecials()) return;
    for (int Side : {0, 1})
    {
        int Left = M.PowerSegmentsFull(Side);
        FMatch::FSlots Bids;
        for (int I : M.TeamPlayers(Side))
        {
            auto &C = Commands[I];
            if (!C.Special || Done[I]) continue;
            const bool CPU = M.LocalTeams || M.Basics ? M.Cpu[I] : I != M.Selected;
            // Keep the live press intact even when invalid. Gameplay
            // supplies the human's rejection and owns every actual debit.
            const bool Legal = M.CanSpendPower(I) && M.Signature(I, C, Dt, true);
            if (!CPU)
            {
                if (Legal) --Left;
                continue;
            }
            if (!Legal || (M.TeamReach[Side] && Side != M.Team && M.Data[I].Id == "mina_takahashi"))
            {
                C.Special = false;
                continue;
            }
            Bids.Add(I);
        }
        // Spend only on useful requests. A second full segment can fund
        // another legal action. Equal values keep the stable roster order.
        while (!Bids.IsEmpty() && Left > 0)
        {
            int Best = 0;
            for (int K = 1; K < Bids.Num(); ++K)
                if (Priority(M, Bids[K]) > Priority(M, Bids[Best])) Best = K;
            Bids.RemoveAt(Best);
            --Left;
        }
        for (int I : Bids)
        {
            Commands[I].Special = false;
            if (M.Plans[I].Roof) Commands[I].Jump = true;
        }
    }
}
}
