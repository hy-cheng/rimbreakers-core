#include "Match.h"

bool FMatch::CanLegendaryFreeze(int I) const
{
    if (I<0 || I>=PlayerCount() || LegendaryDurationS<=0 || Time<LegendaryDurationS || Clock<LegendaryDurationS)
        return false;
    // Same definition of a scoring kit as CanUltimate. A guest without a kit has no cut-in.
    if (TeamSize==3)
        return !DunkOnly(I) && Data[I].UltimatePoints>0 && !Data[I].UltimatePrimary.IsEmpty() && !Data[I].UltimateName.IsEmpty();
    int32 Stars=0;
    const FString Section=TEXT("Athlete.")+Data[I].Id.ToString();
    return GConfig->GetInt(*Section,TEXT("Rarity"),Stars,GGameIni) && Stars==5;
}

void FMatch::ClearLegendary()
{
    LegendaryLeft=0;
    LegendaryActor=INDEX_NONE;
    for (auto& Slot : MakeArrayView(LateActions,PlayerCount())) Slot={};
}

bool FMatch::ShotClockExpired()
{
    if (Phase==EPlay::Shot || Phase==EPlay::Dunk || RimHit) return false;
    // BackcourtLeft guides AI bring-up urgency only. Possession can
    // continue in either half until the normal shot clock expires.
    if (Clock>0) return false;
    Break(Owner);
    Event(TEXT("SHOT CLOCK"),Owner);
    Restart(1-Team,false,false,true);
    return true;
}

void FMatch::BufferLegendary(FCommands Input)
{
    if (LegendaryLeft>LegendaryBufferS+1.e-6) return;
    for (int I=0;I<PlayerCount();++I)
    {
        auto& Slot=LateActions[I];
        if (Slot.Buffered || (LocalTeams ? Cpu[I] : I!=Selected || Human<0)) continue;
        const auto& C=LocalTeams ? Script[I] : Input;
        // First press wins. Never replay a release, an old held button or a CPU plan.
        FCommands Edge;
        Edge.Move=C.Move;
        Edge.Turbo=C.Turbo;
        Edge.SigHeld=C.SigHeld;
        Edge.Post=C.Post;
        if (C.Ultimate) Edge.Ultimate=true;
        else if (C.Special) Edge.Special=true;
        else if (C.Jump) Edge.Jump=true;
        else if (C.Pass)
        {
            Edge.Pass=true;
            Edge.Lob=C.Lob;
            Edge.OopHeld=C.OopHeld;
            Edge.PlainLob=C.PlainLob;
            Edge.PassTarget=C.PassTarget;
        }
        else if (C.Pick) Edge.Pick=true;
        else if (C.Shoot) Edge.Shoot=true;
        else if (C.Reach) Edge.Reach=true;
        else if (C.Spin || C.Flick.Size()>=T.InputMin) { Edge.Flick=C.Flick; Edge.Spin=C.Spin; }
        else continue;
        Slot={Edge,true};
    }
}
