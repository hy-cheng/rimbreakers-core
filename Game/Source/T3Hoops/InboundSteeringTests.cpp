#include "CourtSeats.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioInboundSteering,"T3.Trio.Controls.InboundSteering",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioInboundSteering::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (int Side:{0,1})
    for (bool Behind:{false,true})
    for (bool Baseline:{false,true})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,false,FString(),3);
        M.Gain(M.First(1-Side));
        M.Live=3;
        FCourtCamera Camera;
        Camera.Load(3);
        Camera.Mode=Behind ? ECourtCameraMode::BehindPlay : ECourtCameraMode::Broadcast;
        if (Behind) Camera.Advance(M,0);
        else Camera.Basis.Yaw=-90;
        FCourtSeats Seats(3);
        Seats.Move(1,Side ? 1 : -1);
        auto& Pad=Seats.Devices[1];
        Pad.Connected=true;
        const double Sign=Side ? -1. : 1.;
        const V2 In=Baseline ? V2(Sign,0) : V2(0,Sign);
        const double EndYaw=Behind ? (Side ? -180. : 0.) : -90.;
        const V2 Held=In.GetRotated(-EndYaw-90.);
        Pad.Input.Move=Held;
        Seats.Route(M,Dt,Camera.Basis);
        const int Receiver=M.First(Side)+2;
        M.NextReceiver=Receiver;
        M.Ball=Baseline ? M.Rim(1-Side) : V2(0,-Sign*M.T.Width*.5);
        M.Z=Baseline ? M.T.RimHeight : M.T.InboundHeight;
        M.Restart(Side,!Baseline,Baseline);
        // Start close enough to retrieve the ball. Run the actual reset,
        // pickup, flight and seat routing, including the change of player.
        for (int J:M.Players()) M.A[J].P=M.Formation[J];
        for (int N=0;N<240 && M.Phase==EPlay::Inbound;++N)
        {
            if (Behind) Camera.Advance(M,Dt);
            Seats.Route(M,Dt,Camera.Basis);
            M.Step(Dt,{});
        }
        if (!TestTrue(TEXT("Solo pad owns the inbound receiver at catch"),
            M.Phase==EPlay::Carry && M.Owner==Receiver && !M.Cpu[Receiver] &&
            Seats.Driver(Receiver)==1 && M.A[Receiver].Velocity.IsNearlyZero())) return false;

        // First live input must follow even a partly completed camera arc.
        Seats.Route(M,Dt,Camera.Basis);
        TestTrue(TEXT("Catch uses visible heading"),M.Script[Receiver].Move.Equals(Camera.Basis.World(Held),1.e-5));
        if (Behind)
            for (int N=0;N<120;++N)
            {
                Camera.Advance(M,Dt);
                Seats.Route(M,Dt,Camera.Basis);
            }
        TestTrue(TEXT("Held through swing points into court"),M.Script[Receiver].Move.Equals(In,1.e-5));
        for (int Mode=0;Mode<3;++Mode)
        {
            FMatch Trial=M;
            FCourtSeats Routed=Seats;
            auto& Input=Routed.Devices[1].Input;
            if (Mode==1)
            {
                Input.Move={};
                Routed.Route(Trial,Dt,Camera.Basis);
            }
            Input.Move=Mode==2 ? Held.GetRotated(15.) : Held;
            auto& P=Trial.A[Receiver];
            // Isolate line braking from contact with another player.
            for (int J:Trial.Players()) if (J!=Receiver) Trial.A[J].P={0.,double(J)-3.};
            const double Half=(Baseline ? Trial.T.Length : Trial.T.Width)*.5;
            const V2 Start=-In*(Half-.005);
            P.P=P.Prev=Trial.Ball=Start;
            P.Velocity=Mode==0 ? V2::ZeroVector : -In*5.;
            for (int N=0;N<8;++N)
            {
                Routed.Route(Trial,Dt,Camera.Basis);
                const V2 Before=P.P;
                Trial.Step(Dt,{});
                if (!TestTrue(TEXT("Held, fresh and slight corrections move inward on every live tick"),
                    Trial.Phase==EPlay::Carry && Trial.Owner==Receiver && ((P.P-Before)|In)>0 &&
                    Trial.Bound(P.P)==P.P)) return false;
            }
        }
        M.Gain(M.First(1-Side));
        TestEqual(TEXT("Live turnover ends inbound handling"),M.InboundHandler,-1);
    }
    return true;
}
#endif
