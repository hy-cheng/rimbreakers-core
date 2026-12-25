#pragma once
#include "TripleThreat.h"
#include "PostUp.h"

// Presentation only. A handoff never starts a shot, extends a read or moves the root.
namespace PivotTakes
{
struct FSample
{
    FName Clip;
    float Phase;
};

inline FSample Select(const TripleThreat::FState& S, const FPostState& Post,
                      const FPostRules& Rules, FName Base, FName Threat, FName Previous,
                      float Phase, float Charge)
{
    using TripleThreat::EMove;
    if (S.Move==EMove::Settle && Threat=="TT_Catch")
        return {"TT_K17_B05",Phase};
    if (S.Move==EMove::Jab && (Threat=="TT_Jab_R" || Threat=="TT_Jab_L"))
    {
        if (S.Fakes>1 && (Previous=="TT_Pump" || Previous=="TT_K17_B10"))
            return {"TT_K17_B10",Phase};
        if (S.Side>0)
            return {"TT_K17_B04",Phase};
    }
    if (Threat=="TT_Reset" && (Previous=="TT_K17_B04" || Previous=="TT_Jab_L" ||
                                Previous=="TT_Jab_R" || Previous=="TT_K17_C08"))
        return {"TT_K17_C08",Phase};
    if (Threat.IsNone())
    {
        if (Post.Active && Post.Drop && Base=="Power_Drop_Step" && Rules.DropS>0)
            return {"TT_K17_B08",Post.Age/Rules.DropS};
        if (Post.Active && Post.Hook && Base=="Hook_Left" && Rules.HookS>0)
            return {"TT_K17_B09",Post.Age/Rules.HookS};
        if (Base=="OB_Catch_Shoot" && Charge>0 && Charge<.5f &&
            (Previous=="OB_Catch_Move" || Previous=="TT_K17_B07"))
            return {"TT_K17_B07",2.f*Charge};
    }
    return {NAME_None,0.f};
}
}
