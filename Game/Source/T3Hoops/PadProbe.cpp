#include "PadProbe.h"
#include "CourtControls.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
struct FPadKey { EPadButton Button; const FKey* Key; const TCHAR* Name; uint16 XInput; };
const FPadKey& Entry(EPadButton B)
{
    static const FPadKey Table[]={
        {EPadButton::A,&EKeys::Gamepad_FaceButton_Bottom,TEXT("A"),0x1000},
        {EPadButton::B,&EKeys::Gamepad_FaceButton_Right,TEXT("B"),0x2000},
        {EPadButton::X,&EKeys::Gamepad_FaceButton_Left,TEXT("X"),0x4000},
        {EPadButton::Y,&EKeys::Gamepad_FaceButton_Top,TEXT("Y"),0x8000},
        {EPadButton::LB,&EKeys::Gamepad_LeftShoulder,TEXT("LB"),0x0100},
        {EPadButton::RB,&EKeys::Gamepad_RightShoulder,TEXT("RB"),0x0200},
        {EPadButton::LT,&EKeys::Gamepad_LeftTrigger,TEXT("LT"),0},
        {EPadButton::RT,&EKeys::Gamepad_RightTrigger,TEXT("RT"),0},
        {EPadButton::LS,&EKeys::Gamepad_LeftThumbstick,TEXT("LS"),0x0040},
        {EPadButton::RS,&EKeys::Gamepad_RightThumbstick,TEXT("RS"),0x0080},
        {EPadButton::Up,&EKeys::Gamepad_DPad_Up,TEXT("Up"),0x0001},
        {EPadButton::Down,&EKeys::Gamepad_DPad_Down,TEXT("Down"),0x0002},
        {EPadButton::Left,&EKeys::Gamepad_DPad_Left,TEXT("Left"),0x0004},
        {EPadButton::Right,&EKeys::Gamepad_DPad_Right,TEXT("Right"),0x0008},
        {EPadButton::Start,&EKeys::Gamepad_Special_Right,TEXT("Start"),0x0010},
        {EPadButton::Back,&EKeys::Gamepad_Special_Left,TEXT("Back"),0x0020},
    };
    static_assert(UE_ARRAY_COUNT(Table)==int(EPadButton::Count));
    return Table[int(B)];
}
constexpr float TriggerDown=.25f; // FCourtBindings::Poll's analog trigger threshold

void Edges(FPadRaw& R,uint32 Before)
{
    R.Pressed=R.Held&~Before;
    R.Released=Before&~R.Held;
}
}

const TCHAR* FPadRaw::Name(EPadButton B) { return Entry(B).Name; }
const FKey& PadProbe::Key(EPadButton B) { return *Entry(B).Key; }

bool PadProbe::Parse(const FString& Name,EPadButton& Out)
{
    for (int I=0;I<int(EPadButton::Count);++I)
        if (Name.Equals(Entry(EPadButton(I)).Name,ESearchCase::IgnoreCase)) { Out=EPadButton(I); return true; }
    return false;
}

FPadRaw PadProbe::Sample(const APlayerController* PC,bool UsingPad,bool Keyboard,int TeamSize)
{
    FPadRaw R;
    R.UsingPad=UsingPad;
    R.FromKeyboard=Keyboard;
    if (!PC) return R;
    R.Connected=true;
    if (Keyboard)
    {
        const auto& L=FCourtBindings::Get(TeamSize);
        auto Query=[PC](const FCourtBindings::FButton& B,bool (APlayerController::*Fn)(FKey) const)
        {
            return (PC->*Fn)(B.Key) || (B.Alternate.IsValid() && (PC->*Fn)(B.Alternate));
        };
        for (const FCourtBindings::FButton* B:{&L.Shoot,&L.Pass,&L.Jump,&L.Pick,&L.Modifier,&L.Turbo,&L.Secondary(),&L.Ultimate,&L.Pause})
            for (int I=0;I<int(EPadButton::Count);++I)
                if (Key(EPadButton(I))==B->Pad)
                {
                    const uint32 Bit=FPadRaw::Bit(EPadButton(I));
                    if (Query(*B,&APlayerController::IsInputKeyDown)) R.Held|=Bit;
                    if (Query(*B,&APlayerController::WasInputKeyJustPressed)) R.Pressed|=Bit;
                    if (Query(*B,&APlayerController::WasInputKeyJustReleased)) R.Released|=Bit;
                }
        auto Axis=[PC](const FCourtBindings::FDirections& D,float& X,float& Y)
        {
            X=float(PC->IsInputKeyDown(D.Right))-float(PC->IsInputKeyDown(D.Left));
            Y=float(PC->IsInputKeyDown(D.Up))-float(PC->IsInputKeyDown(D.Down));
        };
        Axis(L.Move,R.LX,R.LY);
        Axis(L.Dribble,R.RX,R.RY);
        R.LT=R.Down(EPadButton::LT);
        R.RT=R.Down(EPadButton::RT);
        return R;
    }
    for (int I=0;I<int(EPadButton::Count);++I)
    {
        const FKey& K=Key(EPadButton(I));
        const uint32 Bit=FPadRaw::Bit(EPadButton(I));
        if (PC->IsInputKeyDown(K)) R.Held|=Bit;
        if (PC->WasInputKeyJustPressed(K)) R.Pressed|=Bit;
        if (PC->WasInputKeyJustReleased(K)) R.Released|=Bit;
    }
    R.LX=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    R.LY=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
    R.RX=PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX);
    R.RY=PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY);
    R.LT=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
    R.RT=PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
    // Gameplay treats an analog trigger past .25 as held (FCourtBindings::Poll).
    if (R.LT>TriggerDown) R.Held|=FPadRaw::Bit(EPadButton::LT);
    if (R.RT>TriggerDown) R.Held|=FPadRaw::Bit(EPadButton::RT);
    return R;
}

FPadRaw PadProbe::FromXInput(uint16 Buttons,uint8 LeftTrigger,uint8 RightTrigger,
    int16 LX,int16 LY,int16 RX,int16 RY,const FPadRaw& Previous)
{
    FPadRaw R;
    R.Connected=R.UsingPad=true;
    for (int I=0;I<int(EPadButton::Count);++I)
        if (Entry(EPadButton(I)).XInput & Buttons) R.Held|=FPadRaw::Bit(EPadButton(I));
    R.LT=LeftTrigger/255.f;
    R.RT=RightTrigger/255.f;
    // FSeatLobby::Poll counts a trigger above 63 as pressed.
    if (LeftTrigger>63) R.Held|=FPadRaw::Bit(EPadButton::LT);
    if (RightTrigger>63) R.Held|=FPadRaw::Bit(EPadButton::RT);
    auto Norm=[](int16 V){ return FMath::Clamp(V/32767.f,-1.f,1.f); };
    R.LX=Norm(LX); R.LY=Norm(LY); R.RX=Norm(RX); R.RY=Norm(RY);
    Edges(R,Previous.Connected ? Previous.Held : R.Held);
    return R;
}
