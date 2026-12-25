#pragma once
#include "Match.h"

namespace ShotGather20
{
// Existing lateral run-in into the ordinary jumper. Exclude catch, kit,
// step-back and finish clips. RunIn is frozen at the X press.
inline float Weight(const FMatch& M,int I,FName Clip)
{
    if (M.Phase!=EPlay::Carry || M.Owner!=I || (Clip!="OB_Pull_Up" && Clip!="OB_Three")) return 0;
    const auto& P=M.A[I];
    if (P.Finish!=EFinish::Jumper || P.Hold<=0 || P.Hold>=.4f || P.SigMove==SigMoves::EMove::Shot) return 0;
    const V2 Aim=(M.Rim(M.TeamOf(I))-P.P).GetSafeNormal();
    if (FMath::Abs(P.RunIn^Aim)<1.5) return 0;
    return FMath::SmoothStep(0.f,.075f,P.Hold)*(1-FMath::SmoothStep(.3f,.4f,P.Hold));
}
}
