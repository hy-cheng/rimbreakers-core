#pragma once
#include "Scouting.h"

namespace HoopsAI
{
// Predict with the same delayed opponent sample used to choose the drive.
// The player's own momentum is current. Never read a live defender or input.
inline bool DriveNeedsBrake(const FMatch& M,int I,V2 Step)
{
    if (M.Phase!=EPlay::Carry || M.Owner!=I || Transition(M) ||
        ((M.Basics || M.LocalTeams) ? !M.Cpu[I] : I==M.Selected)) return false;
    const auto& Plan=M.Plans[I];
    const auto& H=M.A[I];
    if (Plan.Id!=M.Id || Plan.Owner!=I || Plan.Phase!=M.Phase || Plan.Selected!=M.Selected ||
        H.CrossAge || H.Extra || H.Lay || H.Committed || H.Hold || H.Step || H.Post.Active) return false;
    const double Speed=Step.Size();
    if (Speed<M.BowlRules.MinClosingMps) return false;
    const double Read=1./M.T.Decision.Hz;
    const V2 Drift=Step*Read+Unit(Step)*M.StopDistance(I,Speed);
    // Keep the outlet and first advantage stride unless the actual stopping
    // path intersects a body. Give an ordinary probe extra hip clearance.
    const bool Attack=Plan.Urgent || M.Live<=Plan.AdvantageUntil || H.Caught<M.T.Pass.ReturnLockS;
    const double Width=M.T.Gap+(Attack ? 0. : M.T.Drive.HipRoomM);
    for (int K=0;K<M.TeamSize;++K)
    {
        const auto& Q=Plan.Seen[K];
        if (Q.Down || Q.Air || Q.Broken || Q.Stun || Q.Bowl.StumbleSpan || Q.Landing ||
            (!Q.Stance && Q.Velocity.Size()>M.DefenseRules.SetSpeedMps)) continue;
        const V2 Hip=Q.P-H.P;
        const V2 Projected=Hip+Q.Velocity*M.T.Decision.PerceptionS;
        if ((Step|Unit(Projected))<M.BowlRules.MinClosingMps || (Step|Hip)<=0) continue;
        if (LineGap({},Projected,Projected+Q.Velocity*Read-Drift)<Width) return true;
    }
    return false;
}
}
