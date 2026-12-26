#pragma once
#include "roster/roster.h"

// Play a slot as another roster player. Card ratings stay, so a fixture can isolate style or skill.
inline void Recast(FMatch& M, int I, FName Id) {
    auto& D = M.Data[I];
    const auto* Found = RimBridge::GRosterTable->FindRow(Id);
    const FAthleteRow Row = Found ? *Found : FAthleteRow{};
    D.Id = Id;
    D.Style = Row.Style;
    D.Hidden = Row.Hidden;
    D.SigX = Row.SigX;
    D.SigA = Row.SigA;
    D.SigB = Row.SigB;
    D.SigY = Row.SigY;
    D.SignatureClip = NAME_None;
    RimRoster::GrantSkill(M, I);
}
