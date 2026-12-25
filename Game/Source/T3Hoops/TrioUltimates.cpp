#include "TrioUltimates.h"
#include "LightsOut.h"
#include "Match.h"

namespace TrioUltimates
{
int Bind(const FMatch& M,int I,FVector2D Aim)
{
    if (!M.IsPlayer(I)) return INDEX_NONE;

    const auto& D=M.Data[I];
    const auto& K=D.UltimatePrimary;
    if (M.UltimateBindsMark(I)) return UltimateTracks::Defender(M,I,M.A[I].P);
    if (!D.UltimatePartnerScores && K!="CageStrip" && K!="LaneCutOutlet" &&
        K!="PartnerMonsterDunk") return INDEX_NONE;

    // Six Walls arms on the caster alone. The helper is the outlet.
    return M.UltimatePartner(I,Aim);
}

int VictimMask(const FMatch& M,int I)
{
    if (!M.IsPlayer(I)) return 0;
    const int Rivals=M.TeamMask(1-M.TeamOf(I));
    // A relay finisher can be Ji-Yeon. Only her own call is a pivot.
    if (M.Caller==I && M.UltimateBindsMark(I))
    {
        const int Mark=M.A[I].TargetMark;
        return M.IsPlayer(Mark) ? Rivals&(1<<Mark) : 0;
    }
    return Rivals;
}

FVector2D ResolveRelay(const FMatch& M,int I)
{
    // A missing binding has no interceptable lane.
    return M.IsTeammate(I,M.RelayReceiver) ? M.A[M.RelayReceiver].P : M.Origin;
}
}
