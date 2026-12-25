#include "CourtSeats.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioLocalTest,"T3.TrioSeats.Local",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioLocalTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(5);
    FCourtSeats Seats(M.TeamSize);
    for (auto& D:Seats.Devices) D.Connected=true;
    for (int N=0;N<=4;++N)
    {
        if (N) Seats.Move(N-1,N<=3 ? -1 : 1);
        TestTrue(TEXT("Travel round trip"),Seats.Decode(Seats.Encode()));
        Seats.Route(M);
        int Humans=0;
        for (int I:M.Players())
        {
            const int D=Seats.Driver(I);
            TestEqual(TEXT("CPU fills unowned slots"),M.Cpu[I],D<0);
            if (D<0) continue;
            ++Humans;
            TestEqual(TEXT("Device has one player"),Seats.SelectedFor(D),I);
            TestEqual(TEXT("Stays on joined side"),M.TeamOf(Seats.Seat(D)),M.TeamOf(I));
        }
        TestEqual(TEXT("Zero to four local devices"),Humans,N);
        TestEqual(TEXT("Watch"),Seats.Watching(),N==0);
        TestEqual(TEXT("Local command path"),M.LocalTeams,N!=0);
    }
    Seats.Move(4,1);
    TestEqual(TEXT("Fifth device stays out"),Seats.Encode(),FString(TEXT("123400")));
    for (const TCHAR* Bad:{TEXT(""),TEXT("120"),TEXT("123450"),TEXT("110000"),TEXT("600000"),TEXT("00x000")})
        TestFalse(TEXT("Malformed layout"),Seats.Decode(Bad));
    TestEqual(TEXT("Reject atomically"),Seats.Encode(),FString(TEXT("123400")));
    TestTrue(TEXT("Pair import"),Seats.Decode(TEXT("1250")));
    TestEqual(TEXT("Third seat on each side"),Seats.Encode(),FString(TEXT("120500")));

    auto& Keys=Seats.Devices[0].Input;
    auto& Pad=Seats.Devices[1].Input;
    Keys.Pass=Pad.Pass=true;
    Keys.Shoot=true;
    Seats.Route(M);
    TestTrue(TEXT("Simultaneous switches cannot steal either seat"),
        Seats.SelectedFor(0)==2 && Seats.SelectedFor(1)==1 && M.Cpu[0]);
    TestTrue(TEXT("Poke follows selection"),M.Script[2].Reach && !M.Script[2].Shoot);
    TestEqual(TEXT("Opposing solo follows slot five"),Seats.Driver(5),4);
    Keys=Pad={};
    M.A[5].P={};
    M.A[4].P={2,3};
    for (int I:M.Opponents(5)) M.A[I].Prev=M.A[I].P=V2(-8,0);
    M.BeginPass(5,false,{},4);
    Seats.Route(M);
    TestEqual(TEXT("Rival release preserves selection"),Seats.SelectedFor(0),2);
    M.Elapsed=M.Duration;
    M.PassFlight(1,M.Duration);
    Seats.Route(M);
    TestEqual(TEXT("Opposing pass completed"),Seats.Driver(4),4);
    TestEqual(TEXT("Rival catch preserves manual defense"),Seats.SelectedFor(0),2);
    Seats.Devices[1].Connected=false;
    M.LateActions[1].Buffered=true;
    Seats.Route(M);
    TestTrue(TEXT("Hot removal clears queued actions"),M.Cpu[1] && !M.LateActions[1].Buffered && Seats.SelectedFor(1)<0);
    M.Gain(1);
    Seats.Route(M);
    TestEqual(TEXT("Remaining solo can take vacant player"),Seats.Driver(1),0);
    Pad.Jump=Pad.Pass=true;
    Seats.Devices[1].Connected=true;
    Seats.Route(M);
    TestTrue(TEXT("Rejoin leaves carrier alone"),Seats.Driver(1)==0 && Seats.Driver(0)==1 && !M.Script[0].Jump);
    M.Paused=true;
    Keys.Pass=Keys.Jump=Keys.Shoot=true;
    M.LateActions[1].Buffered=true;
    Seats.Route(M);
    TestFalse(TEXT("No paused edges"),M.Script[1].Pass || M.Script[1].Jump || M.Script[1].Shoot || M.LateActions[1].Buffered);
    M.Paused=false;
    // Revisit the paused sample even before a fresh hardware poll.
    Seats.Route(M);
    TestFalse(TEXT("No replay on resume"),M.Script[1].Pass || M.Script[1].Jump || M.Script[1].Shoot);
    Seats.Devices[0].Connected=Seats.Devices[1].Connected=Seats.Devices[4].Connected=false;
    Seats.Route(M);
    for (int I:M.Players()) TestTrue(TEXT("All CPU on disconnect"),M.Cpu[I] && Seats.Driver(I)<0);
    M.Start(-1,119);
    M.Script[0].Pass=true;
    Seats.Route(M);
    TestTrue(TEXT("Mismatched layout cannot overwrite a new match"),M.Script[0].Pass && !M.LocalTeams);
    TestEqual(TEXT("No stale triple selection"),Seats.SelectedFor(0),-1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioAimTest,"T3.TrioSeats.Directions",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioAimTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Live=2;
    for (int Side:{0,1})
    for (double Yaw:{-90.,Side ? -180. : 0.})
    for (int Option:{1,2})
    {
        const int H=M.First(Side), J=H+Option, Rival=M.First(1-Side);
        const int D=Side ? 4 : 0;
        FCameraBasis View;
        View.Yaw=Yaw;
        int Passes=0, Aimed=0, Buttons=0;
        for (int Attempt=0;Attempt<20;++Attempt)
        {
            FCourtSeats Seats(M.TeamSize);
            Seats.Devices[D].Connected=true;
            auto& C=Seats.Devices[D].Input;
            Seats.Move(D,Side ? 1 : -1);
            M.Gain(H);
            M.A[H].P={};
            M.A[H+1].P=View.World({-3,-2});
            M.A[H+2].P=View.World({3,-2});
            for (int I:M.Opponents(H)) M.A[I].P=M.A[I].Prev=V2(-9,0);
            M.A[H].Face=M.A[J].P.GetSafeNormal();
            const V2 Aim=V2(Option==1 ? -1 : 1,-1).GetSafeNormal().GetRotated(Attempt-10.);
            C.Move=Aim;
            C.Pick=C.Pass=true;
            Seats.Route(M,Dt,View);
            TestEqual(TEXT("Preview to intent"),M.Script[H].PassTarget,J);
            M.Act(H,M.Script[H],Dt);
            TestTrue(TEXT("Pass takes priority over B"),!M.A[H].Call && !M.A[H].Air && M.Phase==EPlay::Pass);
            C={};
            Seats.Route(M,Dt,View);
            TestTrue(TEXT("No control transfer in flight"),Seats.SelectedFor(D)==H && M.Cpu[J]);
            M.Elapsed=M.Duration;
            M.PassFlight(1,M.Duration);
            Seats.Route(M,Dt,View);
            Passes+=M.Owner==J && Seats.SelectedFor(D)==J && M.Cpu[H];

            M.Gain(Rival);
            Seats.Decode(Seats.Encode());
            C.Flick=Aim;
            Seats.Route(M,Dt,View);
            C={};
            Seats.Route(M,Dt,View);
            TestEqual(TEXT("Right stick never switches"),Seats.SelectedFor(D),H);
            M.A[Rival].P=M.A[H+3-Option].P;
            C.Move=Aim;
            C.Pass=true;
            Seats.Route(M,Dt,View);
            Aimed+=Seats.SelectedFor(D)==J && M.Cpu[H];
            Seats.Decode(Seats.Encode());
            M.A[Rival].P=M.A[J].P;
            C={};
            C.Pass=true;
            Seats.Route(M,Dt,View);
            Buttons+=Seats.SelectedFor(D)==J && !M.Script[J].Pass;
        }
        AddInfo(FString::Printf(TEXT("Side %d yaw %.0f slot %d /20 catches %d aimed %d nearest %d"),
            Side,Yaw,J,Passes,Aimed,Buttons));
        TestTrue(TEXT("Aimed catches"),Passes>=18);
        TestTrue(TEXT("Directional button switches"),Aimed>=18);
        TestTrue(TEXT("Nearest-ball button switches"),Buttons>=18);
    }
    // A neutral alley attempt can have a different recipient from a normal pass.
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.Live=2;
    M.A[0].P=M.Ball=M.Rim(0)-V2(4.8,3);
    M.Data[2].Finish=86;
    M.A[1].P=M.Rim(0)-V2(2.1,2.5);
    M.A[2].P=M.Rim(0)-V2(4.2,0);
    M.A[2].Route=ERoute::Roll;
    M.A[2].Velocity={};
    M.A[2].Fuel=M.T.MaxTurbo;
    for (int I:M.Opponents(0)) M.A[I].P=M.Rim(1);
    FCourtSeats Seats(M.TeamSize);
    Seats.Move(1,-1);
    auto& Pad=Seats.Devices[1];
    Pad.Connected=true;
    Pad.Input.Pass=Pad.Input.Stance=true;
    Seats.Route(M,Dt);
    TestTrue(TEXT("LT pass"),M.Script[0].Pass && M.Script[0].SigHeld && !M.Script[0].Lob);
    TestEqual(TEXT("LT pass uses neutral outlet"),M.Script[0].PassTarget,1);
    Pad.Input.Stance=false;
    Seats.Route(M,Dt);
    TestEqual(TEXT("Normal pass uses neutral outlet"),M.Script[0].PassTarget,1);
    Pad.Input.Turbo=true;
    Seats.Route(M,Dt);
    TestTrue(TEXT("Sprint plus pass stays ordinary"),M.Script[0].PassTarget==1 && !M.Script[0].Lob);
    Pad.Input.Turbo=false;
    Pad.Input.OopHeld=Pad.Input.ScreenEdge=true;
    Seats.Route(M,Dt);
    TestEqual(TEXT("Neutral alley selects eligible roller"),M.Script[0].PassTarget,2);
    M.OrientForPass(0,M.Script[0],Dt);
    TestEqual(TEXT("Turn and seat agree"),M.PassReceiver,M.Script[0].PassTarget);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioHoldTest,"T3.TrioSeats.HeldInput",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioHoldTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    FCourtSeats Seats(M.TeamSize);
    Seats.Move(1,-1);
    Seats.Devices[1].Connected=true;
    auto& C=Seats.Devices[1].Input;
    FCourtCamera Camera;
    Camera.AdvanceEnd(0,false,false,0,0);
    C.Move={0,-1};
    constexpr float Dt=1.f/60;
    Seats.Route(M,Dt,Camera.Basis);
    for (int Turn=1;Turn<=20;++Turn)
    {
        const int Side=Turn%2;
        M.Gain(M.First(Side)+Turn%3);
        for (int Frame=0;Frame<120;++Frame)
        {
            Camera.AdvanceEnd(Side,false,false,0,Dt);
            Seats.Route(M,Dt,Camera.Basis);
            // Home keeps its held world heading on defense. On regaining
            // possession the new handler follows the visible court through the turn.
            const int Selected=Seats.SelectedFor(1);
            if (Side==0 && !TestEqual(TEXT("Seat follows takeover"),Selected,M.Owner)) return false;
            const V2 Expected=Side==0 ? Camera.Basis.World(V2(0,-1)) : V2(1,0);
            if (!TestTrue(Side==0 ? TEXT("Carrier follows camera") : TEXT("Defense holds heading"),
                M.Script[Selected].Move.Equals(Expected,.0001))) return false;
        }
        TestEqual(TEXT("Completed camera turn"),Camera.Facing,Side);
    }
    M.Gain(3);
    const int Before=Seats.SelectedFor(1);
    C.Flick={1,0};
    Seats.Route(M,M.T.Spin.FlickBufferS+.01f);
    TestTrue(TEXT("Hand up retained"),M.Script[Before].Palm);
    C={};
    Seats.Route(M,Dt);
    TestEqual(TEXT("Held hand release never switches"),Seats.SelectedFor(1),Before);
    C.Flick={1,0};
    Seats.Route(M,M.T.Spin.FlickBufferS+.01f);
    M.Gain(M.Teammates(Before)[0]);
    Seats.Route(M,Dt);
    C={};
    Seats.Route(M,Dt);
    TestTrue(TEXT("A raised hand cannot cross over on a steal"),M.Script[M.Owner].Flick.IsNearlyZero());
    M.Gain(3);
    const int Defender=Seats.SelectedFor(1);
    C.Flick={1,0};
    Seats.Route(M,Dt);
    M.Paused=true;
    Seats.Route(M,Dt);
    M.Paused=false;
    C={};
    Seats.Route(M,Dt);
    TestEqual(TEXT("Pause and right stick leave selection alone"),Seats.SelectedFor(1),Defender);
    M.LegendaryActor=3;
    C.Pass=true;
    Seats.Route(M,Dt);
    TestEqual(TEXT("Freeze blocks switch"),Seats.SelectedFor(1),Defender);
    return true;
}
#endif
