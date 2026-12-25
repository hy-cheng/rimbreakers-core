#pragma once
#include "CoreMinimal.h"

namespace FrontAudio
{
enum class ECue : uint8
{
    Move, Select, Back, Join, Leave, ShardSnap, PressStart, Flip, Draw, Shuffle, Tear,
    Common, Rare, Epic, Legendary, Equip, NodeSelect, Travel, DraftReveal, Upgrade, Count
};

// Start the sound immediately. Schedule its corresponding visual accent at this offset.
constexpr float Accent(ECue Cue)
{
    switch (Cue)
    {
    case ECue::ShardSnap: return 1.5f;
    case ECue::PressStart: return .30f;
    case ECue::Tear: return .76f;
    case ECue::Epic: return .45f;
    case ECue::Legendary: return 2.f;
    case ECue::Travel: return 1.f;
    default: return 0;
    }
}

const TCHAR* EventName(ECue Cue);
void Play(UObject* Context,ECue Cue,float Offset=0);
void SkipLogo();
}
