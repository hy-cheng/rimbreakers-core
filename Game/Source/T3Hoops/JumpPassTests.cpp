#include "Match.h"
#include "TrioCues.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace JumpPassFixture
{
static void SetUp(FMatch& M)
{
    M.Start(0,404,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.Live=4;
    M.Clock=10;
    for (int I:M.Players())
    {
        M.A[I].Cancel();
        M.A[I].Velocity={};
        M.A[I].P=M.A[I].Prev={-7.,double(I)};
        M.A[I].Meter=0;
    }
    M.Data[0].ReplacesMove="Chest:Pass";
    M.A[0].Face={1,0};
    M.A[0].P=M.Ball={-3,0};
    M.A[1].P={3,0};
    M.A[2].P={-3,-4};
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJumpPassWindowTest,"T3.Trio.JumpPass.Window",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJumpPassWindowTest::RunTest(const FString&)
{
    FMatch M;
    JumpPassFixture::SetUp(M);
    auto& P=M.A[0];
    FCommands C;
    C.Pass=C.Turbo=C.Lob=true;
    C.Move={0,-1};
    P.Hold=.06f;
    P.Finish=EFinish::Jumper;
    TestFalse(TEXT("Ordinary jumper excluded"),M.CanJumpPass(0));
    for (EFinish Finish:{EFinish::Lay,EFinish::Power})
    {
        P.Finish=Finish;
        FMatch G=M;
        const auto Preview=FTrioCues::ReadPlay(G,C,true);
        TestTrue(TEXT("Crosshair is an ordinary outlet"),Preview.Target==2 && !Preview.Oop);
        G.Act(0,C,1.f/60);
        TestTrue(TEXT("A wins before finish advance"),G.A[0].JumpPassAge==0 &&
            G.A[0].Hold==0 && G.PassReceiver==Preview.Target && !G.CanJumpPass(0));
        G.Travel(G.JumpPassReleaseS()-.001f);
        TestTrue(TEXT("Ball retained before marker"),G.Phase==EPlay::Carry && G.A[0].Throw.Left>0);
        C.Move={1,0};
        G.Act(0,C,.001f);
        G.Travel(.001f);
        TestTrue(TEXT("Locked receiver even if stick reverses"),G.Phase==EPlay::Pass &&
            G.PassReceiver==2 && G.JumpFlight && !G.LobFlight && G.A[0].JumpPassLeft);
        C.Move={0,-1};
    }
    P.Finish=EFinish::Lay;
    M.StartLay(0,"OB_Finger_Roll",false);
    const auto& Profile=M.MoveTiming(P.MoveClip);
    P.Lay=(Profile.LaneOpenS+Profile.LayTime)*.5f;
    P.LayButton=.15f;
    const float Lift=M.Height(0);
    TestTrue(TEXT("Airborne after meter stop, before physical release"),Lift>0 && M.TryJumpPass(0,C));
    TestTrue(TEXT("No height discontinuity"),FMath::IsNearlyEqual(M.Height(0),Lift) && !P.Lay);
    M.Travel(M.JumpPassReleaseS());
    TestFalse(TEXT("Cannot redirect a released pass"),M.TryJumpPass(0,C));
    M.Phase=EPlay::Shot;
    TestFalse(TEXT("Released layup excluded"),M.TryJumpPass(0,C));

    JumpPassFixture::SetUp(M);
    P.Finish=EFinish::Power;
    P.P=M.Rim(0)-V2(1.8,0);
    M.Launch(0,false);
    M.Elapsed=M.Duration;
    TestFalse(TEXT("No pass at rim contact"),M.CanJumpPass(0));
    M.Elapsed=M.Duration*.6f;
    M.Ultimate=true;
    TestFalse(TEXT("Ultimate excluded"),M.CanJumpPass(0));
    M.Ultimate=false;
    M.PosterLocked=true;
    TestFalse(TEXT("Resolved poster excluded"),M.CanJumpPass(0));
    M.PosterLocked=false;
    C.PassTarget=1;
    M.Act(0,C,1.f/60);
    TestTrue(TEXT("Dunk owner accepts A before contact"),M.Phase==EPlay::Carry &&
        !M.DunkTrack() && !M.Made && !M.Points && M.PassReceiver==1);
    M.Travel(M.JumpPassReleaseS()+.01f);
    TestTrue(TEXT("Flight only ages after release"),M.Phase==EPlay::Pass &&
        FMath::IsNearlyEqual(M.Elapsed,.01f,.00001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJumpPassFlightTest,"T3.Trio.JumpPass.Flight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJumpPassFlightTest::RunTest(const FString&)
{
    FMatch Base;
    JumpPassFixture::SetUp(Base);
    for (int Mode:{0,1,2,3})
    {
        FMatch M=Base;
        auto& P=M.A[0];
        P.Finish=EFinish::Lay;
        P.Hold=.06f;
        const bool Swipe=Mode==2;
        const float Reach=M.PickReach(0,4,Swipe);
        M.A[4].P=M.A[4].Prev={0,Reach-.125};
        M.A[4].Face={0,-1};
        if (Swipe) M.A[4].Swipe=M.SwipeStart;
        if (Mode==1 || Mode==3) M.RefreshScreenPass(1);
        if (Mode==3) M.Live+=.75f;
        FCommands C;
        C.Pass=true;
        C.PassTarget=1;
        if (!TestTrue(TEXT("Gather accepts A"),M.TryJumpPass(0,C))) return false;
        M.Live+=M.JumpPassReleaseS();
        M.Travel(M.JumpPassReleaseS());
        const bool Edge=Mode==1;
        TestTrue(TEXT("Screen credit evaluated at physical release"),M.ScreenFlight==Edge &&
            FMath::IsNearlyEqual(M.PassRate,Base.DeliverySpeed(0,M.Goal)*(Edge ? 1.15f : 1.f),.0001f));
        M.Travel(M.Duration);
        if (Swipe) TestTrue(TEXT("Swipe still deflects"),M.Phase==EPlay::Loose && M.Message=="PASS TIP");
        else TestEqual(TEXT("Marginal pick clears only on live screen"),M.Owner,Edge ? 1 : 4);
        if (P.JumpPassAge>=0 && P.JumpPassAge<P.JumpPassLandS)
            M.Travel(P.JumpPassLandS-P.JumpPassAge);
        TestTrue(TEXT("Landing uses independent clock"),M.Height(0)<.001f);
    }
    return true;
}
#endif
