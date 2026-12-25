#include "AIPower.h"
#include "Scouting.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIPowerChoiceTest, "T3.Policy.Power.Choice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIPowerChoiceTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Lineup[] = {"saran_batbayar", "defne_aksoy", "mina_takahashi",
                            "val_kovacs", "ji_yeon_park", "luana_ferraz"};
    for (int Size : {2, 3})
    {
        FMatch M;
        M.Start(-1, 119, Lineup, 180, true, FString(), Size);
        M.ConfigureQuickMatch();
        M.Gain(Size);
        M.Live = 5;
        M.A[Size].P = {};
        for (int I : M.TeamPlayers(0))
        {
            M.A[I].P = V2(1 + I, 0);
            M.A[I].Face = V2(-1, 0);
        }
        const float Dt = 1.f / M.T.Verification.SimulationHz;
        const int Cost = M.ChargeCost(0, false);
        int &Bar = M.Economy.Power[0];
        M.Data[0].SignatureImpact = 10;
        M.Data[1].SignatureImpact = 80;
        FCommands C[FMatch::MaxPlayers]{};
        bool Done[FMatch::MaxPlayers]{};
        auto Resolve = [&]() {
            C[0].Special = C[1].Special = true;
            ChoosePower(M, C, Done, Dt);
        };
        Bar = Cost - 1;
        Resolve();
        TestTrue(TEXT("Partial segment cannot fund either skill"), !C[0].Special && !C[1].Special);
        Bar = Cost;
        Resolve();
        TestTrue(TEXT("Better legal skill beats action order"), !C[0].Special && C[1].Special);
        TestTrue(TEXT("Selection is silent and does not spend"), Bar == Cost && !M.A[1].Step &&
            M.A[1].Used != M.Id && M.A[0].Used != M.Id && !M.HexDuration);
        M.A[1].Face *= -1;
        Resolve();
        TestTrue(TEXT("Illegal favorite yields the segment"), C[0].Special && !C[1].Special);
        M.A[1].Face *= -1;
        M.Selected = 0;
        Resolve();
        TestTrue(TEXT("A valid human press has priority"), C[0].Special && !C[1].Special);
        M.Selected = -1;
        Bar = 2 * Cost;
        Resolve();
        TestTrue(TEXT("Two full segments can serve both legal requests"), C[0].Special && C[1].Special);
        Bar = Cost;
        Resolve();
        TestTrue(TEXT("Only gameplay spends"), M.Signature(1, C[1], Dt) && !M.TeamPower(0));
        Bar = Cost;
        M.A[1].Step = 0;
        Resolve();
        TestTrue(TEXT("The refill goes to the unused teammate"), C[0].Special && !C[1].Special);
        M.Economy.Enabled = false;
        Resolve();
        TestTrue(TEXT("Unpooled mode leaves commands intact"), C[0].Special && C[1].Special);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIPowerWindowTest, "T3.Policy.Power.Overflow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIPowerWindowTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Lineup[] = {"val_kovacs", "mina_takahashi", "sina_taufa",
                            "ji_yeon_park", "amara_okafor", "luana_ferraz"};
    for (int Size : {2, 3})
    {
        FMatch M;
        M.Start(-1, 119, Lineup, 180, true, FString(), Size);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live = 5;
        M.Clock = M.T.Possession - M.Live;
        auto &H = M.A[0];
        H.Face = Unit(M.Rim(0));
        H.P = M.Rim(0) - H.Face * ((M.T.DunkRadius + M.T.Arc) * .5);
        H.Velocity = H.Face * M.Speed(0, true);
        for (int I : M.Players())
            if (I != 0) M.A[I].P = M.Rim(1);
        const auto &Rules = M.ChargeRules();
        const int Cap = Rules.PowerSegments * M.ChargeCost(0, false);
        const int Gain = Rules.PowerGain(Rules.Make) + Rules.PowerGain(Rules.Assist);
        M.Economy.Power[0] = Cap - Gain;
        TestFalse(TEXT("Exact refill still fits"), PowerAtRisk(M, 0));
        ++M.Economy.Power[0];
        TestTrue(TEXT("Recognize overflow before the bar fills"), PowerAtRisk(M, 0));
        const FPlanRead R(M, 0);
        TestTrue(TEXT("Use the safe signature before a routine setup"), UsePowerWindow(M, R, {}) &&
            M.Plans[0].Edge.Special && M.TeamPower(0) == Cap - Gain + 1);
        M.Plans[0] = {};
        FDelivery Pass;
        Pass.Mandatory = true;
        TestFalse(TEXT("Do not sacrifice a breakaway"), UsePowerWindow(M, R, Pass));
        M.A[0].Used = M.Id;
        M.Economy.Power[0] = Cap;
        TestFalse(TEXT("No repeat even with a full bar"), UsePowerWindow(M, R, {}));
        // An ordinary swing at equal depth, with Val in the last slot.
        // Use the actual swept pass and catch projection, then take away
        // the receiver's eligibility between the read and the decision.
        const int To = Size - 1;
        Swap(M.Data[0], M.Data[To]);
        auto &Wing = M.A[To];
        Wing.P = H.P;
        Wing.Velocity = {};
        Wing.Face = H.Face;
        H.P = M.Rim(0) - V2(3.5, 4.5);
        H.Velocity = {};
        H.Face = Unit(Wing.P - H.P);
        const FPlanRead Swing(M, 0);
        const auto Feed = Swing.DeliveryTo(To);
        TestTrue(TEXT("Price and select the open scoring catch"),
            Feed.PowerValue > 0 && UsePowerWindow(M, Swing, Feed) &&
            M.Plans[0].Edge.Pass && M.Plans[0].Edge.PassTarget == To);
        M.Plans[0] = {};
        Wing.Used = M.Id;
        TestFalse(TEXT("Do not reserve a stale scoring window"), UsePowerWindow(M, Swing, Feed));
        TestEqual(TEXT("No speculative debit"), M.TeamPower(0), Cap);
    }
    return true;
}
#endif
