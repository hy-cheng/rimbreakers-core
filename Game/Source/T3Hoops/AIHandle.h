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
    return A.InchesOver(D)>=6 &&
        A.Power>=D.Power && A.InsideShot()>=70 && A.Ratings().Contact>=60;
}

inline bool CanBackDown(const FMatch &M,int I,int J)
{
    return M.IsPlayer(J) && M.TeamOf(I)!=M.TeamOf(J) &&
        (((M.Data[I].Power>=75 || M.Data[I].Finish>=80) && M.PostEdge(I,J)>=10) || CanSealHigh(M,I,J));
}

// A mismatch earns first look. A strong post player can also work an
// even matchup, or use a smaller reach edge with a good contact finish.
// Facing away is a position to pivot from, never a reason to back down.
inline bool CanStartPost(const FMatch &M,int I,int J)
{
    if (!M.IsPlayer(I) || !M.IsPlayer(J) || M.TeamOf(I)==M.TeamOf(J)) return false;
    if (CanBackDown(M,I,J)) return true;
    const auto &A=M.Data[I], &D=M.Data[J];
    if (M.PostEdge(I,J)<0) return false;
    return A.Power>=75 || (A.InchesOver(D)>=3 &&
        A.InsideShot()>=70 && A.Ratings().Contact>=60);
}

// To leave the perimeter for a seal, bring either a real height
// advantage or the strength and scoring skill to play through a peer.
inline bool SeekPost(const FMatch &M,int I,int J)
{
    if (!CanBackDown(M,I,J)) return false;
    const auto& A=M.Data[I];
    return A.InchesOver(M.Data[J])>=3 || (A.Power>=75 && A.InsideShot()>=75);
}

SigMoves::FSpotRead HandleSpot(const FPlanRead &R);
bool PlayInterior(const FPlanRead &R, FIntent &N, int PostOutlet=INDEX_NONE);
void RecordHandle(FMatch &G, const FPlanRead &R, const FCommands &C);
}
