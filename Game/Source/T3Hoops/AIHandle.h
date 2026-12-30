#pragma once
#include "ContextPicker.h"
#include "Scouting.h"

namespace HoopsAI
{
// Sample once from the shared move pool without advancing any simulation RNG.
// A replan at the same spot in the same touch must not fish for a better move.
inline FRandomStream HandleRolls(const FPlanRead &R)
{
    const uint32 Game = HashCombine(GetTypeHash(R.M.Audit.Seed), GetTypeHash(R.M.Id));
    const uint32 Touch = HashCombine(GetTypeHash(R.I), GetTypeHash(R.P.LastCross));
    return FRandomStream(HashCombine(Game, Touch));
}

// A skilled finisher can turn over a shorter guard even without a strength
// advantage. Keep the actual displacement on the ordinary post contact rules.
inline bool CanSealHigh(const FMatch &M,int I,int J)
{
    if (M.TeamSize!=3 || !M.IsPlayer(J) || M.TeamOf(I)==M.TeamOf(J)) return false;
    const auto &A=M.Data[I], &D=M.Data[J];
    return D.CourtInches()>0 && A.CourtInches()-D.CourtInches()>=6 &&
        A.Power>=D.Power && A.InsideShot()>=70 && A.Ratings().Contact>=60;
}

inline bool CanBackDown(const FMatch &M,int I,int J)
{
    return M.IsPlayer(J) && M.TeamOf(I)!=M.TeamOf(J) &&
        (((M.Data[I].Power>=75 || M.Data[I].Finish>=80) && M.PostEdge(I,J)>=10) || CanSealHigh(M,I,J));
}

SigMoves::FSpotRead HandleSpot(const FPlanRead &R);
bool PlayInterior(const FPlanRead &R, FIntent &N);
void RecordHandle(FMatch &G, const FPlanRead &R, const FCommands &C);
}
