#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Regulation.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchRecoveryTest,"T3.Stability.MatchRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMatchRecoveryTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    auto Previous=SetEnsureHandler([](const FEnsureHandlerArgs& Args) {
        return FCString::Strstr(Args.Message,TEXT("Invalid Ultimate participants")) ||
               FCString::Strstr(Args.Message,TEXT("Invalid Legendary hold")) ||
               FCString::Strstr(Args.Message,TEXT("Invalid Ultimate stop")) ||
               FCString::Strstr(Args.Message,TEXT("Missing regulation break profile"));
    });
    ON_SCOPE_EXIT { SetEnsureHandler(MoveTemp(Previous)); };
    TestFalse(TEXT("Unknown actor cannot trigger"),M.Commit(4,{}));
    M.Owner=INDEX_NONE;
    TestFalse(TEXT("Missing owner cannot be countered"),M.CanUltimate(2,{}));
    M.Owner=0;
    M.LegendaryActor=4;
    M.LegendaryLeft=.5;
    M.LateActions[0].Buffered=true;
    M.Step(1.f/60,{});
    TestTrue(TEXT("Discard stale hold and inputs"),!M.LegendaryFrozen() && !M.LateActions[0].Buffered);
    M.LegendaryActor=2;
    M.LegendaryLeft=-1;
    M.Stopper=INDEX_NONE;
    M.StopLeft=.01f;
    const float Before=M.Live;
    M.Step(1.f/60,{});
    TestTrue(TEXT("Resume once without awarding a counter"),!M.LegendaryFrozen() && !M.StopLeft &&
        M.Owner==0 && FMath::IsNearlyEqual(M.Live-Before,1.f/60));
    FRegulation Script;
    Script.Frame=152;
    M.T.DefenderReads.Beaten.Reset();
    Script.Observe(M,M);
    TestTrue(TEXT("Missing profile fails only the scripted observation"),
        Script.Seen.Contains("Break") && Script.Failed==1 && Script.Frame==153);
    return true;
}
#endif
