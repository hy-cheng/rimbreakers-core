#include "Scouting.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOopPolicyTest, "T3.Policy.AlleyOop",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOopPolicyTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Lineup[] = {"ishani_menon", "sina_taufa", "luana_ferraz", "soraia_vance"};
    M.Start(-1, 97, Lineup, 90);
    M.Gain(0);
    M.Live = M.Clock = 8;
    M.Time = 82;
    for (auto &P : M.A)
    {
        P.Cancel();
        P.Fuel = M.T.MaxTurbo;
        P.Velocity = {};
        P.Meter = 0;
    }
    M.A[0].P = M.Rim(0) - V2(8, 3);
    M.A[1].P = M.Rim(0) - V2(4.2, 0);
    // Keep the clean baseline outside help range for the full lob flight.
    M.A[2].P = M.Rim(1) + V2(1, 4);
    M.A[3].P = M.Rim(1) + V2(1, -4);
    FPlanRead R(M, 0);
    ObserveOops(M);
    auto ReadCut = [&]() {
        M.Audit.NextOopRead[0] = 0; // independent static scenarios
        return OopValue(R, M.Audit);
    };
    TestTrue(TEXT("An open stationary receiver can burst"), ReadCut() > 0);
    M.A[1].Velocity = V2(M.Speed(1,true), 0);
    const int Seed = M.DunkRolls.GetCurrentSeed();
    const float Clean = ReadCut();
    TestTrue(TEXT("Reward a clean scoring cut"), Clean > 0);
    TestTrue(TEXT("No second forecast on same tick"), OopValue(R, M.Audit) < 0);
    TestEqual(TEXT("No speculative animation draw"), M.DunkRolls.GetCurrentSeed(), Seed);
    M.A[1].Fuel = M.AlleyRules.TurboCost - 1;
    TestTrue(TEXT("Insufficient fuel"), ReadCut() < 0);
    M.A[1].Fuel = M.T.MaxTurbo;
    M.A[2].P = V2(M.SolveAlleyOop(0).Catch);
    TestTrue(TEXT("Wait out an apex defender"), ReadCut() < 0);
    M.A[2].P = (M.A[1].P + M.Rim(0)) * .5;
    TestTrue(TEXT("A body lowers value"), ReadCut() < Clean);
    M.A[2].P = M.Rim(1) + V2(1, 4);
    M.AlleyAttempts[0].Add(M.Live);
    ObserveOops(M);
    ObserveOops(M);
    TestEqual(TEXT("Count each attempt once"), M.Audit.OopCount[0], 1);
    TestTrue(TEXT("Repeat and soft cap discount"), ReadCut() < Clean);
    M.AlleyAttempts[0].Reset();
    TestTrue(TEXT("Short game cap survives repeat expiry"), ReadCut() < Clean);
    M.Audit.OopGameS = 180;
    TestEqual(TEXT("Longer game allows another"), ReadCut(), Clean);
    M.BeginPass(0, true);
    if (!TestTrue(TEXT("Lob visible"), M.Alley.Valid())) return false;
    auto &Q = M.A[2];
    Q.Face = {-1, 0};
    Q.P = V2(M.Alley.Catch) - Q.Face * M.T.HandOffset;
    M.Elapsed = M.Alley.Apex - M.T.Jump * .5f;
    const float Fuel = Q.Fuel;
    TestTrue(TEXT("Defend the catch"), OopDefense(M, FPlanRead(M, 2)));
    TestTrue(TEXT("Schedule apex jump"), M.Plans[2].JumpAt >= M.Live);
    TestEqual(TEXT("Forecast does not spend turbo"), Q.Fuel, Fuel);
    TestTrue(TEXT("Help attacks the lane"), OopDefense(M, FPlanRead(M, 3)) &&
             M.Plans[3].JumpAt < 0 && M.Plans[3].Urgent);
    return true;
}
#endif
