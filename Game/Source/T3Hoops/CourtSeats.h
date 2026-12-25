#pragma once
#include "CourtControls.h"
#include "PadProbe.h"

// The travel layout records joined devices. Live selections and temporary CPU
// substitutes stay local to this match. Device 0 is the keyboard, 1..4 XInput.
struct FCourtSeats
{
    static constexpr int LocalLimit=4, DeviceCount=LocalLimit+1;
    struct FDevice
    {
        bool Connected=false;
        int Buttons=0, Horizontal=0, Vertical=0;
        FCommands Input;
        FCourtInput Sticks;
        FPadRaw Raw; // last hardware sample, for the input display
    };
    FDevice Devices[DeviceCount];
    bool Paused=false;
    // Device 0 is the keyboard in pad terms (FromKeyboard), 1..4 the XInput pads as read.
    const FPadRaw& Raw(int Device) const { static const FPadRaw None; return Device>=0 && Device<DeviceCount ? Devices[Device].Raw : None; }

    FCourtSeats() { Reset(2); }
    explicit FCourtSeats(int Size) { Reset(Size); }
    void Reset(int Size);
    int PerTeam() const { return Slots.Num()/2; }
    int DeviceAt(int Slot) const { return Slots.IsValidIndex(Slot) ? Slots[Slot] : INDEX_NONE; }
    bool HasHuman(int Side) const;
    bool Watching() const { return Joined()==0; }
    int Seat(int Device) const;
    void Move(int Device,int Direction);
    FString Label(int Device) const;
    FString Encode() const;
    bool Decode(const FString& Code);

    // Route once per hardware sample, then clear press edges between fixed steps.
    void Route(FMatch& M,float Dt=0,const FCameraBasis& View={});
    static void ClearPresses(FMatch& M);
    int SelectedFor(int Device) const;
    int Driver(int Slot) const;

private:
    TArray<int,TInlineAllocator<FMatch::MaxPlayers>> Slots;
    struct FControl
    {
        int Selected=INDEX_NONE;
        bool Disconnected=false;
    };
    FControl Selections[DeviceCount];
    int Joined() const;
};
