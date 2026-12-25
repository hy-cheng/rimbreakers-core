#include "SeatLobby.h"
#include "FrontAudio.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include <Xinput.h>

namespace
{
// XInput reserves bits 10/11. Track trigger edges alongside digital buttons.
constexpr int CourtLT=0x0400, CourtRT=0x0800;
int CourtButton(const FKey& K)
{
    if (K==EKeys::Gamepad_FaceButton_Left) return XINPUT_GAMEPAD_X;
    if (K==EKeys::Gamepad_FaceButton_Bottom) return XINPUT_GAMEPAD_A;
    if (K==EKeys::Gamepad_FaceButton_Top) return XINPUT_GAMEPAD_Y;
    if (K==EKeys::Gamepad_FaceButton_Right) return XINPUT_GAMEPAD_B;
    if (K==EKeys::Gamepad_Special_Right) return XINPUT_GAMEPAD_START;
    if (K==EKeys::Gamepad_LeftShoulder) return XINPUT_GAMEPAD_LEFT_SHOULDER;
    if (K==EKeys::Gamepad_RightShoulder) return XINPUT_GAMEPAD_RIGHT_SHOULDER;
    if (K==EKeys::Gamepad_LeftTrigger) return CourtLT;
    if (K==EKeys::Gamepad_RightTrigger) return CourtRT;
    return 0;
}
}
FCommands FSeatLobby::XboxButtons(const FCourtBindings& Layout,int Buttons,int Tap,int Up)
{
    return Layout.Buttons(true,
        [&](const FKey& K){ return (Buttons&CourtButton(K))!=0; },
        [&](const FKey& K){ return (Tap&CourtButton(K))!=0; },
        [&](const FKey& K){ return (Up&CourtButton(K))!=0; });
}
#endif

void FSeatLobby::Poll(APlayerController* PC,bool Joining)
{
    const auto& Layout=FCourtBindings::Get(PerTeam());
    auto Held=[&](const FKey& K){ return AcceptMenuKey(K) && PC->IsInputKeyDown(K); };
    auto TapKey=[&](const FKey& K){ return AcceptMenuKey(K) && PC->WasInputKeyJustPressed(K); };
    Confirm=Cancel=Start=Extra=ChangeTeams=false;
    DX=DY=0;
    for (int D=0; D<DeviceCount; ++D)
    {
        auto& Menu=MenuInput[D];
        Menu={};
        FDevice& Dev=Devices[D];
        FCommands C;
        int H=0,V=0;
        if (D==0)
        {
            Dev.Connected=true;
            H=(TapKey(EKeys::D)||TapKey(EKeys::Right))-(TapKey(EKeys::A)||TapKey(EKeys::Left));
            V=(TapKey(EKeys::S)||TapKey(EKeys::Down))-(TapKey(EKeys::W)||TapKey(EKeys::Up));
            Confirm=TapKey(EKeys::Enter) && !Held(EKeys::LeftAlt) && !Held(EKeys::RightAlt);
            Cancel=TapKey(EKeys::Escape);
            Start=TapKey(EKeys::P);
            Extra=TapKey(EKeys::Q);
            ChangeTeams=TapKey(EKeys::X);
            if(Confirm || Cancel || Start || ChangeTeams || Extra || H || V) MenuDevice=0;
            Menu={H,V,Confirm,Cancel,ChangeTeams,Start};
            bool Pad=false;
            C=Layout.Poll(PC,true,Pad);
            Dev.Raw=PadProbe::Sample(PC,false,true,PerTeam());
        }
#if PLATFORM_WINDOWS
        else
        {
            XINPUT_STATE State{};
            bool SecondTestPad=false;
            bool Present=XInputGetState(D-1,&State)==ERROR_SUCCESS;
#if WITH_EDITOR
            // Isolate both menu test pads from physical devices.
            static const bool MenuSweep=FParse::Param(FCommandLine::Get(),TEXT("TeamSelectSweep")) &&
                FParse::Param(FCommandLine::Get(),TEXT("quickplaytestpad"));
            if (MenuSweep) { State={}; Present=false; SecondTestPad=D==2; }
#endif
            // QA on machines without a physical pad. Feed the normal XInput edge and axis decoder.
            static const bool TestPad=FParse::Param(FCommandLine::Get(),TEXT("quickplaytestpad"));
            const bool Virtual=TestPad && (D==1 || SecondTestPad) && !Present;
            if(Virtual)
            {
                Present=true;
                auto Button=[&](FKey Key,uint16 Bit)
                {
                    if(Held(Key) || TapKey(Key)) State.Gamepad.wButtons|=Bit;
                };
                if (SecondTestPad)
                {
                    Button(EKeys::NumPadOne,XINPUT_GAMEPAD_A);
                    Button(EKeys::NumPadTwo,XINPUT_GAMEPAD_B);
                    Button(EKeys::NumPadThree,XINPUT_GAMEPAD_X);
                    Button(EKeys::NumPadFour,XINPUT_GAMEPAD_Y);
                    Button(EKeys::NumPadFive,XINPUT_GAMEPAD_START);
                    Button(EKeys::NumPadSix,XINPUT_GAMEPAD_DPAD_RIGHT);
                }
                else
                {
                    Button(EKeys::J,XINPUT_GAMEPAD_DPAD_LEFT);Button(EKeys::L,XINPUT_GAMEPAD_DPAD_RIGHT);
                    Button(EKeys::I,XINPUT_GAMEPAD_DPAD_UP);Button(EKeys::K,XINPUT_GAMEPAD_DPAD_DOWN);
                    Button(EKeys::N,XINPUT_GAMEPAD_A);Button(EKeys::M,XINPUT_GAMEPAD_B);
                    Button(EKeys::U,XINPUT_GAMEPAD_X);Button(EKeys::O,XINPUT_GAMEPAD_Y);
                    Button(EKeys::H,XINPUT_GAMEPAD_START);
                    State.Gamepad.sThumbLX=short(32767*(Held(EKeys::L)-Held(EKeys::J)));
                    State.Gamepad.sThumbLY=short(32767*(Held(EKeys::I)-Held(EKeys::K)));
                }
            }
            if (!Present)
            {
                if (Joining && Seat(D)>=0) Move(D,Seat(D)<PerTeam() ? 1 : -1);
                Dev={};
                continue;
            }
            const bool NewPad=!Dev.Connected;
            Dev.Connected=true;
            const auto& G=State.Gamepad;
            const int Buttons=(Virtual || FApp::HasFocus()) ?
                G.wButtons | (G.bLeftTrigger>63 ? CourtLT : 0) | (G.bRightTrigger>63 ? CourtRT : 0) : 0;
            if(NewPad) Dev.Buttons=Buttons;
            const int Tap=Buttons & ~Dev.Buttons, Up=Dev.Buttons & ~Buttons;
            Dev.Buttons=Buttons;
            Dev.Raw=(Virtual || FApp::HasFocus()) ? PadProbe::FromXInput(G.wButtons,G.bLeftTrigger,G.bRightTrigger,
                G.sThumbLX,G.sThumbLY,G.sThumbRX,G.sThumbRY,Dev.Raw) : PadProbe::FromXInput(0,0,0,0,0,0,0,Dev.Raw);
            auto Stick=[](int X,int Y)
            {
                V2 Point=V2(X,-Y)/32767.;
                return Point.Size()<.22 ? V2::ZeroVector : Point.GetClampedToMaxSize(1);
            };
            C=XboxButtons(Layout,Buttons,Tap,Up);
            if (Virtual || FApp::HasFocus())
            {
                const V2 Left=Stick(G.sThumbLX,G.sThumbLY),Right=Stick(G.sThumbRX,G.sThumbRY);
                C.Move=Layout.Move.X==EKeys::Gamepad_LeftX ? Left : Right;
                C.Analog=!C.Move.IsNearlyZero(); // speed follows FStickCurve
                C.Flick=Layout.Dribble.X==EKeys::Gamepad_RightX ? Right : Left;
            }
            const int X=(C.Move.X>.6 || (Buttons&XINPUT_GAMEPAD_DPAD_RIGHT))-(C.Move.X<-.6 || (Buttons&XINPUT_GAMEPAD_DPAD_LEFT));
            const int Y=(C.Move.Y>.6 || (Buttons&XINPUT_GAMEPAD_DPAD_DOWN))-(C.Move.Y<-.6 || (Buttons&XINPUT_GAMEPAD_DPAD_UP));
            H=X!=Dev.Horizontal ? X : 0;
            V=Y!=Dev.Vertical ? Y : 0;
            Dev.Horizontal=X;
            Dev.Vertical=Y;
            if(Tap || H || V) MenuDevice=D;
            Menu={H,V,(Tap&XINPUT_GAMEPAD_A)!=0,(Tap&XINPUT_GAMEPAD_B)!=0,
                (Tap&XINPUT_GAMEPAD_X)!=0,(Tap&XINPUT_GAMEPAD_START)!=0};
            Extra|=(Tap&XINPUT_GAMEPAD_Y)!=0;
            ChangeTeams|=Menu.Random;
            Confirm|=Menu.Pick;
            Cancel|=Menu.Undo;
            Start|=Menu.Ready;
        }
#endif
        if (Joining && H)
        {
            const int Before=Seat(D);
            Move(D,H);
            if (Seat(D)!=Before)
                FrontAudio::Play(PC,Before<0 ? FrontAudio::ECue::Join : FrontAudio::ECue::Leave);
        }
        if (H) DX=H;
        if (V) DY=V;
        Dev.Input=C;
    }
}
