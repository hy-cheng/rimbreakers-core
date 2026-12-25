#pragma once
#include "CoreMinimal.h"

struct FMatch;

namespace TrioUltimates
{
    // Called on the live match or an AI observation. No writes or random draws.
    // A pivot binds an opponent in TargetMark. Relays bind a teammate in
    // RelayReceiver. An absent target never falls back to slot zero.
    int Bind(const FMatch& Match,int Caster,FVector2D Aim);

    // Candidate mask only. UltimateReaches still owns hand height, range, time,
    // reaction priority and the once-per-defender ledger.
    int VictimMask(const FMatch& Match,int Caster);

    // End of the scoring pass seen by Dead Angle during the tell.
    FVector2D ResolveRelay(const FMatch& Match,int Caller);
}
