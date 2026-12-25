#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtScaleTest, "T3.Rules.CourtScale",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCourtScaleTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1, 119, nullptr, 90, true, TEXT("Court_Scale85_Test"));
    TestTrue(TEXT("Corner"), M.Bound(V2(20, 20)).Equals(V2(10.2, 5.95), .001));
    TestTrue(TEXT("Goal"), M.Rim(0).Equals(V2(8.925, 0), .001));
    TestTrue(TEXT("Rim height"), FMath::IsNearlyEqual(M.T.RimHeight, 3.05f));
    TestEqual(TEXT("Inside"), M.Value(6.09f, false), 2);
    TestEqual(TEXT("Outside"), M.Value(6.11f, false), 3);
    TestEqual(TEXT("Arc inclusive"), M.Value(6.1f, false), 2);
    TestEqual(TEXT("Corner inclusive"), M.Value(5.7f, false, 5.7f), 2);
    for (float Sign : {-1.f, 1.f})
    {
        const V2 At = M.Rim(0) + V2(0, Sign*5.71f);
        TestEqual(TEXT("Corner release"), M.Grade(0, At, EFinish::Jumper, M.T.Perfect, 0, false, false).Points, 3);
        TestEqual(TEXT("Corner dunk"), M.Value(5.71f, true, At.Y), 2);
    }
    TestEqual(TEXT("Falloff"), M.T.Arc, 6.f);
    const float Launch = M.T.DunkRadius;
    M.Start(-1, 119, nullptr, 90, true, TEXT("Solstice"));
    TestTrue(TEXT("Default restored"), M.Bound(V2(20, 20)).Equals(V2(12, 7), .001));
    TestEqual(TEXT("Default arc"), M.Value(5.11f, false), 2);
    TestEqual(TEXT("Default corner"), M.Value(5.71f, false, 5.71f), 2);
    TestEqual(TEXT("Launch unchanged"), M.T.DunkRadius, Launch);
    return true;
}
#endif
