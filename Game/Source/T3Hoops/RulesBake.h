#pragma once
#include "HoopsData.h"

#if WITH_EDITOR
// The -Tables bake of DT_AbilitiesV2 and the DT_Rules QuickMatch row (UHoopsAssetsCommandlet).
// T3.Rules.BakedTableParity rebuilds both from the authored sources through these same calls
// and compares every reflected field with the shipped tables, so a data change committed
// without a re-bake fails the suite instead of shipping stale values.
// Every file these read must also be in Game/Build/Release.py BAKE_SOURCES for committed lanes.

// Fills Roster from design/ABILITIES_V2.json text. Returns the import problems, empty on success.
TArray<FString> BakeRoster(UDataTable& Roster, const FString& Json);
// Builds the QuickMatch rules row. Returns 0, or the commandlet's failure code (3 or 4).
int32 BakeCourtRules(FCourtRules& Rules, const UDataTable& Roster);
#endif
