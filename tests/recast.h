#pragma once
#include "roster/roster.h"

// Play a slot as another roster player. Card ratings stay, so a fixture can isolate style or skill.
inline void Recast(FMatch& M, int I, FName Id) {
    auto& D = M.Data[I];
    const auto* Row = RimBridge::GRosterTable->FindRow(Id);
    D.Id = Id;
    D.Style = Row ? Row->Style : FHeroStyle{};
    D.Hidden = Row ? Row->Hidden : FHiddenRatings{};
    D.SignatureClip = NAME_None;
    RimRoster::GrantSkill(M, I);
}
