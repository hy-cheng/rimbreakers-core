#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
FMatch LegendaryCourt()
{
    FMatch M;
    const FName Lineup[]={"val_kovacs","mina_takahashi","amara_okafor","freya_lindqvist"};
    M.Start(1,119,Lineup,90);
    M.Live=2;
    M.Gain(0);
    M.A[0].P=M.Rim(0)-V2(7,0);
    M.A[0].Meter=M.Data[0].UltimateCost;
    M.A[2].P={0,3};
    M.Ball=M.A[0].P;
    M.Clock=8;
    return M;
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLegendaryFreezeTest,"T3.Rules.LegendaryFreeze",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLegendaryFreezeTest::RunTest(const FString&)
{
    auto M=LegendaryCourt();
    int Calls=0, Stings=0;
    auto CountSting=[&](int32 I){ TestEqual(TEXT("Activating athlete"),I,0); ++Stings; };
    M.OnUltimateActivated.AddLambda(CountSting);
    M.OnLegendaryUltimate.AddLambda([&](int32 I)
    {
        ++Calls;
        TestTrue(TEXT("Rival triggers at freeze start"),I==0 && M.LegendaryFrozen() && M.Time==90);
    });
    auto Preview=M;
    Preview.Commit(0,{});
    TestEqual(TEXT("Forecast cannot signal HUD"),Calls,0);
    TestTrue(TEXT("Legal five-star"),M.Commit(0,{}));
    TestEqual(TEXT("One event"),Calls,1);
    TestFalse(TEXT("Repeated press during freeze rejected"),M.Commit(0,{}));
    TestEqual(TEXT("Only live activation signals audio"),Stings,1);
    TestEqual(TEXT("Default duration"),M.LegendaryDurationS,1.f);
    const auto Ball=M.Ball;
    const auto Player=M.A[2].P;
    const int Seed=M.Rand.GetCurrentSeed();
    M.A[2].Lock=.6f;
    constexpr float Frame=1.f/60;
    for (int K=0;K<59;++K) M.Step(Frame,{});
    TestTrue(TEXT("Before last tick"),M.LegendaryFrozen() && !M.Elapsed);
    M.Step(Frame,{});
    TestTrue(TEXT("Exactly one second"),!M.LegendaryFrozen() && !M.Elapsed && M.Time==89 &&
        FMath::IsNearlyEqual(M.Clock,7.f,.0001f));
    TestTrue(TEXT("World held"),M.A[2].Lock==.6f && M.A[2].P==Player && M.Ball==Ball &&
        M.Rand.GetCurrentSeed()==Seed && Calls==1);
    M.Step(Frame,{});
    TestTrue(TEXT("Tell resumes"),M.Elapsed>0 && M.A[2].Lock<.6f);
    TestEqual(TEXT("No replay after freeze"),Stings,1);
    auto Late=LegendaryCourt();
    Late.OnUltimateActivated.AddLambda(CountSting);
    Late.Time=.999f;
    Late.OnLegendaryUltimate.AddLambda([&](int32){++Calls;});
    TestTrue(TEXT("Subsecond skips splash"),Late.Commit(0,{}) && !Late.LegendaryFrozen() && Calls==1);
    Late.Step(Frame,{});
    TestTrue(TEXT("Immediate tell"),Late.Elapsed>0);
    auto Exact=LegendaryCourt();
    Exact.Time=1;
    TestTrue(TEXT("Inclusive threshold"),Exact.Commit(0,{}) && Exact.LegendaryFrozen());
    auto Other=LegendaryCourt();
    Other.Data[0].Id=Other.Data[1].Id;
    Other.OnUltimateActivated.AddLambda(CountSting);
    TestTrue(TEXT("Same move, lower card rarity"),Other.Commit(0,{}) && !Other.LegendaryFrozen());
    TestEqual(TEXT("Skipped freeze and ordinary activation each sting once"),Stings,3);
    auto Short=LegendaryCourt();
    Short.LegendaryDurationS=.4f;
    Short.Commit(0,{});
    Short.Step(.41f,{});
    TestTrue(TEXT("Subframe resume"),FMath::IsNearlyEqual(Short.Elapsed,.01f,.0001f) &&
        FMath::IsNearlyEqual(Short.Clock,7.59f,.0001f) && FMath::IsNearlyEqual(Short.Time,89.59f,.0001f));
    auto Expired=LegendaryCourt();
    Expired.Clock=Expired.LegendaryDurationS;
    TestTrue(TEXT("Inclusive possession threshold"),Expired.CanLegendaryFreeze(0));
    Expired.Clock=.8f;
    Expired.OnLegendaryUltimate.AddLambda([&](int32){++Calls;});
    TestFalse(TEXT("Insufficient shot clock for freeze"),Expired.CanLegendaryFreeze(0));
    TestTrue(TEXT("Immediate activation"),Expired.Commit(0,{}) && !Expired.LegendaryFrozen() && Calls==1);
    for (int K=0; K<49; ++K) Expired.Step(Frame,{});
    TestTrue(TEXT("Ball in flight after possession clock expires"),Expired.Team==0 &&
        Expired.Ultimate && (Expired.Phase==EPlay::Dunk || Expired.Phase==EPlay::Shot));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLegendaryInputTest,"T3.Rules.LegendaryInput",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLegendaryInputTest::RunTest(const FString&)
{
    auto M=LegendaryCourt();
    M.Commit(0,{});
    FCommands Jump,Swap;
    Jump.Jump=true;
    Swap.Pass=true;
    M.Step(.85f,Swap);
    TestFalse(TEXT("Early edge dropped"),M.LateActions[2].Buffered);
    M.Step(.05f,Jump);
    M.Step(.1f,Swap);
    TestTrue(TEXT("First late action only"),M.LateActions[2].Edge.Jump && !M.LateActions[2].Edge.Pass);
    M.Step(1.f/60,{});
    TestTrue(TEXT("Buffered jump consumed"),M.Selected==2 && M.A[2].Air>0 && !M.LateActions[2].Buffered);
    auto Local=LegendaryCourt();
    Local.LocalTeams=true;
    Local.Cpu[2]=true;
    Local.Commit(0,{});
    Local.Step(.9f,{});
    Local.Script[2]=Local.Script[3]=Jump;
    Local.Step(.1f,{});
    TestTrue(TEXT("Human seat only"),!Local.LateActions[2].Buffered && Local.LateActions[3].Buffered);
    return true;
}
#endif
