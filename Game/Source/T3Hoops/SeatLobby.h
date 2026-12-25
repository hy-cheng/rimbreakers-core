#pragma once
#include "CourtSeats.h"

// Menu state and physical input polling for the shared court router.
struct FSeatLobby : FCourtSeats
{
    bool Enabled=false, Continue=false, Confirm=false, Cancel=false, Start=false;
    bool Extra=false, ChangeTeams=false, Controls=false;
    struct FMenuInput
    {
        int X=0,Y=0;
        bool Pick=false,Undo=false,Random=false,Ready=false;
    };
    FMenuInput MenuInput[DeviceCount];
    int MenuDevice=0;
    int Row=0, DX=0, DY=0;
#if WITH_EDITOR
    // The offscreen journey shares a desktop with the editor. Keep real key
    // edges, but only accept the keys injected for this input frame.
    bool ReplayMenu=false;
    FKey ReplayOne,ReplayTwo;
#endif
    bool AcceptMenuKey(const FKey& Key) const
    {
#if WITH_EDITOR
        if (ReplayMenu) return Key==ReplayOne || Key==ReplayTwo;
#endif
        return true;
    }
#if PLATFORM_WINDOWS
    static FCommands XboxButtons(const FCourtBindings& Layout,int Buttons,int Tap,int Up);
#endif
    void Poll(class APlayerController* PC,bool Joining);
    int PauseRows(bool Options) const { return Options && !Watching() ? 2 : 4; }
};
