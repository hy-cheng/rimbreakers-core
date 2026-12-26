#include "TrioSkills.h"

namespace TrioSkills
{

bool TrailsRunner(const FMatch& M,int Defender)
{
    // Owner still points to the passer during flight and the last touch on a loose ball.
    if (!M.IsPlayer(Defender) || M.TeamOf(Defender)==M.Team || !M.IsPlayer(M.Owner)) return false;
    if (M.TeamOf(M.Owner)!=M.Team ||
        (M.Phase!=EPlay::Carry && M.Phase!=EPlay::Dunk && M.Phase!=EPlay::Shot)) return false;
    const V2 Runner=M.A[M.Owner].P;
    return ((Runner-M.A[Defender].P)|(M.Rim(M.Team)-Runner))>0;
}

// High Hands replaces Amara's old collision move. A close catch gives her
// the same brief contest as manual hands-up. A drive still goes through
// the common sweep, and a fake, delay or kick-out can waste the window.
float HighHands(const FMatch& M,int Defender)
{
    if (!M.IsPlayer(Defender) || !M.A[Defender].Buff || M.TeamOf(Defender)==M.Team ||
        M.Phase!=EPlay::Carry || M.Data[Defender].SkillKit()!="Skill_Roofline") return 0;
    const auto& Q=M.A[Defender];
    return Q.Free() && !Q.Stun ? Q.Buff : 0.f;
}

static void OnCatch(FMatch& M,int Receiver)
{
    if (!M.EarnedSpecials()) return;
    const V2 Catch=M.A[Receiver].P;
    for (int J:M.Players())
    {
        if (M.Data[J].SkillKit()!="Skill_Roofline") continue;
        auto& Q=M.A[J];
        // Use her own effect timer. A new ballhandler ends the previous read.
        if (Q.Buff && Q.Palm==Q.Buff) Q.Palm=0;
        Q.Buff=0;
        if (!M.LivePlay() || !M.IsTeammate(Receiver,M.Passer) || M.A[Receiver].Caught!=0 ||
            M.TeamOf(J)==M.Team || V2::Distance(Catch,M.Rim(M.Team))>M.T.RoofZone ||
            !Q.Free() || Q.Stun ||
            !M.InContestRange(Receiver,J,Catch,M.T.HandRange,EFinish::Lay)) continue;
        Q.Buff=M.T.PalmTime;
        Q.Palm=FMath::Max(Q.Palm,HighHands(M,J));
    }
}

void OnBasketballEvent(FMatch& M,FEvent Event)
{
    if (M.Id!=Event.Id || !M.IsPlayer(Event.Source) ||
        M.TeamOf(Event.Source)!=Event.Team || M.Team!=Event.Team || M.Owner!=Event.Source) return;
    const bool Overtime=Event.Type==EEvent::Overtime && M.OT && M.Phase==EPlay::Inbound &&
        Event.Target==M.PassReceiver && M.IsTeammate(Event.Source,Event.Target);
    if (!Overtime && (Event.Type!=EEvent::Gain || Event.Target!=M.Owner || M.Phase!=EPlay::Carry)) return;
    if (!Overtime) OnCatch(M,Event.Target);

    for (auto& P:M.ActiveAthletes())
    {
        // Neither a team pass nor a loose recovery is a continuous dribble.
        // Keep already-earned timed bonuses and once-per-ID flags on recovery.
        P.PriorSide=P.Near=0;
        if (Overtime)
        {
            P.Buff=P.Stationary=0;
            P.Planted=false;
        }
    }
}

}
