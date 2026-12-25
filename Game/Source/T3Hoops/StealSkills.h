#pragma once

#include "Match.h"

namespace StealSkills
{
struct FTuning
{
    float Even=.40f, PerPoint=.005f, Min=.20f, Max=.60f;
    float ArrivalM=1.1f, LaneS=.20f, TellM=.95f;

    FTuning()
    {
        auto Read=[](const TCHAR* Key,float& Out) { GConfig->GetFloat(TEXT("StealSkills"),Key,Out,GGameIni); };
        Read(TEXT("Even"),Even);
        Read(TEXT("PerPoint"),PerPoint);
        Read(TEXT("MinChance"),Min);
        Read(TEXT("MaxChance"),Max);
        Read(TEXT("ArrivalM"),ArrivalM);
        Read(TEXT("LaneS"),LaneS);
        Read(TEXT("TellM"),TellM);
    }
};

inline const FTuning& Rules()
{
    static const FTuning R;
    return R;
}

// Body distance starts a reach. At impact the defender must be able to
// touch the exposed ball as well. A deliberate wide repeat is still risky.
inline bool InReach(const FMatch& M,int I,V2 Pocket,bool Wide=false)
{
    if (M.TeamSize!=3) return true;
    const double Hands=FMath::Clamp((M.StealRating(I)-50.)*.001,-.05,.05);
    const double Reach=M.Phase==EPlay::Tell ? Rules().TellM+.12 :
        Wide ? M.T.StealRange : M.T.StealRange-.15;
    const auto& P=M.A[I];
    const V2 To=Pocket-P.P;
    return To.Size()<=Reach+Hands && (P.Face|To)>=0;
}

// One draw per paid activation, independent of previews, frame rate and dribble rolls.
inline bool Draw(const FMatch& M,int I)
{
    const auto& R=Rules();
    const float Chance=FMath::Clamp(R.Even+R.PerPoint*(M.Data[I].Steal-M.Data[M.Owner].Handle),R.Min,R.Max);
    const uint32 Key=HashCombineFast(uint32(M.Audit.Seed),HashCombineFast(uint32(I),uint32(M.SpecialGrants[I])));
    return FRandomStream(int32(Key)).FRand()<Chance;
}
}
