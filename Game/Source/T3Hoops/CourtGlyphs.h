#pragma once
#include "CoreMinimal.h"

enum class ECourtFamily : uint8 { Keyboard, Xbox, PlayStation };

// Presentation only. Bindings remain Unreal keys, including on remapped controls.
struct FCourtGlyphs
{
    ECourtFamily Family;
    bool IsPad() const { return Family!=ECourtFamily::Keyboard; }
    bool IsSony() const { return Family==ECourtFamily::PlayStation; }
    static FCourtGlyphs Identify(bool Pad,const FString& Identity);
    // 0 = keyboard, 1..4 = lobby pads, INDEX_NONE = UE's active local player.
    static FCourtGlyphs ForDevice(int Device,class APlayerController* PC=nullptr);
    FString Key(const FString& Xbox) const;
    FString Prompt(const TCHAR* Pattern) const;
    FString Power() const { return IsPad() ? Key(TEXT("RB")) : TEXT("[R]"); }
    FString Ultimate() const { return IsPad() ? Key(TEXT("LB")) : TEXT("[T]"); }
    FString GuideTitle() const { return IsSony() ? TEXT("PAUSED   /   PLAYSTATION CONTROLS") : TEXT("PAUSED   /   CONTROLS"); }
};
