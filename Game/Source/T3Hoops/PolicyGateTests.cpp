#include "Scouting.h"
#include "fixture.h"

CORE_TEST(FOpportunityTest, "T3.Policy.Opportunity")
bool FOpportunityTest::RunTest(const FString &)
{
    FCharge Late{0, 57.533f}, Open{1, 30.f};
    TestFalse(TEXT("Full without a window is report-only"), Late.UnusedSafe());
    Open.ObserveSafe(32.f);
    Open.ObserveSafe(35.f);
    TestTrue(TEXT("One actionable charge is mandatory"), Open.UnusedSafe());
    Late.Fire = 59.f;
    TestTrue(TEXT("A teammate firing cannot cover it"), Open.UnusedSafe());
    Open.Fire = 35.f;
    TestFalse(TEXT("Gameplay accepted the charge"), Open.UnusedSafe());
    TestEqual(TEXT("First window starts the clock"), Open.Response(), 3.f);

    FUltimateAudit Gate;
    TestFalse(TEXT("No fill has no quota"), Gate.Fails(0));
    Gate.Count(FCharge{0, 57.533f});
    TestFalse(TEXT("No safe activation before horn"), Gate.Fails(0));
    Gate.Count(Open);
    TestFalse(TEXT("One eligible and served passes both teams"), Gate.Fails(0));
    Open.Fire = -1;
    Gate.Count(Open);
    TestTrue(TEXT("A second unspent safe charge fails"), Gate.Fails(0));
    Open.Fire = 35.f;
    Open.Skips = 1;
    FUltimateAudit Recovered;
    Recovered.Count(Open);
    TestTrue(TEXT("Late recovery cannot erase a skip"), Recovered.Fails(0));
    return true;
}

CORE_TEST(FUltimateTimingTest, "T3.Policy.UltimateTiming")
bool FUltimateTimingTest::RunTest(const FString &)
{
    FBehavior Audit;
    Audit.Charges.Add(FCharge{0, 2.f});
    Audit.Charges.Add(FCharge{0, 6.f});
    auto &First = Audit.Charges[0];
    auto &Next = Audit.Charges[1];
    TestEqual(TEXT("No safe read has no response"), First.Response(), -1.f);
    First.ObserveSafe(10.f);
    First.ObserveSafe(14.f);
    Audit.Fired(0, 15.f);
    TestEqual(TEXT("Role wait is setup"), First.Setup(20.f), 8.f);
    TestEqual(TEXT("Missed opportunity cannot restart response"), First.Response(), 5.f);
    TestEqual(TEXT("Second charge still waiting at horn"), Next.Setup(20.f), 14.f);
    TestEqual(TEXT("No invented window for a banked charge"), Next.FirstSafe, -1.f);
    Next.ObserveSafe(16.f);
    Audit.Fired(0, 16.f);
    TestEqual(TEXT("Same decision response"), Next.Response(), 0.f);
    return true;
}
