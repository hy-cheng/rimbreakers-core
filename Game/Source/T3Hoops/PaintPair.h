#pragma once
#include "Match.h"

class UAnimSequence;

// One HUD-owned selection, sampled before either mesh evaluates.
struct FPaintPair
{
    enum class EKind:uint8 { None, Wall, Veer, Air, Power, Ride, Bump, Chase, Post };
    struct FCue
    {
        FName Clip;
        float Frame=0, Alpha=0;
        bool Mirror=false,KeepArms=false;
        UAnimSequence* Sequence=nullptr;
    };
    FCue Attack,Guard;
    EKind Kind=EKind::None;
    int H=-1,D=-1,Trip=-1;
    float Start=0,Last=-1,ULast=-1;
    bool Mirror=false,WasLay=false;
    void Update(const FMatch& M);
    bool Claims(int I) const { return Attack.Alpha>0 && (I==H || I==D); }
    const FCue* For(int I) const { return Claims(I) ? (I==H ? &Attack : &Guard) : nullptr; }
};
