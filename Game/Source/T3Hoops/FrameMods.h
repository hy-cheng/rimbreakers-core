#pragma once
#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"

// Frame tuning: forwards handle and pass worse, block better (design/live/BASKETBALL_FIRST.md
// "Frame tuning", design/live/FRAME_BALANCE.md changes 1-3). One shared lookup by body frame,
// keyed by FHooper::ForwardRig (the hero's BodyType). Guards read the neutral row, so every
// field is a no-op for them. Each system reads only its own field:
//   Handle (dribble outcomes, strips, poke exposure, fumbles, card bar)  HandleDelta, FumbleCap,
//                                                                          PlainDribbleExposed  (GP9)
//   Passing                                PassSpeedScale, PassPickBonusM, LobErrorScale       (G1)
//   Blocks and graded contest              BlockReachM, BlockEarlyS, ContestVerticalM          (G3)
//   Box-out                                SealBonus                                           (G4)
// Forward values can be overridden in [FrameMods] in DefaultGame.ini, same key names.
struct FFrameMods
{
    int32 HandleDelta=0;            // Added to Handle wherever Handle is read. Forward -12.
    float FumbleCap=1.f;            // Cap on a contained self-fumble chance (0-1), after its x2.5. Forward 0.35.
    bool PlainDribbleExposed=false; // Locked-down plain dribble opens a 0.18 s poke window per bounce. Forward only.
    float PassSpeedScale=1.f;       // Pass speed multiplier, chest and bounce included. Forward 0.9.
    float PassPickBonusM=0.f;       // Added to a defender's pick/deflect reach against this passer. Forward 0.15.
    float LobErrorScale=1.f;        // Lob and alley-oop placement error multiplier. Forward 1.25.
    float BlockReachM=0.f;          // Ordinary block reach. Special blocks unchanged. Forward 0.15.
    float BlockEarlyS=0.f;          // The ordinary block window opens this much earlier (positive). Forward 0.03.
    float ContestVerticalM=0.f;     // Subtracted from this defender's vertical shortfall in a graded contest, floored at 0. Forward 0.14.
    float SealBonus=0.f;            // Added to the ordinary seal bonus against a guard after 0.12 s inside (20 -> 26). Forward 6.
};

namespace FrameModsDetail
{
inline FFrameMods LoadForward()
{
    FFrameMods F;
    F.HandleDelta=-12;
    F.FumbleCap=.35f;
    F.PlainDribbleExposed=true;
    F.PassSpeedScale=.9f;
    F.PassPickBonusM=.15f;
    F.LobErrorScale=1.25f;
    F.BlockReachM=.15f;
    F.BlockEarlyS=.03f;
    F.ContestVerticalM=.14f;
    F.SealBonus=6.f;
    if (GConfig)
    {
        const TCHAR* S=TEXT("FrameMods");
        GConfig->GetInt(S,TEXT("HandleDelta"),F.HandleDelta,GGameIni);
        GConfig->GetFloat(S,TEXT("FumbleCap"),F.FumbleCap,GGameIni);
        GConfig->GetBool(S,TEXT("PlainDribbleExposed"),F.PlainDribbleExposed,GGameIni);
        GConfig->GetFloat(S,TEXT("PassSpeedScale"),F.PassSpeedScale,GGameIni);
        GConfig->GetFloat(S,TEXT("PassPickBonusM"),F.PassPickBonusM,GGameIni);
        GConfig->GetFloat(S,TEXT("LobErrorScale"),F.LobErrorScale,GGameIni);
        GConfig->GetFloat(S,TEXT("BlockReachM"),F.BlockReachM,GGameIni);
        GConfig->GetFloat(S,TEXT("BlockEarlyS"),F.BlockEarlyS,GGameIni);
        GConfig->GetFloat(S,TEXT("ContestVerticalM"),F.ContestVerticalM,GGameIni);
        GConfig->GetFloat(S,TEXT("SealBonus"),F.SealBonus,GGameIni);
    }
    return F;
}
}

// The frame row for a body: pass FHooper::ForwardRig. Loaded once.
inline const FFrameMods& FrameMods(bool ForwardRig)
{
    static const FFrameMods Guard;
    static const FFrameMods Forward=FrameModsDetail::LoadForward();
    return ForwardRig ? Forward : Guard;
}

// Effective Handle: the rating plus the frame's HandleDelta, floored at 0. Card bars show this.
// FMatch::Start applies it once to FMatch::Data, so every in-match Handle read is effective.
inline int32 EffectiveHandle(int32 Handle,bool ForwardRig)
{
    return FMath::Max(0,Handle+FrameMods(ForwardRig).HandleDelta);
}

// The card's rated Handle back from an in-match (effective) value. Equipment eligibility
// (MinHandle) reads this: no hero loses an equipped move to the frame.
inline int32 RatedHandle(int32 Effective,bool ForwardRig)
{
    return Effective-FrameMods(ForwardRig).HandleDelta;
}

// A hero's frame outside a match (draft and card screens): [Athlete.<Id>] Base=Forward.
inline bool IsForwardHero(FName HeroId)
{
    FString Body;
    return GConfig && GConfig->GetString(*(TEXT("Athlete.")+HeroId.ToString()),TEXT("Base"),Body,GGameIni) &&
        Body.Equals(TEXT("Forward"),ESearchCase::IgnoreCase);
}
