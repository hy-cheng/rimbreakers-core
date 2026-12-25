#pragma once
#include "CoreMinimal.h"

namespace PosterPair
{
struct FTake { const TCHAR* Tag; double Angle, NearM, FarM, Weight=1; };
// Playback starts at synchronized contact. These bands refer to the original drive.
inline constexpr FTake Takes[] = {
    {TEXT("Cock_Back"),16,2.8,6.9}, {TEXT("Hammer"),0,3.1,5.8},
    {TEXT("Chin_Check"),7,2.8,5.3}, {TEXT("Wing_Spin"),-41,2.9,7.4},
    {TEXT("Step_Over"),0,2.85,6.6}
};
// All five Posterizers_v1 pairs have five frames from body contact to release.
inline constexpr float SlamSpan=5.f/30;
inline FName Clip(int Index, bool Attack, bool GuardAttacker)
{
    return FName(*FString::Printf(TEXT("Poster_%s_%s"),Takes[Index].Tag,
        Attack ? TEXT("Attack") : GuardAttacker ? TEXT("Block_vs_Guard") : TEXT("Block_vs_Forward")));
}
}
