#pragma once
#include "SigMoves.h"

// Presentation only. This never changes the selected timing, cost or read.
// Study numbers are the A rows in Reviews/Anim/KAKA_FULL.md.
namespace CarryStudy
{
inline constexpr uint8 Ids[]={2,4,8,10,11,1,5,7,9,6};
// Median support at the floor on both bakes, relative to the exit hand.
inline bool OppositeSupport(uint8 Id)
{
    return Id==10 || Id==1 || Id==9 || Id==6;
}
inline FName Clip(uint8 Id,bool ExitLeft)
{
    return FName(*FString::Printf(TEXT("OB_Carry%02d_%s"),int(Id),ExitLeft?TEXT("L"):TEXT("R")));
}
inline uint8 Select(SigMoves::ETake Take,double Along,double Side,bool Retreating,bool Set,bool Upright,bool Repeat)
{
    using E=SigMoves::ETake;
    switch (Take)
    {
    case E::DropHesitation:
        if (Along>.45 && (Repeat || Side>.38)) return 2;
        return Along>.8 ? 4 : 0;
    case E::Behind:
        if (Repeat && Side>.6) return 1;
        return Along>.2 ? 8 : 0;
    case E::PushCross: return Set && Side>.45 && Along>.1 ? 5 : 0;
    case E::Back: return Side>.32 && (Retreating || Repeat) ? 7 : 0;
    case E::Quick: return Upright && Along>.35 && Side>.12 ? 11 : 0;
    case E::InAndOut:
        if (Side>.8) return 9;
        return Along>.8 ? 6 : 0;
    default: return 0;
    }
}
}
