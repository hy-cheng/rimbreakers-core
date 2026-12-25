#include "Scouting.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPointPressureTest, "T3.Policy.PointPressure",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPointPressureTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    M.Time = M.Clock = M.Live = 8;
    auto &H = M.A[0];
    auto &P = M.A[2];
    auto &N = M.Plans[2];
    H.P = {};
    H.Mark = 2;
    P.Mark = 0;
    P.Fuel = M.T.MaxTurbo;
    P.Meter = 0;
    const V2 In = Unit(M.Rim(0));
    const float Dt = 1 / M.T.Decision.Hz;
    auto Read = [&](double Distance) {
        N = {};
        N.Id = M.Id;
        N.Owner = M.Owner;
        N.Phase = M.Phase;
        N.Selected = M.Selected;
        P.P = H.P + In * Distance;
        P.Face = Unit(H.P - P.P);
        Guard(M, FPlanRead(M, 2), Dt);
    };
    Read(M.T.Defense.CloseoutDistanceM + M.T.Gap);
    TestTrue(TEXT("Approach with the motor outside assist range"), N.Urgent && !N.PressureAssist);
    M.DefenseRules.LockBaseChance = 1; // Exercise the paid closeout branch.
    M.Data[0].Range = 45;
    H.StrongLeft = true;
    Read(M.DefenseRules.ExitM);
    const V2 Driver = N.Target;
    const V2 Start = P.P;
    auto C = M.Steer(2, Dt);
    TestTrue(TEXT("A closeout requests the normal stance and turbo input"), C.Stance && C.Turbo);
    M.AssistLockdown(2, C, false);
    TestTrue(TEXT("Gameplay brakes the closeout without translating the defender"),
             P.P == Start && C.Stance && !C.Turbo && M.IsLockedDown(2));
    M.Data[0].Range = 95;
    H.StrongLeft = false;
    Read(M.DefenseRules.EnterM);
    TestTrue(TEXT("Crowd a shooter and reverse the center shade"), (N.Target | In) < (Driver | In) &&
             N.Target.Y * Driver.Y < 0);
    H.P.Y = M.T.Width * .25;
    Read(M.DefenseRules.EnterM);
    TestTrue(TEXT("Deny the middle on a wing"), ((N.Target - H.P) | M.AngleDirection(0)) < 0);
    Read(-M.T.Gap);
    C = M.Steer(2, Dt);
    M.AssistLockdown(2, C, false);
    TestTrue(TEXT("Lost position requires pursuit"), !C.Stance && !M.IsLockedDown(2) && P.GuardState.RunTarget == 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDunkReturnTest, "T3.Policy.DunkReturn",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDunkReturnTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Roster[] = {"sina_taufa", "nour_el_sayed", "amara_okafor", "ji_yeon_park"};
    M.Start(-1, 13, Roster);
    M.Gain(0);
    M.Live = M.Clock = M.Time = 8;
    M.Grace = M.Victims = 0;
    auto &H = M.A[0];
    const V2 Hoop = M.Rim(0);
    const double Range=3.12; // Only B and the legacy arc fit here.
    H.P = Hoop - V2(Range, 0);
    H.Face = {1, 0};
    H.Velocity = H.Face * M.Speed(0);
    H.Fuel = M.T.MaxTurbo;
    M.A[3].P = H.P - H.Face * M.T.Partner.SpaceM;
    auto &Help = M.A[2];
    Help.P = Hoop - H.Face * M.T.Gap;
    Help.Face = -H.Face;
    // Use an ordinary block so this timing case is independent of the
    // paint-only Ultimate rule and the signature's cooldown.
    Help.Meter = 0;
    Help.Used = M.Id;
    Help.Fuel = M.T.MaxTurbo;
    Help.Lock = M.T.DunkTime + M.T.Shot.FinishHoldS;
    FCommands C;
    C.Move = H.Face;
    C.Turbo = C.Shoot = true;
    const auto Seed = M.DunkRolls.GetCurrentSeed();
    const auto Long = FPlanRead(M, 0).Look(C);
    TestTrue(TEXT("Can recover during an authored take"), Long.Risk > 0);
    TestEqual(TEXT("No animation draw during preview"), M.DunkRolls.GetCurrentSeed(), Seed);
    TestEqual(TEXT("The forecast leaves the defender alone"), Help.Lock, M.T.DunkTime + M.T.Shot.FinishHoldS);
    // The authored take can still draw after a repeat, at reduced weight.
    int Previous = -1;
    for (int K = PowerDunks::Count; ; ++K)
    {
        const auto* Track = PowerDunks::Timing(K);
        if (!Track) break;
        if (Track->NearM<=Range && Track->FarM>=Range && Track->Weight>0)
            Previous = K;
    }
    M.FinishHistory.Record(PowerDunks::ClipName(Previous));
    const auto RepeatRisk=FPlanRead(M, 0).Look(C).Risk;
    TestTrue(TEXT("A repeated take still allows late recovery"),RepeatRisk>0 && RepeatRisk<=Long.Risk);
    M.FinishHistory={};
    Help.Lock = M.Time;
    const auto Open = FPlanRead(M, 0).Look(C);
    TestTrue(TEXT("No penalty for an open finish"), Open.Risk == 0 && Open.Utility > 0 && Open.EV > Long.EV);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpportunityTest, "T3.Policy.Opportunity",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBandCounterTest, "T3.Policy.BandCounter",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBandCounterTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Roster[] = {"luana_ferraz", "nadege_pierre_louis", "tala_dizon", "defne_aksoy"};
    FMatch M;
    M.Start(-1, 404, Roster);
    M.Gain(2);
    M.Live = M.Clock = M.Time = 8;
    M.Grace = M.Victims = 0;
    auto &H = M.A[2];
    H.P = M.Rim(1) + V2((M.Data[2].UltimateMinM + M.Data[2].UltimateMaxM) * .5, 0);
    M.TeamReach[0] = M.Time;
    H.Meter = M.Data[2].UltimateCost;
    M.A[0].P = H.P - V2(2, 0);
    M.A[3].P = M.Rim(1);
    M.A[3].Lock = M.Time; // Isolate the trigger from a mandatory outlet.
    auto &Counter = M.A[1];
    Counter.P = H.P + V2(M.T.Pass.OpenM, 0);
    Counter.Face = Unit(H.P - Counter.P);
    Counter.Meter = M.Data[1].UltimateCost;
    TestTrue(TEXT("Scoring band is legal"), M.CanUltimate(2, {}));
    TestFalse(TEXT("Do not fire Lights Out into a chase counter"), FPlanRead(M, 2).Ultimate());
    const bool Setup = M.Setup(2, M);
    TestTrue(TEXT("Leave the covered spot or feed the cutter"),
             !Setup || M.Plans[2].Edge.Pass || Gap(M.Plans[2].Target, H.P) > M.T.Decision.ArrivalM);
    Counter.Meter = 0;
    TestTrue(TEXT("Fire as soon as the counter goes away"), FPlanRead(M, 2).Ultimate());
    M.Time = M.Data[2].UltimateTellS;
    TestFalse(TEXT("A legal pose with too little clock is ineligible"), FPlanRead(M, 2).Ultimate());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTellCloseTest, "T3.Policy.TellClose",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTellCloseTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119);
    M.Gain(2);
    M.Live = M.Clock = M.Time = 8;
    M.Grace = M.Victims = 0;
    auto &H = M.A[2];
    H.P = M.Rim(1) + V2(M.T.Arc, 0);
    H.Caught = H.Shield = 0;
    H.Meter = M.Data[2].UltimateCost;
    M.A[1].P = M.Rim(0);
    auto &Guard = M.A[0];
    Guard.P = H.P + V2(M.T.StealRange + M.T.Decision.ArrivalM, 0);
    Guard.Face = Unit(H.P - Guard.P);
    Guard.Velocity = {};
    TestTrue(TEXT("Legal catch"), M.CanUltimate(2, {}));
    TestFalse(TEXT("Defender can step into the tell after reacting"), FPlanRead(M, 2).Ultimate());
    M.Audit.SampleAge = M.T.Decision.PerceptionS;
    Guard.Prev = Guard.P;
    Guard.Velocity = -Guard.Face * M.Speed(0, true);
    Guard.P += Guard.Velocity * M.Audit.SampleAge;
    TestFalse(TEXT("An outbound sample inside hand range can still plant"), FPlanRead(M, 2).Ultimate());
    M.Audit.SampleAge = 0;
    M.TeamReach[0] = M.Data[2].UltimatePokeEndS;
    TestTrue(TEXT("Reach cooldown outlasts tell window"), FPlanRead(M, 2).Ultimate());
    auto &Help = M.A[1];
    Help.P = H.P + V2(0, M.T.StealRange - M.T.Decision.ArrivalM);
    Help.Face = Unit(H.P - Help.P);
    Guard.P = M.Rim(0);
    M.TeamReach[0] = 0;
    H.Shield = M.Data[2].UltimatePokeEndS - M.T.Poke * .5f;
    TestFalse(TEXT("Second defender contacts after shield expires"), FPlanRead(M, 2).Ultimate());
    H.Shield = M.Data[2].UltimatePokeEndS + M.T.Poke;
    TestTrue(TEXT("Protected through the whole window"), FPlanRead(M, 2).Ultimate());
    H.Shield = 0;
    Help.Arm = M.T.Poke;
    TestFalse(TEXT("Helper recovers in time to start a poke"), FPlanRead(M, 2).Ultimate());
    Help.Arm = 0;
    Help.Reach = M.T.Poke;
    Help.Victim = 2;
    M.Data[2].UltimatePokeStartS = M.T.Poke;
    M.TeamReach[0] = M.Data[2].UltimatePokeEndS;
    TestFalse(TEXT("Cooldown does not cancel a reach in flight"), FPlanRead(M, 2).Ultimate());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTellRelayTest, "T3.Policy.TellRelay",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTellRelayTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Lineup[] = {"nour_el_sayed", "tala_dizon", "luana_ferraz", "soraia_vance"};
    M.Start(-1, 73, Lineup, 150);
    M.Gain(0);
    M.Live = M.Clock = M.Time = 8;
    M.Grace = M.Victims = 0;
    M.A[0].Meter = M.Data[0].UltimateCost;
    M.Takeaway = M.Live;
    M.A[0].P = M.Rim(1);
    M.A[1].P = M.Rim(0);
    M.A[3].P = (M.A[0].P + M.A[1].P) * .5;
    M.A[3].Face = Unit(M.A[0].P - M.A[3].P);
    M.A[3].Meter = M.Data[3].UltimateCost;
    M.TeamReach[1] = M.Time;
    M.A[2].Lock = M.Time;
    TestTrue(TEXT("No relay counter without an actionable partner"), FPlanRead(M, 0).Ultimate());
    M.A[2].Lock = M.Data[0].UltimateTellS * .5f;
    TestFalse(TEXT("Partner recovers before the end of the relay tell"), FPlanRead(M, 0).Ultimate());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOutletSightTest, "T3.Policy.OutletSight",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOutletSightTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    M.Live = M.Clock = M.Time = 8;
    M.Transition = M.Live;
    M.A[0].P = {};
    M.A[1].P = {6, 0};
    M.A[3].P = M.A[3].Prev = {-4, -5};
    auto &Q = M.A[2];
    Q.P = Q.Prev = {1, 5};
    Q.Face = Unit(-Q.P);
    TestTrue(TEXT("Take a clear transition outlet"), FPlanRead(M, 0).Delivery().Mandatory);
    Q.P = Q.Prev = {1, M.T.Intercept + M.T.InterceptScale * M.Data[2].Steal + M.T.Pass.RiskBufferM};
    Q.Face = Unit(-Q.P);
    const auto Pass = FPlanRead(M, 0).Delivery();
    TestTrue(TEXT("Do not throw a flat pass through the first reachable step"),
             Pass.Lob || Pass.Risk > M.T.Pass.MaxRisk);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLastSeenCounterTest, "T3.Policy.LastSeenCounter",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLastSeenCounterTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    M.Live = M.Clock = M.Time = 8;
    const auto Hoop = M.Rim(0);
    auto &H = M.A[0];
    H.P = Hoop - V2(M.Data[0].SignatureValue - M.T.Decision.ArrivalM, 0);
    H.Fuel = M.T.MaxTurbo;
    H.Used = -1;
    M.A[2].P = M.A[2].Prev = M.Rim(1);
    auto &Guard = M.A[3];
    Guard.Meter = M.Data[3].UltimateCost;
    const float Radius = M.Data[3].UltimateRadiusM;
    Guard.P = Hoop + V2(0, Radius + M.T.Decision.ArrivalM);
    Guard.Prev = Hoop + V2(0, Radius - M.T.Decision.ArrivalM);
    FCommands C;
    C.Move = Unit(Hoop - H.P);
    C.Turbo = C.Special = true;
    TestTrue(TEXT("One projected step cannot clear a charged rim stop"), FPlanRead(M, 0).Look(C).Risk == 1);
    Guard.Prev = Guard.P = M.Rim(1);
    TestTrue(TEXT("Clear finish remains available"), FPlanRead(M, 0).Look(C).EV > 0);
    return true;
}
#endif
