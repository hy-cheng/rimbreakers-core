#pragma once
#include "Match.h"
#include "HeightGroups.h"

namespace RimProtection
{
    inline bool Elite(const FMatch& M,int J)
    {
        const auto& D=M.Data[J];
        return M.TeamSize==3 && D.Block>=85 && D.Ratings().RimHelp>=80;
    }

    inline double Technique(const FMatch& M,int Defender)
    {
        const auto& D=M.Data[Defender];
        const double Rating=.75*D.Block+.25*D.Ratings().RimHelp;
        return FMath::Clamp((Rating-30.)/60.,0.,1.);
    }

    // Maximum correction from the unassisted ball path to the reaching palm.
    // Even matchups keep a contest. Each tier up makes the release harder
    // to reach. A taller defender still has to read and time the play.
    inline double PalmAllowance(const FMatch& M,int Defender)
    {
        const auto& D=M.Data[Defender];
        const int Size=CourtHeight::Tier(D.CourtInches());
        const int Matchup=Size-CourtHeight::Tier(M.Data[M.Owner].CourtInches());
        const double Skill=Technique(M,Defender);
        const double Step=Matchup<0 ? .15 : .025+.01*Skill;
        return .64+.24*Skill+Step*Matchup;
    }

    // Above-shoulder extension only. Keep the same lateral contact radius.
    inline float Extension(const FMatch& M,int J,const FHooper& P)
    {
        if (M.TeamSize!=3 || !M.OrdinaryBlock(P) || !CourtHeight::Large(M.Data[J].CourtInches())) return 0;
        return .14f*(P.TurboExhausted() ? .8f : 1.f)*FMath::Max(0.f,1-M.Legs.ReachLoss*M.BlockLoad(P));
    }
}
