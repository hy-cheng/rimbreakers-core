#include "CourtSeats.h"
#include "OffenseView.h"
#include "ShotMeter.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace CatchFinishTest
{
static void SetUp(FMatch& M, double Range=7., const FName* Lineup=nullptr)
{
    M.Start(0,119,Lineup,180,false,FString(),3);
    M.Gain(0);
    M.Live=3;
    for (int I:M.Players())
    {
        auto& P=M.A[I];
        P.Cancel();
        P.P=P.Prev={-6.,double(I)};
        P.Velocity={};
    }
    const V2 Rim=M.Rim(0);
    M.A[1].P=M.A[1].Prev=Rim-Rim.GetSafeNormal()*Range;
    M.A[0].P=M.A[0].Prev=M.Ball=M.A[1].P-V2(0,4);
    M.BeginPass(0,false,{},1);
}
static FCommands Held(bool Pad)
{
    const auto Down=[Pad](const FKey& K){return K==(Pad ? EKeys::Gamepad_FaceButton_Left : EKeys::SpaceBar);};
    const auto No=[](const FKey&){return false;};
    return FCourtBindings::Get().Buttons(Pad,Down,No,No);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioCatchHeld,"T3.Trio.CatchFinish.Held",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioCatchHeld::RunTest(const FString&)
{
    for (bool Pad:{false,true})
    {
        FMatch M;
        CatchFinishTest::SetUp(M);
        M.Selected=1;
        auto C=CatchFinishTest::Held(Pad);
        TestTrue(TEXT("Level without a fresh edge"),C.ShootHeld && !C.Shoot);
        M.Travel(M.Duration*.5f,&C);
        TestTrue(TEXT("No charge during flight"),M.Phase==EPlay::Pass && !M.A[1].Hold);
        FMatch Cancelled=M;
        FCommands Up;
        Up.Release=true;
        Cancelled.Travel(Cancelled.Duration*.5f,&Up);
        TestTrue(TEXT("Released before arrival"),Cancelled.Owner==1 && Cancelled.Phase==EPlay::Carry &&
            !Cancelled.A[1].Hold && !Cancelled.A[1].Lay);
        M.Travel(M.Duration*.5f,&C);
        TestTrue(TEXT("Meter begins on the catch"),M.Owner==1 && M.A[1].Finish==EFinish::Jumper &&
            M.A[1].Hold==UE_SMALL_NUMBER && M.A[1].Caught==0);
        M.Act(1,C,M.ShotTarget(1));
        TestTrue(TEXT("Holding continues the gather"),M.Phase==EPlay::Carry && M.A[1].Hold>0);
        M.Act(1,Up,.001f);
        TestTrue(TEXT("Normal release"),M.Phase==EPlay::Shot);
    }
    FMatch Run;
    CatchFinishTest::SetUp(Run,1.5);
    auto Drive=CatchFinishTest::Held(true);
    Drive.Move=Run.Rim(0).GetSafeNormal();
    Drive.Turbo=true;
    Run.A[1].Velocity=Drive.Move*6.;
    const auto Expected=Run.Choose(1,Drive);
    Run.Travel(Run.Duration,&Drive);
    TestTrue(TEXT("Moving hit-ahead uses the rim picker"),Run.Owner==1 && Run.Selected==1 &&
        Run.A[1].Finish==Expected && (Run.Phase==EPlay::Dunk || Run.A[1].Lay ||
        (Run.A[1].RimFinish() && Run.A[1].Hold)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioCatchHandoff,"T3.Trio.CatchFinish.Handoff",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioCatchHandoff::RunTest(const FString&)
{
    for (int Drivers:{1,2})
    {
        FMatch M;
        CatchFinishTest::SetUp(M);
        FCourtSeats Seats(3);
        for (int D=0;D<Drivers;++D)
        {
            Seats.Devices[D].Connected=true;
            Seats.Move(D,-1);
        }
        Seats.Devices[0].Input=CatchFinishTest::Held(false);
        Seats.Route(M);
        TestEqual(TEXT("Passer keeps control in flight"),Seats.Driver(0),0);
        FCourtSeats::ClearPresses(M);
        M.Elapsed=M.Duration-.005f;
        M.Step(.01f,{});
        TestTrue(TEXT("Secure catch"),M.Owner==1 && M.Phase==EPlay::Carry);
        TestTrue(TEXT("Only a following solo seat can transfer its held shot"),
            !M.Cpu[1] && (Drivers==1 ? M.A[1].Hold==UE_SMALL_NUMBER : !M.A[1].Hold));
        Seats.Route(M);
        TestEqual(TEXT("Seat follows secure possession"),Seats.Driver(1),Drivers-1);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioCatchGreen,"T3.Trio.CatchFinish.Green",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioCatchGreen::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (bool Camille:{true,false})
    for (bool Queued:{false,true})
    {
        const FName Names[]={"val_kovacs",Camille ? "camille_laurent" : "dani_reyes","mina_takahashi",
                            "amara_okafor","ishani_menon","sina_taufa"};
        FMatch M;
        CatchFinishTest::SetUp(M,7.,Names);
        M.Selected=1;
        auto& P=M.A[1];
        auto C=CatchFinishTest::Held(true);
        FCommands Idle;
        const auto* Flight=Queued ? &C : &Idle;
        M.Travel(M.Duration*.75f,Flight);
        TestTrue(TEXT("Flight never charges the shot"),M.Phase==EPlay::Pass && !P.Hold);
        P.Stationary=0;
        P.Velocity=V2(0,.25);
        P.Face=V2(0,1);
        M.Travel(M.Duration*.25f+.0001f,Flight);
        if (!Queued)
        {
            TestTrue(TEXT("Waiting for X"),M.Owner==1 && !P.Hold);
            P.Caught+=Dt;
            C.Shoot=true;
            M.Act(1,C,Dt);
            C.Shoot=false;
        }
        TestTrue(TEXT("Clock zero at shot start"),M.Owner==1 && P.CatchJumper && P.Hold==UE_SMALL_NUMBER);
        TestEqual(TEXT("Only Camille has Set Square"),P.Planted,Camille);
        const auto W=ShotOpenness::LiveWindows(M,1);
        TestEqual(TEXT("Apex is 30 frames from press"),W.TargetS,1.f);
        const float Half=(.025f+.0006f*M.Data[1].Range)*1.25f*(Camille ? 1.4f : 1.25f);
        TestTrue(TEXT("Full wide-open window"),FMath::IsNearlyEqual(W.GreenS,Half,1.e-5f));
        for (float Sign:{-1.f,1.f})
        for (float Delta:{-.001f,.001f})
        {
            const float At=W.TargetS+Sign*(Half+Delta);
            TestEqual(TEXT("Meter boundary"),ShotMeter::HoldGlow(W,At)==ShotMeter::EGlow::Green,Delta<0);
            auto Edge=M;
            Edge.A[1].Hold=At-Dt;
            FCommands Up;
            Up.Release=true;
            Edge.Act(1,Up,Dt);
            TestTrue(TEXT("Release matches meter edge"),Edge.Phase==EPlay::Shot && Edge.Perfect==(Delta<0));
        }
        auto Moving=M;
        Moving.A[1].Velocity=V2(0,3);
        Moving.PrepareJumper(1);
        TestFalse(TEXT("A moving catch cannot earn Set Square"),Moving.A[1].Planted);
        Moving.A[1].Caught=.3f;
        Moving.PrepareJumper(1);
        TestFalse(TEXT("Delayed pull-up has no catch bonus"),Moving.A[1].CatchJumper);
        auto Closed=M;
        Closed.A[3].P=P.P+V2(1,0);
        Closed.A[3].Face=V2(-1,0);
        TestTrue(TEXT("Late closeout shrinks the window"),ShotOpenness::LiveWindows(Closed,1).GreenS<W.GreenS);
        for (int Tick=1;Tick<=60;++Tick)
        {
            P.Caught+=Dt;
            M.Act(1,C,Dt);
        }
        TestTrue(TEXT("Late animation sampling keeps the catch branch"),
            OffenseView::Pick(M,1,"Jumper",NAME_None)=="OB_Catch_Shoot");
        TestTrue(TEXT("Apex, meter and grade agree"),FMath::IsNearlyEqual(M.Height(1),1.28f,.001f) &&
            ShotMeter::HoldGlow(W,P.Hold)==ShotMeter::EGlow::Green);
        FCommands Up;
        Up.Release=true;
        M.Act(1,Up,Dt);
        TestTrue(TEXT("Release on next input tick is perfect"),M.Phase==EPlay::Shot && M.Perfect);
        UE_LOG(LogTemp,Display,TEXT("CATCH GREEN shooter=%s queued=%d target=%.3f half=%.5f planted=%d"),
            *Names[1].ToString(),int(Queued),W.TargetS,W.GreenS,int(Camille));
    }
    return true;
}
#endif
