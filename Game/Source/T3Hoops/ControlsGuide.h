#pragma once
#include "CourtControls.h"

struct FControlsPager
{
    bool Advanced=false;

    // Seated play already supplies a debounced horizontal edge from the lobby.
    void Navigate(int Horizontal)
    {
        if (Horizontal) Advanced=!Advanced;
    }
    void Direct(FCourtBindings::FQuery Pressed)
    {
        const bool Left=Pressed(EKeys::Left) || Pressed(EKeys::Gamepad_DPad_Left);
        const bool Right=Pressed(EKeys::Right) || Pressed(EKeys::Gamepad_DPad_Right);
        Navigate(int(Right)-int(Left));
    }
};

// The pause menu and direct-match overlay share these device-specific rows.
struct FControlsGuide
{
    struct FRow { FString Button,Action; };
    using FColumn=TArray<FRow,TInlineAllocator<8>>;
    FColumn Offense,Defense;
    FRow Pause;

    struct FTip { FString Title,Sentence; };
    using FTips=TArray<FTip,TInlineAllocator<8>>;
    static FTips AdvancedTips(const FCourtBindings& Map,const FCourtGlyphs& Device)
    {
        const FString Pass=Map.Pass.Label(Device),Shoot=Map.Shoot.Label(Device);
        const FString Jump=Map.Jump.Label(Device);
        const FString Faces=Pass+TEXT("/")+Shoot+TEXT("/")+Map.Pick.Label(Device)+TEXT("/")+Jump;
        FTips Tips;
        Tips.Add(FTip{TEXT("ALLEY-OOP"),TEXT("Press ")+Map.AlleyLabel(Device)+
            TEXT(" to lob to a teammate cutting to the rim.")});
        Tips.Add(FTip{TEXT("POST OFFENSE"),TEXT("Hold ")+Jump+TEXT(" near the paint to back down, then press ")+
            Shoot+TEXT(" to shoot or ")+Pass+TEXT(" to pass out.")});
        Tips.Add(FTip{TEXT("SIGNATURE MOVES"),TEXT("Hold ")+Map.Modifier.Label(Device)+
            TEXT(" and press the button for your equipped move (")+Faces+TEXT(").")});
        Tips.Add(FTip{TEXT("PUMP FAKE"),TEXT("Tap ")+Shoot+TEXT(" to make your defender jump, then drive or shoot.")});
        if (Map.Trio)
            Tips.Add(FTip{TEXT("PICK & ROLL"),TEXT("Press ")+Map.Screen.Label(Device)+
                TEXT(" for a screen, then drive or pass to the teammate rolling to the rim.")});
        Tips.Add(FTip{TEXT("SHOT TIMING"),TEXT("Release ")+Shoot+TEXT(" at the top of your jump for a green release.")});
        Tips.Add(FTip{TEXT("POSTER DUNKS"),TEXT("Highflyers with a high Finish rating can dunk over defenders with a running start.")});
        return Tips;
    }

    FControlsGuide(const FCourtBindings& Map,const FCourtGlyphs& Device,const SigMoves::FSlots& Slots)
    {
        const FString Move=Map.Move.Label(Device),Pass=Map.Pass.Label(Device);
        const FString Shoot=Map.Shoot.Label(Device),Turbo=Map.Turbo.Label(Device);
        const FString Ultimate=Map.Ultimate.Label(Device),Modifier=Map.Modifier.Label(Device);
        Offense.Add(FRow{Move,TEXT("MOVE")});
        Offense.Add(FRow{Pass,TEXT("PASS")});
        Offense.Add(FRow{Shoot,TEXT("SHOOT / DUNK")});
        Offense.Add(FRow{Map.Pick.Label(Device),TEXT("DRIBBLE MOVE")});
        Offense.Add(FRow{Turbo,TEXT("TURBO")});
        if (Map.Trio) Offense.Add(FRow{Map.Screen.Label(Device),TEXT("CALL SCREEN")});
        Offense.Add(FRow{Ultimate,TEXT("ULTIMATE")});

        auto Bound=[&](const FCourtBindings::FButton& Button)
        {
            return (Device.IsPad() ? Button.Pad : Button.Key).IsValid();
        };
        if (Bound(Map.Modifier))
        {
            FString Keys;
            auto Include=[&](SigMoves::EMove MoveType,const FCourtBindings::FButton& Button)
            {
                if (MoveType==SigMoves::EMove::Empty || !Bound(Button)) return;
                if (Device.IsPad()) Keys=TEXT("FACE");
                else
                {
                    if (!Keys.IsEmpty()) Keys+=TEXT("/");
                    Keys+=Button.Label(Device);
                }
            };
            Include(Slots.X,Map.Shoot);
            Include(Slots.A,Map.Pass);
            Include(Slots.B,Map.Pick);
            Include(Slots.Y,Map.Jump);
            if (!Keys.IsEmpty()) Offense.Add(FRow{Modifier+TEXT(" + ")+Keys,TEXT("SIGNATURE MOVE")});
        }

        Defense.Add(FRow{Move,TEXT("MOVE")});
        Defense.Add(FRow{Pass,TEXT("SWITCH PLAYER")});
        Defense.Add(FRow{Shoot,TEXT("STEAL")});
        Defense.Add(FRow{Map.Jump.Label(Device),TEXT("BLOCK / REBOUND")});
        Defense.Add(FRow{Turbo,TEXT("TURBO")});
        Defense.Add(FRow{Modifier,TEXT("LOCKDOWN")});
        Defense.Add(FRow{Ultimate,TEXT("ULTIMATE")});
        Pause={Map.Pause.Label(Device),TEXT("PAUSE")};
    }
};
