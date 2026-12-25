#include "TrioSkills.h"

namespace TrioSkills
{
int ResolveTarget(const FMatch& M,FEvent Event)
{
    const int I=Event.Source, J=Event.Target;
    if (!M.IsPlayer(I) || M.TeamOf(I)!=Event.Team || M.Team!=Event.Team ||
        M.Id!=Event.Id || M.Owner!=I || M.Phase!=EPlay::Carry) return INDEX_NONE;

    const auto& P=M.A[I];
    const auto& D=M.Data[I];
    switch (Event.Type)
    {
    case EEvent::FalseExit:
        if (D.Id!="ji_yeon_park") return INDEX_NONE;
        // Lock the assigned defender on press. Advance samples that same victim
        // even if help becomes closer or a switch happens during the tell.
        if (J!=P.Mark || !M.Opponents(I).Contains(J) || M.A[J].Down ||
            V2::Distance(P.P,M.A[J].P)>D.SignatureRadiusM || !M.Facing(M.A[J],P.P))
            return INDEX_NONE;
        return J;
    case EEvent::OutletRelease:
        if (D.Id!="nour_el_sayed" || !P.Feed || J!=M.PassReceiver || !M.IsTeammate(I,J))
            return INDEX_NONE;
        // Revalidate the bound receiver without selecting a new outlet.
        return M.CanReceive(J) ? J : INDEX_NONE;
    default:
        return INDEX_NONE;
    }
}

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
        M.Phase!=EPlay::Carry || M.Data[Defender].SkillKit()!="amara_okafor") return 0;
    const auto& Q=M.A[Defender];
    return Q.Free() && !Q.Stun ? Q.Buff : 0.f;
}

static void OnCatch(FMatch& M,int Receiver)
{
    if (!M.EarnedSpecials()) return;
    const V2 Catch=M.A[Receiver].P;
    for (int J:M.Players())
    {
        if (M.Data[J].SkillKit()!="amara_okafor") continue;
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
        P.PriorSide=P.Near=P.ReadTimer=0;
        if (Overtime)
        {
            P.Buff=P.Slow=P.Arm=P.Stationary=0;
            P.Planted=false;
        }
    }
    if (Overtime)
    {
        M.HexTeam=INDEX_NONE;
        M.HexDuration=0;
    }
}

FRead LeftMargin(const FMatch& M)
{
    FRead Result;
    const int I=M.Owner;
    if (!M.IsPlayer(I) || M.Phase!=EPlay::Carry || M.A[I].ReadTimer<=0 ||
        M.Data[I].Id!="camille_laurent") return Result;
    for (int J:M.Opponents(I))
    {
        const auto& Q=M.A[J];
        if (Q.Down || !M.Facing(Q,M.A[I].P)) continue;
        Result.Mask|=1<<J;
        Result.Projected[J]=M.Bound(Q.P+Q.Velocity*M.Data[I].SignaturePredictS);
    }
    return Result;
}
}
