#include "Match.h"
#include "PadProbe.h"

// Two bits per player: 1 = RB (skill) edge, 2 = LB (Ultimate) edge.
uint32 FMatch::AskedSpecials(const FCommands& Input) const
{
    if (AlleyProbe!=EAlleyProbe::Off) return 0;
    uint32 Mask=0;
    for (int I=0;I<PlayerCount();++I)
    {
        const bool Scripted=Basics || LocalTeams;
        if (Scripted ? Cpu[I] : (I!=Selected || Human<0)) continue;
        const FCommands& C=Scripted ? Script[I] : Input;
        if (C.Ultimate) Mask|=2u<<(2*I);
        else if (C.Special && RBSkills) Mask|=1u<<(2*I);
    }
    return Mask;
}

EInputDeny FMatch::DenyReason(int I,bool Super) const
{
    const auto& P=A[I];
    const bool Busy=!LivePlay() || P.Down || !P.Free();
    if (Super)
        return !CanAfford(I,true) ? EInputDeny::UltimateNotCharged :
            Busy ? EInputDeny::NotControlled : EInputDeny::UltimateNotLegal;
    return !Ready(I) ? EInputDeny::SkillNoPower :
        Busy ? EInputDeny::NotControlled : EInputDeny::SkillNotLegal;
}

void FMatch::AnswerSpecials(uint32 Asked,const int32 (&Granted)[MaxPlayers])
{
    for (int I=0;I<PlayerCount();++I)
    {
        const uint32 Ask=(Asked>>(2*I))&3u;
        if (!Ask || SpecialGrants[I]!=Granted[I]) continue;
        // A press held for a Legendary freeze is replayed later, not refused.
        if (LateActions[I].Buffered) continue;
        const bool Super=(Ask&2u)!=0;
        UI_InputDenied.Broadcast(I,int32(DenyReason(I,Super)));
    }
}
