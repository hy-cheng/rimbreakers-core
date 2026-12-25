#include "Match.h"
#include "Scouting.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenPassWindowTest,"T3.Trio.ScreenPass.Window",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenPassWindowTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,404,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.Live=2;
    M.RefreshScreenPass(1);
    TestTrue(TEXT("Cutter immediately eligible"),ScreenPassBonus(M,1));
    TestFalse(TEXT("No team-wide credit"),ScreenPassBonus(M,2));
    TestFalse(TEXT("Turn beyond expiry"),ScreenPassBonus(M,1,false,.81f));
    M.Live=2.6f;
    M.RefreshScreenPass(1);
    M.Live=3.399f;
    TestTrue(TEXT("Fresh screen refreshes"),ScreenPassBonus(M,1));
    M.Live=2.6f+.8f;
    TestFalse(TEXT("Refresh does not stack"),ScreenPassBonus(M,1));
    M.RefreshScreenPass(1);
    ++M.Id;
    TestFalse(TEXT("Possession scopes the credit"),ScreenPassBonus(M,1));

    for (auto& P:M.A)
    {
        P.Cancel();
        P.Velocity={};
        P.Fuel=M.T.MaxTurbo;
    }
    M.A[0].P=M.Rim(0)-V2(4.8,3);
    M.A[1].P=M.Rim(0)-V2(4.2,0);
    M.A[4].P=M.Rim(0)-V2(1,4);
    M.A[3].P=M.Rim(0)-V2(1,-4);
    M.A[5].P={-7,-4};
    // The default receiver is a layup-only guard. Isolate the screen
    // bonus with an eligible finisher, as in the frame passing control.
    M.Data[1].Finish=85;
    const auto Ordinary=M.SolveAlleyOop(0,{},1);
    M.RefreshScreenPass(1);
    const auto Open=M.SolveAlleyOop(0,{},1);
    TestTrue(TEXT("Open alley uses one bonus"),Open.Valid() && Ordinary.Valid() && Open.ScreenFlight &&
        FMath::IsNearlyEqual(Open.FlightRate,Ordinary.FlightRate*1.15f) &&
        FMath::IsNearlyEqual(Open.ToCatch(),Ordinary.ToCatch()/1.15f,.0001f) &&
        FMath::IsNearlyEqual(Open.RipBonusM,Ordinary.RipBonusM-.25f));
    M.A[4].P=M.Rim(0)-V2(1,0);
    TestFalse(TEXT("Set protector excludes lob"),ScreenPassBonus(M,1,true));
    TestTrue(TEXT("Ordinary pass still eligible"),ScreenPassBonus(M,1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenPassReachTest,"T3.Trio.ScreenPass.Reach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenPassReachTest::RunTest(const FString&)
{
    FMatch Base;
    Base.Start(-1,119,nullptr,180,false,FString(),3);
    Base.Gain(0);
    Base.Live=Base.Clock=Base.Time=Base.Transition=8;
    for (auto& P:Base.A)
    {
        P.Cancel();
        P.Velocity={};
        P.Fuel=Base.T.MaxTurbo;
    }
    Base.Data[0].ReplacesMove="Chest:Pass";
    Base.A[0].P={};
    Base.A[1].P={6,0};
    Base.A[2].P={-6,4};
    Base.A[3].P=Base.A[3].Prev={-4,-5};
    Base.A[4].P=Base.A[4].Prev={1,5};
    Base.A[5].P=Base.A[5].Prev={-7,-4};
    for (bool Big:{false,true})
    {
        Base.A[0].ForwardRig=Big;
        FMatch Read=Base;
        Read.RefreshScreenPass(1);
        Read.RefreshScreenPass(1);
        const auto Plan=HoopsAI::FPlanRead(Read,0).DeliveryTo(1);
        Read.BeginPass(0,false,{},1);
        TestTrue(TEXT("Preview and release agree"),FMath::IsNearlyEqual(Plan.Flight,Read.Duration,.0001f));
        TestTrue(TEXT("One multiplier after frame"),FMath::IsNearlyEqual(Read.PassRate,
            Base.DeliverySpeed(0,Base.A[1].P)*1.15f,.0001f));
        Read.Live+=1.f;
        for (bool Swipe:{false,true})
            TestTrue(TEXT("Pick and deflect stay latched after expiry"),FMath::IsNearlyEqual(
                Read.PickReach(0,4,Swipe),Base.PickReach(0,4,Swipe)-.25f,.0001f));

        for (bool Used:{false,true})
        {
            FMatch Lane=Base;
            Lane.A[0].P={-3,0};
            Lane.A[1].P={3,0};
            Lane.A[4].P=Lane.A[4].Prev={0,Base.PickReach(0,4)-.125};
            Lane.A[4].Face={0,-1};
            if (Used) Lane.RefreshScreenPass(1);
            Lane.BeginPass(0,false,{},1);
            Lane.Travel(Lane.Duration);
            TestEqual(TEXT("Marginal lane clears only after screen"),Lane.Owner,Used ? 1 : 4);
        }
    }
    return true;
}
#endif
