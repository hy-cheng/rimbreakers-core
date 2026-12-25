#include "Hoops.h"
#include "FrontAudio.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

int ACourtHUD::ShuffleMask() const
{
    if (IsExhibition()) return 0;
    int Mask=0;
    for (int Team=0;Team<2;++Team)
        if (!DraftLayout().ShuffleCPUOnly || !Seats.HasHuman(Team)) Mask|=1<<Team;
    return Mask;
}

bool ACourtHUD::ShuffleDraft()
{
    DraftError.Reset();
    if (FTrioFront::Shuffle(Picks,Heroes,M.TeamSize,ShuffleMask())) return true;
    DraftError=TEXT("COULD NOT SHUFFLE. CHECK BOTH TEAMS AND CHOOSE AGAIN.");
    return false;
}

bool ACourtHUD::RandomMatchup()
{
    if (!ShuffleDraft())
    {
        Seats.Paused=M.Paused=Auto=Seats.Continue=false;
        Cursor=1;
        OpenFront(EFront::Draft);
        return false;
    }
    if (Arenas.Num()>1) Venue=(Venue+FMath::RandRange(1,Arenas.Num()-1))%Arenas.Num();
    Seed=FMath::Rand();
    return true;
}

bool ACourtHUD::TickLocal(float Dt)
{
    if (!Seats.Enabled || Front!=EFront::Game || M.Harness || M.Basics || Showcase) return false;
    const bool End=M.Phase==EPlay::Final;
    // Route consumes menu input while paused. Sample the pause edge first.
    bool PausePressed=false;
    for (const auto& Device:Seats.Devices) PausePressed|=Device.Input.Pause;
    const bool Watch=Watching();
    int Prior[FCourtSeats::DeviceCount];
    for (int D=0;D<FCourtSeats::DeviceCount;++D) Prior[D]=Seats.SelectedFor(D);
    if (!Watch) Seats.Route(M,Dt,ActiveBasis());
    const bool Escape=PlayerOwner->WasInputKeyJustPressed(EKeys::Escape);
    if (Seats.Paused && Seats.Controls && (!PausePressed || Escape))
    {
        if (Seats.Cancel || Escape) Seats.Controls=false;
        else if (Seats.Confirm) Inputs.Toggle();
        else ControlsPage.Navigate(Seats.DX);
        return true;
    }
    if (Seats.Paused && (Seats.ChangeTeams || (PauseMore && Seats.Cancel)))
    {
        PauseMore=!PauseMore;
        Seats.Row=0;
        return true;
    }
    if (!End && (PausePressed || (Seats.Paused && Seats.Cancel)))
    {
        FrontAudio::Play(this,Seats.Paused ? FrontAudio::ECue::Back : FrontAudio::ECue::Select);
        Seats.Controls=PauseMore=false;
        Seats.Paused=!Seats.Paused;
        FCourtSeats::ClearPresses(M);
        for (auto& Device:Seats.Devices) Device.Sticks.Cancel(M,Device.Input.Flick);
        for (int I:M.Players()) { M.Gestures[I]={}; M.LateActions[I]={}; }
        Seats.Row=0;
        M.Paused=Seats.Paused;
        Mix.Update(this,M,0);
        return true;
    }
    if (Seats.Paused || End)
    {
        int Action=0;
        if (End)
        {
            // Direct shortcuts keep the last movement of the match from shifting focus.
            Action=Seats.Cancel ? 3 : Seats.ChangeTeams ? 2 : Watch && Seats.Extra ? 5 : 1;
        }
        else
        {
            if (Seats.DY) FrontAudio::Play(this,FrontAudio::ECue::Move);
            const int Count=Seats.PauseRows(PauseMore);
            Seats.Row=(Seats.Row+Seats.DY+Count)%Count;
            // Results shortcuts retain their existing action IDs.
            constexpr int Primary[]={0,6,1,3};
            constexpr int Options[]={2,7,4,5};
            Action=PauseMore ? Options[Seats.Row] : Primary[Seats.Row];
            if (Action==6 && Seats.Confirm)
            {
                ControlsPage={};
                Seats.Controls=true;
                return true;
            }
            if (Action==7 && (Seats.Confirm || Seats.DX))
            {
                FrontAudio::Play(this,FrontAudio::ECue::Flip);
                SetCameraMode(FCourtCamera::Other(CourtView.Mode));
                return true;
            }
        }
        if (Seats.Confirm || (End ? Action!=1 : Watch && Action==5 && Seats.DX))
        {
            FrontAudio::Play(this,Action==3 ? FrontAudio::ECue::Back : FrontAudio::ECue::Select);
            switch (Action)
            {
            case 0:
                Seats.Paused=M.Paused=false;
                Mix.Update(this,M,0);
                break;
            case 1:
            case 4:
                if (Action==1) ++Seed;
                else if (!RandomMatchup()) return true;
                TravelToCourt();
                break;
            case 2:
            case 3:
                Seats.Paused=M.Paused=Auto=false;
                Mix.Music.Update(this,M,0,true);
                Mix.Reset();
                Seats.Continue=false;
                HomeChoice=Watch ? 1 : 0;
                OpenFront(Action==2?EFront::Controllers:EFront::Home);
                break;
            case 5:
                Seats.Continue=!Seats.Continue;
                EndDelay=0;
                break;
            }
            return true;
        }
        // Only an explicit spectator opt-in starts a timer. All other finals wait for input.
        if (End && Watch && Seats.Continue && (EndDelay+=Dt)>=4.f)
        {
            if (RandomMatchup()) TravelToCourt();
        }
        return true;
    }
    if (Watch) return false; // Keep the seeded, fixed-rate Watch90 simulation.
    Intent={};
    for (int I:M.Players())
        if (CourtDriver(I)>=0)
        {
            Intent=M.Script[I];
            Pad=CourtDriver(I)>0;
            if (I==M.Owner) break;
        }
    // A press outranks motion on another local pad. Retain that seat through release.
    int Source=Inputs.Device,Best=0;
    for (int D=0;D<FCourtSeats::DeviceCount;++D)
    {
        if (Seats.Seat(D)<0 || !Seats.Devices[D].Connected) continue;
        const auto& R=Seats.Raw(D);
        const bool Moving=FMath::Max(V2(R.LX,R.LY).Size(),V2(R.RX,R.RY).Size())>.2;
        const int Rank=R.Pressed ? 4 : R.Held || R.Released ? 3 : Moving || R.LT>.1 || R.RT>.1 ? 2 : 1;
        if (Rank>Best || (Rank==Best && D==Inputs.Device)) { Best=Rank; Source=D; }
    }
    if (!Best) Source=INDEX_NONE;
    PadRaw=Seats.Raw(Source);
    const int Routed=Seats.SelectedFor(Source);
    const bool Switched=Source>=0 && M.IsPlayer(Routed) && M.TeamOf(Routed)!=M.Team &&
        M.IsPlayer(Prior[Source]) && Prior[Source]!=Routed;
    Inputs.Sample(PadRaw,FCourtGlyphs::ForDevice(Source),Source,Routed,Age,Switched);
    // Preserve the full frame duration. Match::Step advances regulation through every dead ball.
    float Left=Dt;
    while (Left>0 && M.Phase!=EPlay::Final)
    {
        const float Slice=FMath::Min(Left,1.f/60);
        TickMatch(Slice,{});
        Left-=Slice;
        FCourtSeats::ClearPresses(M);
    }
    Pose(Dt);
    Record();
    return true;
}
