#pragma once
#include "PendingScreen.h"
#include "CourtCamera.h"
#include "InputCoreTypes.h"
#include "CourtGlyphs.h"

// One gameplay layout for UE's combined input and the lobby's individual devices.
struct FCourtBindings
{
    struct FButton
    {
        FKey Key,Pad,Alternate;
        FString Label(const FCourtGlyphs& Glyphs) const;
    };
    struct FDirections
    {
        FKey Up,Left,Down,Right,X,Y;
        FString Label(const FCourtGlyphs& Glyphs) const;
    };
    FDirections Move,Dribble;
    FButton Shoot,Pass,Jump,Pick,Modifier,Turbo,Screen,Skill,Ultimate,Pause;
    bool Trio=false;
    FButton AlleyModifier() const { return {Turbo.Key,Trio ? Screen.Pad : Turbo.Pad,Turbo.Alternate}; }
    FString AlleyLabel(const FCourtGlyphs& G,const TCHAR* Join=TEXT(" + ")) const
    {
        return AlleyModifier().Label(G)+Join+Pass.Label(G);
    }
    const FButton& Secondary() const { return Trio ? Screen : Skill; }

    static const FCourtBindings& Get(int TeamSize=3);
    FString SigHint(FName Hero,const FCourtGlyphs& Glyphs) const;
    FCommands Poll(class APlayerController* PC,bool KeyboardOnly,bool& UsingPad) const;
    // Digital queries address a specific physical device, including XInput user 4.
    using FQuery=TFunctionRef<bool(const FKey&)>;
    FCommands Buttons(bool Gamepad,FQuery Held,FQuery Pressed,FQuery Released) const;
};

// Per physical device. Preserve G6's camera basis while ownership changes.
struct FCourtInput : FCourtSticks
{
    bool Blocked=false;
    FPendingScreen PendingScreen;
    void Cancel(const FMatch& M,V2 Right);
    // On defense Pass is the switch edge. Move supplies its camera-relative aim.
    void Decode(FMatch& M,int I,FCommands& C,float Dt,bool Keyboard,const FCameraBasis& View);
};
