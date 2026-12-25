#pragma once
#include "Match.h"

namespace HangProof
{
constexpr int Seed=1554;

// Stopped right-hand gather. Move only the mark to the weak side so
// the normal graded read can select Hang before the scoop fallback.
inline void PlaceMark(FMatch& M, V2 Dir)
{
    auto& Mark=M.A[M.First(1)];
    Mark.P=M.A[0].P-Dir*.35+V2(-Dir.Y,Dir.X)*1.31;
    Mark.Face=(M.A[0].P-Mark.P).GetSafeNormal();
}
}
