#pragma once
#include "Scouting.h"

namespace HoopsAI
{
// A planted seal can earn a safe catch in the paint without an open
// jumper. Use the same inside position and gain for passing and driving.
inline bool ForwardSeal(const FPlanRead &R, int J, V2 Catch, float Risk)
{
    const auto &Q = R.M.A[J];
    if (Q.Route != ERoute::PostSeal || Q.RouteTime <= 0 || !R.M.IsPlayer(Q.Mark) ||
        Risk > R.T.Pass.MaxRisk * .5f) return false;
    const double Range = Gap(Catch, R.Hoop);
    return Range < 4.5 && Gap(R.P.P, R.Hoop) > Range + 1.5 &&
        (Unit(Q.P - R.M.A[Q.Mark].P) | Unit(R.P.P - Q.P)) > .35;
}

// Read the defender from the ball, not from the rim. A high-side
// defender can win the pass even while conceding the inside shoulder.
inline bool WaitForSeal(const FMatch &M,int I,int J)
{
    if (M.Phase!=EPlay::Carry || M.Owner!=I || M.Basics ||
        M.HumanControlled(I) || !M.IsTeammate(I,J)) return false;
    const auto &D=M.Data[J];
    const auto &Q=M.A[J];
    const V2 Ball=M.A[I].P, Hoop=M.Rim(M.Team);
    if (!D.InteriorFit(M.IsPlayer(Q.Mark) ? &M.Data[Q.Mark] : nullptr) || D.ArcShot()>45 ||
        Gap(Q.P,Hoop)>4.5 || !M.InFrontcourt(Ball) || Gap(Ball,Q.P)<1.9) return false;
    const V2 Out=Unit(Ball-Q.P);
    const bool Held=Q.Route==ERoute::PostSeal && Q.RouteTime>0 && Q.Velocity.Size()<.6;
    const V2 Catch=Held ? Q.P : M.Lead(Q);
    for (int K:M.RivalOrder(I))
    {
        const auto &R=M.A[K];
        if (R.Down || R.Stun || R.Broken || R.LaidOutByScreen()) continue;
        const double Dist=Gap(R.P,Q.P);
        if (Dist>M.T.Gap+1.) continue;
        const double Behind=(Q.P-R.P)|Out;
        // A clean back cut past a trailing defender is still a live
        // finish. A defended post-up needs a planted ball-side hip.
        if (Behind>.35*Dist && (Held || Q.Cut || Q.Route==ERoute::Roll ||
            (Q.Velocity|Unit(Hoop-Q.P))>=M.T.DriveSpeed)) continue;
        if (K==Q.Mark || LineGap(R.P,Ball,Catch)<=M.PickReach(I,K)+.25) return true;
    }
    return false;
}
}
