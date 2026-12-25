#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "CourtCamera.h"
#include "CourtControls.h"
#include "Engine/EngineBaseTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "TrioCues.h"
#include "TrioFront.h"
#include "CourtSeats.h"

namespace TrioFlowQA
{
// Single scripted opening, not a second Scout batch. Capture transitions in
// frame order, including the RNG state so an extra pair-mode draw is visible.
bool ReplayOpening(FAutomationTestBase& Test,FMatch& M,TArray<FString>& Trace)
{
    M.LocalTeams=true;
    const int Handler=M.PassReceiver;
    const int Wing=M.First(M.Opening)+M.TeamSize-1;
    if (!Test.TestTrue(TEXT("Two distinct slots"),M.IsTeammate(Handler,Wing))) return false;
    bool Passed=false, Caught=false, Shot=false;
    FString Previous;
    for (int Frame=0;Frame<600;++Frame)
    {
        if (Frame==100)
        {
            M.Script[Handler].Pass=true;
            M.Script[Handler].PassTarget=Wing;
        }
        if (Frame==180) M.Script[Wing].Shoot=true;
        if (Frame==240) M.Script[Wing].Release=true;
        M.Step(1.f/60,{});
        FCourtSeats::ClearPresses(M);
        if (!M.IsPlayer(M.Owner) || M.TeamOf(M.Owner)!=M.Team || M.Ball.ContainsNaN() ||
            !FMath::IsFinite(M.Z) || M.Phase==EPlay::Final || M.Violations ||
            (M.Phase==EPlay::Inbound && M.ResetAge>8))
        {
            Test.AddError(FString::Printf(TEXT("seed 119 size %d frame %d owner %d trip %d invalid"),
                M.TeamSize,Frame,M.Owner,M.Id));
            return false;
        }
        for (int I:M.Players())
        {
            const auto& P=M.A[I];
            if (P.P.ContainsNaN() || P.Velocity.ContainsNaN() || M.Data[I].Id.IsNone() ||
                (P.Mark!=-1 && !M.Opponents(I).Contains(P.Mark)))
            {
                Test.AddError(FString::Printf(TEXT("seed 119 frame %d invalid player %d"),Frame,I));
                return false;
            }
        }
        Passed|=M.Phase==EPlay::Pass && M.PassReceiver==Wing;
        Caught|=M.Phase==EPlay::Carry && M.Owner==Wing && M.Passer==Handler;
        Shot|=M.Phase==EPlay::Shot && M.Owner==Wing;
        const FString Event=FString::Printf(TEXT("%d %d %d %d %d %d %d %d-%d %d %s"),
            M.Id,int(M.Phase),M.Owner,M.Actor,M.PassReceiver,M.Passer,M.Selected,
            M.Score[0],M.Score[1],M.Rand.GetCurrentSeed(),*M.Message);
        if (Previous!=Event)
        {
            Trace.Add(FString::FromInt(Frame)+TEXT(" ")+Event);
            Previous=Event;
        }
    }
    return Test.TestTrue(TEXT("Recorded pass, catch and shot"),Passed && Caught && Shot);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioReplayFlow,"T3.Trio.Flow.OrderedReplayAndPairs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioReplayFlow::RunTest(const FString&)
{
    FMatch M;
    FCourtCamera View;
    View.Load();
    const auto PairMode=View.Mode;
    TArray<FString> Reference[2];
    for (int Stage=0;Stage<4;++Stage)
    {
        if (Stage==1 || Stage==3) FTrioFront::ChooseFormat(M.TeamSize,1,View);
        const int Size=Stage==1 || Stage==2 ? 3 : 2;
        if (!TestEqual(TEXT("Format routed to camera"),View.TeamSize,Size)) return false;
        if (Stage==0) M.Start(0,119);
        else M.Start(0,119,nullptr,0,false,FString(),M.TeamSize);
        M.ConfigureQuickMatch();
        if (Stage==2)
        {
            View.Load(M.TeamSize);
            TestTrue(TEXT("Rematch clears the previous end and pending turn"),
                View.Facing==INDEX_NONE && View.Progress==1 && !View.Pending && !View.Lock);
        }
        TestTrue(TEXT("Clean start"),!M.Score[0] && !M.Score[1] && !M.Id && !M.Live &&
            !M.OT && !M.Paused && !M.Victims && M.RelayReceiver==-1 && M.Samples.IsEmpty());
        if (Stage==3)
        {
            TestTrue(TEXT("Pair preference and fresh framing"),View.Mode==PairMode && View.Facing==INDEX_NONE);
            for (int I=M.PlayerCount();I<FMatch::MaxPlayers;++I)
                TestTrue(TEXT("Inactive slots cleared"),M.Data[I].Id.IsNone() && M.A[I].Mark==-1 &&
                    !M.A[I].Down && !M.Script[I].Pass && !M.LateActions[I].Buffered && !M.Economy.Uses[I][true]);
        }
        View.Advance(M,0);
        TArray<FString> Events;
        if (!TrioFlowQA::ReplayOpening(*this,M,Events)) return false;
        if (Stage<2) Reference[Size-2]=MoveTemp(Events);
        else
        {
            const auto& Expected=Reference[Size-2];
            TestEqual(TEXT("Event count"),Events.Num(),Expected.Num());
            for (int I=0;I<FMath::Min(Events.Num(),Expected.Num());++I)
                if (!TestEqual(FString::Printf(TEXT("%dv%d event %d"),Size,Size,I),Events[I],Expected[I])) break;
        }
        if (M.TeamSize==3)
        {
            View.AdvanceEnd(1-View.Facing,true,false,0,View.ConfirmS+.01);
            TestTrue(TEXT("Restart during camera turn"),View.Progress<1);
            // A restart may be requested with a local command and relay pending.
            M.Paused=true;
            M.RelayReceiver=5;
            M.A[5].Down=1;
            M.Victims=1<<5;
            M.Script[5].Pass=true;
            M.LateActions[5].Buffered=true;
            M.Economy.Uses[5][true]=1;
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioSwitchAimFlow,"T3.Trio.Flow.DirectedSeatSwitch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioSwitchAimFlow::RunTest(const FString&)
{
    // A/E with left-stick aim must override proximity. Point away from the
    // nearest defender so a neutral-only implementation cannot pass by chance.
    for (int Device:{0,1})
    for (int Side:{0,1})
    for (bool Aimed:{false,true})
    {
        FMatch M;
        M.Start(-1,119,nullptr,0,false,FString(),3);
        M.ConfigureQuickMatch();
        const int D=M.First(Side), H=M.First(1-Side);
        M.Gain(H);
        FCourtSeats Seats(M.TeamSize);
        auto& Dev=Seats.Devices[Device];
        Dev.Connected=true;
        Seats.Move(Device,Side ? 1 : -1);
        FCameraBasis View;
        View.Yaw=Side ? 0 : -90;
        Seats.Route(M,1.f/60,View);
        if (!TestEqual(TEXT("Starts on joined seat"),Seats.SelectedFor(Device),D)) continue;
        const V2 Aim=View.World({1,0});
        M.A[D].P={};
        M.A[D+1].P=-Aim*3.;
        M.A[D+2].P=Aim*3.;
        M.Ball=M.A[H].P=-Aim*4.;
        const auto Up=[](const FKey&){ return false; };
        const auto Press=[Device](const FKey& Key) {
            return Key==(Device ? EKeys::Gamepad_FaceButton_Bottom : EKeys::E);
        };
        Dev.Input=FCourtBindings::Get().Buttons(Device!=0,Press,Press,Up);
        if (Aimed) Dev.Input.Move={1,0};
        Seats.Route(M,1.f/60,View);
        const int Pick=D+(Aimed ? 2 : 1);
        TestEqual(FString::Printf(TEXT("119 device %d side %d aimed %d"),Device,Side,int(Aimed)),
            Seats.SelectedFor(Device),Pick);
        TestTrue(TEXT("Switch never passes or turns over"),!M.Script[Pick].Pass && M.Owner==H && M.Team!=Side);
    }
    return true;
}

namespace TrioFlowQA
{
// Start from the real tip. Only the lobby's local device supplies commands.
// No edits to the clock, score, player positions, RNG or shot outcomes.
bool PlayToResults(FAutomationTestBase& Test,FMatch& M,FCourtSeats& Seats)
{
    constexpr float Dt=1.f/60;
    const bool Watch=Seats.Watching();
    const int Side=Watch ? -1 : M.TeamOf(Seats.Seat(0));
    int Carry=0, Last=-1, Frames=0, Inbound=0, LocalTrips=0, Passes=0, Shots=0;
    int LastTrip=-1;
    while (M.Phase!=EPlay::Final && Frames<60*300)
    {
        auto& C=Seats.Devices[0].Input;
        C={};
        if (!Watch && M.Team==Side && M.Phase==EPlay::Carry)
        {
            if (M.Id!=LastTrip) { ++LocalTrips; LastTrip=M.Id; }
            if (Last!=M.Owner) Carry=0;
            Last=M.Owner;
            ++Carry;
            const auto& P=M.A[Last];
            const V2 ToRim=M.Rim(Side)-P.P;
            if (ToRim.Size()>4 && !P.Hold) C.Move=ToRim.GetSafeNormal();
            C.Pass=Carry==50 && M.Passer<0;
            C.Shoot=Carry%150==85 && !P.Hold;
            C.Release=P.Hold>=M.ShotTarget(Last)-Dt;
        }
        else { Carry=0; Last=-1; }
        Seats.Route(M,Dt);
        if (!Watch && (!M.IsPlayer(Seats.SelectedFor(0)) || M.TeamOf(Seats.SelectedFor(0))!=Side ||
            (Last>=0 && Seats.Driver(Last)!=0)))
        {
            Test.AddError(FString::Printf(TEXT("119 lost local control at frame %d trip %d"),Frames,M.Id));
            return false;
        }
        const auto Before=M.Phase;
        M.Step(Dt,{});
        FCourtSeats::ClearPresses(M);
        ++Frames;
        if (Last>=0 && Before==EPlay::Carry)
        {
            Passes+=M.Phase==EPlay::Pass;
            Shots+=M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk;
        }
        Inbound=M.Phase==EPlay::Inbound ? Inbound+1 : 0;
        if (Inbound>8*60 || M.Ball.ContainsNaN() || !M.IsPlayer(M.Owner) || M.Violations)
        {
            Test.AddError(FString::Printf(TEXT("119 watch %d frame %d trip %d invalid play"),int(Watch),Frames,M.Id));
            return false;
        }
    }
    Seats.Devices[0].Input={};
    Test.AddInfo(FString::Printf(TEXT("119 watch %d frames %d live %.3f final %d-%d trips %d local %d passes %d shots %d"),
        int(Watch),Frames,M.Live,M.Score[0],M.Score[1],M.Id,LocalTrips,Passes,Shots));
    return Test.TestTrue(TEXT("Complete continuous game before rematch"),
        Frames>=10800 && M.Live>=180 && !M.Time && M.Phase==EPlay::Final && M.Score[0]!=M.Score[1] &&
        (Watch ? !M.LocalTeams : M.LocalTeams && LocalTrips && Passes && Shots));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioVenueFlow,"T3.Trio.Flow.TravelControlRematch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioVenueFlow::RunTest(const FString&)
{
    TArray<FString> Maps;
    GConfig->GetArray(TEXT("QuickPlay"),TEXT("Arena"),Maps,GGameIni);
    if (!TestFalse(TEXT("Selectable venues"),Maps.IsEmpty())) return false;
    FMatch M;
    M.Start(-1,119,nullptr,0,false,FString(),3);
    FTrioFront::FTravel Entry;
    Entry.Seed=119;
    Entry.Side=1;
    for (int I:M.Players()) Entry.Lineup.Add(M.Data[I].Id);
    FCourtSeats Seats(M.TeamSize);
    Seats.Devices[0].Connected=true;
    for (const auto& Map:Maps)
    {
        if (!TestTrue(Map,FPackageName::DoesPackageExist(Map))) continue;
        for (bool Watch:{false,true})
        {
            Entry.Seats=Watch ? TEXT("000000") : TEXT("000001");
            Entry.ContinueWatch=Watch;
            FString Options, Error;
            if (!FTrioFront::BuildTravel(Entry,Options,Error)) { AddError(Error); return false; }
            FURL URL(nullptr,*(Map+TEXT("?")+Options),TRAVEL_Absolute);
            FTrioFront::FTravel Arrived;
            if (!FTrioFront::DecodeTravel(URL,Arrived,Error)) { AddError(Error); return false; }
            if (!TestTrue(TEXT("Travel seats"),Seats.Decode(Arrived.Seats))) return false;
            // One full game per input mode. Remaining venues only need a live catch.
            const int Rounds=Map==Maps[0] ? 2 : 1;
            for (int Round=0;Round<Rounds;++Round)
            {
                M.Start(-1,Arrived.Seed+Round,Arrived.Lineup.GetData(),0,false,
                    FPackageName::GetShortName(URL.Map),FTrioFront::PerTeam);
                M.ConfigureQuickMatch();
                for (int I:M.Players()) TestEqual(Map,M.Data[I].Id,Entry.Lineup[I]);
                TestTrue(TEXT("Fresh tip after results"),!M.OT && !M.Live && !M.Id && !M.Score[0] && !M.Score[1] &&
                    M.Phase==EPlay::Inbound && M.TeamUsesLeft(5,true)==MAX_int32 && M.TeamUsesLeft(5,false)==0);
                if (Round+1<Rounds)
                {
                    if (!TrioFlowQA::PlayToResults(*this,M,Seats)) break;
                    if (!TestTrue(TEXT("Rematch seats"),Seats.Decode(Arrived.Seats))) return false;
                    continue;
                }
                M.NextReceiver=5;
                M.Restart(1);
                Seats.Route(M);
                const auto Cues=FTrioCues::Layout(M,{});
                TestTrue(TEXT("Inbound identity reaches HUD"),Cues.Committed && Cues.Highlight(5));
                for (int Frame=0;Frame<240 && M.Phase==EPlay::Inbound;++Frame) M.Step(1.f/60,{});
                Seats.Route(M);
                TestTrue(TEXT("Human or Watch follows actual inbound"),M.Phase==EPlay::Carry &&
                    M.Owner==5 && Seats.Driver(5)==(Watch ? -1 : 0) && M.Cpu[5]==Watch &&
                    M.LocalTeams!=Watch && Arrived.ContinueWatch==Watch);
                M.Paused=true;
                const float Before=M.Time;
                M.Step(1.f/60,{});
                TestEqual(TEXT("Pause"),M.Time,Before);
                M.Paused=false;
            }
        }
    }
    return true;
}
#endif
