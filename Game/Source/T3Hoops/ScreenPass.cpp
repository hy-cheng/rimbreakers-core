#include "ScreenPass.h"
#include "Match.h"
#include "AIScreenUse.h"

void FMatch::RefreshScreenPass(int Receiver,bool Setter)
{
    if (TeamSize!=3 || !IsPlayer(Receiver) || TeamOf(Receiver)!=Team) return;
    auto& W=A[Receiver].ScreenWindow;
    if (W.Trip!=Id)
    {
        W={};
        W.Trip=Id;
    }
    (Setter ? W.SetUntil : W.CutUntil)=Live+FScreenPassWindow::Seconds;
}

bool ScreenPassBonus(const FMatch& M,int Receiver,bool Lob,float DelayS)
{
    if (M.TeamSize!=3 || !M.CanReceive(Receiver) || !M.IsTeammate(M.Owner,Receiver) ||
        M.TeamOf(Receiver)!=M.Team) return false;
    const auto& W=M.A[Receiver].ScreenWindow;
    const float Release=M.Live+DelayS;
    if (W.Trip!=M.Id || !(Release<W.CutUntil ||
        (Release<W.SetUntil && HoopsAI::ScreenUse::Releasing(M,Receiver)))) return false;
    return !Lob || !M.AlleyLane(M.Owner,Receiver,INDEX_NONE,true);
}
