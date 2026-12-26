#include "AIPower.h"
#include "Scouting.h"

namespace HoopsAI
{
bool PowerAtRisk(const FMatch &M, int Side)
{
    return false;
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
    return;
}
}
