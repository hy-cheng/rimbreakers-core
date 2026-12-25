#include "SeatLobby.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeatRoutingTest,"T3.HUD.ControllerSelect",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSeatRoutingTest::RunTest(const FString&)
{
    FSeatLobby Seats;
    for (auto& Device:Seats.Devices) Device.Connected=true;
    TestTrue(TEXT("All spectators"),Seats.Watching());
    Seats.Move(1,-1);
    TestEqual(TEXT("A solo controller is P1"),Seats.Label(1),FString(TEXT("P1")));
    Seats.Move(2,-1);
    Seats.Move(3,1);
    Seats.Move(4,1);
    Seats.Move(0,1);
    TestEqual(TEXT("Only two per side"),Seats.Seat(0),-1);
    TestEqual(TEXT("Fourth pad"),Seats.Label(4),FString(TEXT("P4")));
    const FString Layout=Seats.Encode();
    Seats.Decode(Layout);
    TestEqual(TEXT("Assignments survive travel"),Seats.Encode(),Layout);
    FMatch Match;
    Match.Start(-1,119);
    Match.Gain(0);
    Match.LocalTeams=true;
    for (int I=0; I<4; ++I)
    {
        Seats.Devices[I+1].Input.Move=V2(I*.2,.3);
        Seats.Devices[I+1].Input.Shoot=true;
    }
    Seats.Route(Match);
    for (int I=0; I<4; ++I)
    {
        TestFalse(TEXT("All four independently controlled"),Match.Cpu[I]);
        TestTrue(TEXT("Distinct analog inputs"),Match.Script[I].Move==Seats.Devices[I+1].Input.Move);
        TestEqual(TEXT("Shoot or poke by possession"),Match.Script[I].Reach,I>=2);
    }
    FSeatLobby::ClearPresses(Match);
    TestFalse(TEXT("Do not repeat edges on substeps"),Match.Script[0].Shoot || Match.Script[2].Reach);
    Seats.Move(1,1);
    Seats.Move(3,-1);
    Match.Gain(1);
    Seats.Route(Match);
    TestTrue(TEXT("Solo follows the ball"),Match.Cpu[0] && Seats.Driver(1)==2);
    Seats.Devices[4].Input.Pass=true;
    Seats.Route(Match);
    TestTrue(TEXT("Solo defensive switch"),Seats.Driver(3)==4 && Match.Cpu[2]);
    Seats.Move(2,1);
    Seats.Move(4,-1);
    TestTrue(TEXT("Returning to center enables Watch"),Seats.Watching());
    Seats.Move(0,1);
    Seats.Route(Match);
    TestEqual(TEXT("New keyboard starts on its joined away seat"),Seats.Driver(2),0);
    Seats.Devices[0].Input.Pass=true;
    Seats.Route(Match);
    TestEqual(TEXT("Keyboard switches on away"),Seats.Driver(3),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtSeatHandoverTest,"T3.Controls.SeatHandover",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCourtSeatHandoverTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    FSeatLobby Seats;
    for (int Size:{2,3})
    for (int Side:{0,1})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,false,FString(),Size);
        const int Sender=M.First(Side), Receiver=Sender+Size-1;
        const int Device=Side ? 4 : 0;
        auto& Pad=Seats.Devices[Device];
        Pad.Connected=true;
        Seats.Reset(M.TeamSize);
        TestTrue(TEXT("Watch has spectator actions"),Seats.Watching() && Seats.PauseRows(false)==4 && Seats.PauseRows(true)==4);
        Seats.Move(Device,Side ? 1 : -1);
        const FString Code=Seats.Encode();
        TestEqual(TEXT("One travel character per player"),Code.Len(),M.PlayerCount());
        TestFalse(TEXT("Duplicate devices rejected"),Seats.Decode(Code.Replace(TEXT("0"),TEXT("1"))));
        TestEqual(TEXT("Invalid travel leaves seats intact"),Seats.Encode(),Code);
        TestTrue(TEXT("Same layout and device after travel"),Seats.Decode(Code) &&
            Seats.HasHuman(Side) && !Seats.HasHuman(1-Side) && Seats.DeviceAt(Sender)==Device &&
            Seats.Label(Device)==TEXT("P1") && Seats.PauseRows(false)==4 && Seats.PauseRows(true)==2);

        M.Gain(Sender);
        M.A[Sender].P={};
        M.A[Receiver].P={2,0};
        for (int I:M.Teammates(Sender)) if (I!=Receiver) M.A[I].P={-2,0};
        Pad.Input.Move={1,0};
        Pad.Input.Pass=true;
        Seats.Route(M,Dt);
        TestEqual(TEXT("Aim reaches the far seat"),M.Script[Sender].PassTarget,Receiver);
        Pad.Input={};
        M.BeginPass(Sender,false,{},Receiver);
        // Updating the owner field alone is not a catch.
        M.Owner=Receiver;
        Seats.Route(M,Dt);
        TestTrue(TEXT("Retain sender in flight"),Seats.Driver(Sender)==Device && M.Cpu[Receiver]);
        M.Owner=Sender;
        M.Gain(Receiver);
        Seats.Route(M,Dt);
        TestTrue(TEXT("Transfer only on secure possession"),Seats.Driver(Receiver)==Device && M.Cpu[Sender]);

        Pad.Connected=false;
        M.LateActions[Receiver].Buffered=true;
        Seats.Route(M,Dt);
        TestTrue(TEXT("CPU takeover retains reservation"),M.Cpu[Receiver] && !Seats.Watching() &&
            !M.LateActions[Receiver].Buffered && Seats.Encode()==Code);
        Pad.Connected=true;
        Pad.Input.Shoot=true;
        Seats.Route(M,Dt);
        TestTrue(TEXT("Rejoin without a stray shot"),Seats.Driver(Receiver)==Device && !M.Script[Receiver].Shoot);
        Seats.Paused=true;
        Pad.Input.Pass=true;
        Seats.Route(M,Dt);
        Seats.Paused=false;
        Seats.Route(M,Dt);
        TestFalse(TEXT("Resume consumes the menu edge"),M.Script[Receiver].Pass);
    }
    return true;
}
#endif
