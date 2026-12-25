#include "CourtGlyphs.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"

namespace
{
struct FCourtGlyphEntry { const TCHAR* Xbox; const TCHAR* Sony; };
constexpr FCourtGlyphEntry CourtGlyphTable[]={
    {TEXT("A"),TEXT("\u2715")},
    {TEXT("B"),TEXT("\u25CB")},
    {TEXT("X"),TEXT("\u25A1")},
    {TEXT("Y"),TEXT("\u25B3")},
    {TEXT("LB"),TEXT("L1")},
    {TEXT("RB"),TEXT("R1")},
    {TEXT("LT"),TEXT("L2")},
    {TEXT("RT"),TEXT("R2")},
    {TEXT("LS"),TEXT("L3")},
    {TEXT("RS"),TEXT("R3")},
    {TEXT("START"),TEXT("OPTIONS")},
    {TEXT("BACK"),TEXT("TOUCHPAD / SHARE-CREATE")}
};
}

FCourtGlyphs FCourtGlyphs::Identify(bool Pad,const FString& Identity)
{
    if (!Pad) return {ECourtFamily::Keyboard};
    const FString Id=Identity.ToUpper().Replace(TEXT(" "),TEXT("")).Replace(TEXT("PID&"),TEXT("PID_"));
    const bool Sony=Id.Contains(TEXT("VID_054C")) || Id.Contains(TEXT("VID&0002054C"));
    const bool KnownProduct=Id.Contains(TEXT("PID_05C4")) || Id.Contains(TEXT("PID_09CC")) ||
        Id.Contains(TEXT("PID_0CE6")) || Id.Contains(TEXT("PID_0DF2"));
    const FString Name=Id.Replace(TEXT("_"),TEXT("")).Replace(TEXT("-"),TEXT(""));
    const bool Named=Name.Contains(TEXT("DUALSENSE")) || Name.Contains(TEXT("DUALSHOCK4")) ||
        Name==TEXT("DUALSHOCK") || Name==TEXT("WINDUALSHOCK") ||
        Name.Contains(TEXT("PS4CONTROLLER")) || Name.Contains(TEXT("PS5CONTROLLER")) ||
        Name.Contains(TEXT("PLAYSTATION")) || Name==TEXT("DS4") || Name==TEXT("PS4") || Name==TEXT("PS5");
    return {Named || (Sony && KnownProduct) ? ECourtFamily::PlayStation : ECourtFamily::Xbox};
}

FCourtGlyphs FCourtGlyphs::ForDevice(int Device,APlayerController* PC)
{
    if (Device==0 && !PC) return {ECourtFamily::Keyboard};
    // Follow the same platform user as UE's XInput interface. Never infer a pad's
    // family from other attached hardware, or treat generic Wireless Controller as Sony.
    if (const auto* Inputs=UInputDeviceSubsystem::Get())
    {
        const ULocalPlayer* Local=PC ? PC->GetLocalPlayer() : nullptr;
        auto& Mapper=IPlatformInputDeviceMapper::Get();
        const auto User=Device<=0 && Local ? Local->GetPlatformUserId() :
            Mapper.GetPlatformUserForUserIndex(FMath::Max(0,Device-1));
        const auto Latest=Inputs->GetMostRecentlyUsedHardwareDevice(User);
        auto FamilyOf=[](const FHardwareDeviceIdentifier& Hardware)
        {
            const auto Name=Identify(true,Hardware.HardwareDeviceIdentifier.ToString());
            return Name.IsSony() ? Name : Identify(true,Hardware.InputClassName.ToString());
        };
        // A UE gamepad may drive menu actions without owning an XInput slot.
        // Only the actively used device can override the keyboard menu default.
        if (Device==0)
            return FamilyOf(Latest).IsSony() ? FCourtGlyphs{ECourtFamily::PlayStation} : FCourtGlyphs{ECourtFamily::Keyboard};
        if (Latest.PrimaryDeviceType==EHardwareDevicePrimaryType::Gamepad ||
            Latest.PrimaryDeviceType==EHardwareDevicePrimaryType::Unspecified)
            return FamilyOf(Latest);
        const auto Id=Inputs->GetLatestDeviceOfType(User,EHardwareDevicePrimaryType::Gamepad);
        if (Id.IsValid()) return FamilyOf(Inputs->GetInputDeviceHardwareIdentifier(Id));
    }
    return {Device==0 ? ECourtFamily::Keyboard : ECourtFamily::Xbox};
}

FString FCourtGlyphs::Key(const FString& Xbox) const
{
    if (IsSony())
        for (const auto& Entry:CourtGlyphTable)
            if (Xbox==Entry.Xbox) return Entry.Sony;
    return Xbox;
}

FString FCourtGlyphs::Prompt(const TCHAR* Pattern) const
{
    // Expand explicit key tokens only. Never rewrite letters inside ordinary text.
    FString Out;
    const TCHAR* Start=Pattern;
    while (const TCHAR* Open=FCString::Strchr(Start,'{'))
    {
        const TCHAR* Close=FCString::Strchr(Open+1,'}');
        if (!Close) break;
        Out.AppendChars(Start,int32(Open-Start));
        Out+=Key(FString(int32(Close-Open-1),Open+1));
        Start=Close+1;
    }
    return Out+Start;
}
