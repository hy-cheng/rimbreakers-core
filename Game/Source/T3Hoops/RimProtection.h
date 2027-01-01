#pragma once
#include "Match.h"

namespace RimProtection
{
    inline bool Elite(const FMatch& M,int J)
    {
        const auto& D=M.Data[J];
        return D.Block>=85 && D.Ratings().RimHelp>=80;
    }

    inline double Technique(const FMatch& M,int Defender)
    {
        const auto& D=M.Data[Defender];
        const double Rating=.75*D.Block+.25*D.Ratings().RimHelp;
        return FMath::Clamp((Rating-30.)/60.,0.,1.);
    }

    // Put interior players opposite each other without sending two
    // perimeter players across court to fix a negligible height gap.
    inline float InteriorMatch(const FAthleteRow& A,const FAthleteRow& B)
    {
        auto Fit=[](const FAthleteRow& D) {
            const float Inside=FMath::Clamp((D.Power+D.Ratings().RimHelp-100)/80.f,0.f,1.f);
            return Inside*CourtHeight::Credit(D.CourtInches());
        };
        return Fit(A)*Fit(B);
    }

    // Rank only defenders who can arrive in time. Height, blocking
    // technique and a well-timed leap all contribute to rim coverage.
    inline float Protection(const FMatch& M,int I)
    {
        const auto& D=M.Data[I];
        return .50f*CourtHeight::Credit(D.CourtInches())+
            .30f*float(Technique(M,I))+.20f*(D.Vertical/100.f);
    }

    // Lateral pressure from a real challenge. This never enlarges the
    // collision body or the blocking hand.
    struct FContest
    {
        float ReachM, Shoulder;
    };

    inline FContest Challenge(const FMatch& M,int J)
    {
        const float Size=CourtHeight::Share(M.Data[J].CourtInches());
        const float Skill=float(Technique(M,J));
        const float Frame=Size*(.25f+.75f*Skill);
        return {.24f*Frame,.25f*Skill+.75f*Frame};
    }

    // Maximum correction from the unassisted ball path to the reaching palm.
    // Apply the same allowance to the same measured gap. Timing, facing
    // and block skill still decide whether the palm gets there.
    inline double PalmAllowance(const FMatch& M,int Defender)
    {
        const auto& D=M.Data[Defender];
        const double Gap=FMath::Clamp(D.InchesOver(M.Data[M.Owner])/11.,-1.,1.);
        const double Skill=Technique(M,Defender);
        return .64+.24*Skill+(Gap<0 ? .30 : .05+.02*Skill)*Gap;
    }

    // A bent elbow accounts for half of the height difference at rest.
    // The rest comes through when the defender extends for a high ball.
    inline double Standing(const FMatch& M,int J)
    {
        return 2.27+.5*CourtHeight::InchM*
            CourtHeight::Difference(M.Data[J].CourtInches(),CourtHeight::Reference);
    }

    // Above-shoulder extension only. Keep the same lateral contact radius.
    inline float Extension(const FMatch& M,int J,const FHooper& P)
    {
        if (!M.OrdinaryBlock(P)) return 0;
        const float Arm=.14f*CourtHeight::Share(M.Data[J].CourtInches());
        return Arm*(P.TurboExhausted() ? .8f : 1.f)*FMath::Max(0.f,1-M.Legs.ReachLoss*M.BlockLoad(P));
    }
    inline double HighPoint(const FMatch& M,int J,const FHooper& P)
    {
        return M.AirHeight(P)+Standing(M,J)+Extension(M,J,P);
    }
}
