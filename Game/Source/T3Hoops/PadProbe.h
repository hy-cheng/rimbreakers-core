#pragma once
#include "CoreMinimal.h"

// Raw controller state for the input display and the virtual-pad sweep.
// It only reports what the device sent. Decoding into FCommands stays in
// CourtControls, so there is still a single gameplay input path.
enum class EPadButton : uint8 { A,B,X,Y,LB,RB,LT,RT,LS,RS,Up,Down,Left,Right,Start,Back,Count };

struct FPadRaw
{
    uint32 Held=0, Pressed=0, Released=0; // bit (1<<EPadButton)
    float LX=0, LY=0, RX=0, RY=0;          // -1..1, +Y is stick up, no deadzone applied
    float LT=0, RT=0;                      // 0..1
    bool UsingPad=false;                   // CourtControls' last-device flag
    bool FromKeyboard=false;               // bits come from the keys the court layout maps
    bool Connected=false;

    static uint32 Bit(EPadButton B) { return 1u<<uint32(B); }
    bool Down(EPadButton B) const { return (Held&Bit(B))!=0; }
    bool Tapped(EPadButton B) const { return (Pressed&Bit(B))!=0; }
    static const TCHAR* Name(EPadButton B);
};

namespace PadProbe
{
    // UE's combined input for one player controller. Keyboard=true reads the
    // keys bound by FCourtBindings into the same pad bits (rebinds honoured).
    FPadRaw Sample(const class APlayerController* PC,bool UsingPad,bool Keyboard=false,int TeamSize=3);
    // A physical XInput state read by the local-seat lobby. Edges come from Previous.
    FPadRaw FromXInput(uint16 Buttons,uint8 LeftTrigger,uint8 RightTrigger,
        int16 LX,int16 LY,int16 RX,int16 RY,const FPadRaw& Previous);
    // The UE gamepad key for a button, e.g. EKeys::Gamepad_FaceButton_Left for X.
    const struct FKey& Key(EPadButton B);
    bool Parse(const FString& Name,EPadButton& Out);
}

// Why a pressed RB or LB did nothing. Sent through FMatch::UI_InputDenied.
enum class EInputDeny : int32
{
    SkillNoPower=1,       // no full team POWER segment
    SkillNotLegal=2,      // has POWER but the skill's situation does not apply
    UltimateNotCharged=3, // this athlete's Ultimate dial is not full
    UltimateNotLegal=4,   // charged but the Ultimate's situation does not apply
    NotControlled=5,      // busy (mid move, down, dead ball): press consumed
};
