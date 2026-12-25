#include "AIScreens.h"
#include "Scouting.h"
#include "DriveRead.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "OffenseView.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPairPickPriorityTest, "T3.Policy.PairPickPriority",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPairPickPriorityTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Roster[] = {"val_kovacs", "camille_laurent", "sina_taufa", "mina_takahashi"};
    FMatch M;
    M.Start(0, 119, Roster);
    M.Gain(0);
    M.Selected = 0;
    M.Live = 5;
    M.Clock = M.T.Possession;
    for (int I : M.Players()) M.A[I].Cancel();
    M.A[0].P = V2(2, 0);
    M.A[1].P = V2(2, 5);
    M.A[2].P = V2(3, 0);
    M.A[3].P = V2(4, 5);
    M.A[1].Meter = M.ChargeCost(1, true);
    M.ScreenWait[0] = M.T.Partner.ScreenCooldownS;
    M.A[0].Call=M.T.Partner.CallS;
    HoopsAI::CallPick(M);
    TestTrue(TEXT("Called pick starts on request even during cooldown"),
             M.Plans[1].CalledPick && M.A[1].Route == ERoute::Approach);
    M.Decide(1, M, 1.f / M.T.Decision.Hz);
    TestTrue(TEXT("Charged shooter continues the human call"), M.A[1].Route == ERoute::Approach);
    M.Human = M.Selected = -1;
    M.Plans[1].CalledPick = false;
    M.A[1].Route = ERoute::Space;
    M.ScreenWait[0] = 0;
    M.Decide(1, M, 1.f / M.T.Decision.Hz);
    TestTrue(TEXT("Pressure starts a pick before a charged catch setup"), M.A[1].Route == ERoute::Approach);
    for (ERoute Route : {ERoute::Approach, ERoute::Set})
    {
        M.A[1].Route = Route;
        TestFalse(TEXT("AI catch setup yields to active pick"), M.Setup(1, M));
        TestTrue(TEXT("Only the screen policy releases the pick"), M.A[1].Route == Route);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPairDriveReadTest, "T3.Policy.PairDriveRead",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPairDriveReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int I : {0, 2})
    {
        FMatch M;
        M.Start(-1, 119);
        M.Gain(I);
        M.Live = 5;
        M.Clock = 12;
        const int J = I ^ 2;
        const V2 In = Unit(M.Rim(M.Team));
        auto &H = M.A[I];
        auto &Q = M.A[J];
        for (int K : M.Players())
        {
            M.A[K].Cancel();
            M.A[K].P = -In * 4;
            M.A[K].Velocity = {};
            M.A[K].Fuel = 70;
            M.Data[K].Power = 60;
        }
        H.P = V2::ZeroVector;
        H.Face = In;
        Q.Face = -In;
        Q.P = In * 1.5 + Across(In) * .25;
        Q.Stance = M.T.PlantTime;
        const FPlanRead R(M, I);
        TestTrue(TEXT("Square mark seals straight drive"), BlockedDrive(R, R.Hoop));
        TestFalse(TEXT("Exit away from shaded hip"), BlockedDrive(R, H.P - Across(In) * 2));
        M.Decide(I, M, 1 / M.T.Decision.Hz);
        const auto &N = M.Plans[I];
        TestTrue(TEXT("Pair policy respects the shared veto"), N.Edge.Pass || !N.Edge.Flick.IsNearlyZero() ||
            !BlockedDrive(R, N.Target));
        Q.Stance = 0;
        M.Data[I].Power = 95;
        TestFalse(TEXT("Power advantage on an unprotected rim"), BlockedDrive(R, R.Hoop));
        M.A[J ^ 1].P = R.Hoop;
        TestTrue(TEXT("Help closes the power lane"), BlockedDrive(R, R.Hoop));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpinCountTest, "T3.Policy.SpinCount",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpinCountTest::RunTest(const FString &)
{
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    auto &Audit = M.Audit;
    M.Data[0].Handle = M.Data[1].Handle = M.T.Drive.EliteHandle;
    auto &P = M.A[0];
    P.CrossAge = UE_SMALL_NUMBER;
    P.MoveClip = "OB_Spin_R";
    P.LastCross = M.Live;
    P.Link.Clip = "OB_Link_Quick_L_To_Spin_R";
    Audit.ObserveDribble(M);
    P.Link.Clip = NAME_None;
    Audit.ObserveDribble(M);
    TestEqual(TEXT("One spin across planted link and resume"), Audit.SpinBands[2].Spins, 1);
    TestEqual(TEXT("Spin does not inflate crossovers"), Audit.Crossovers, 0);
    M.Owner = 1;
    Audit.ObserveDribble(M);
    TestEqual(TEXT("Same band counts once per possession"), Audit.SpinBands[2].Possessions, 1);
    ++M.Id;
    M.Data[1].Handle = M.T.Drive.MoveMinHandle;
    Audit.ObserveDribble(M);
    TestEqual(TEXT("Middle band includes its floor"), Audit.SpinBands[1].Possessions, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpinReadTest, "T3.Policy.SpinRead",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpinReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {-1, 1})
    {
        FMatch M;
        const FName Roster[] = {"ji_yeon_park", "dani_reyes", "soraia_vance", "freya_lindqvist"};
        M.Start(-1, 119, Roster);
        M.Passives = true;
        M.Gain(0);
        M.Live = 3;
        M.Clock = 8;
        auto &P = M.A[0];
        P.P = M.Rim(0) - V2(6, 0);
        P.Face = {1, 0};
        P.Velocity = P.Face * M.Speed(0);
        P.Mark = 2;
        P.Exposed = P.Shield = 0;
        auto &Guard = M.A[2];
        Guard.P = P.P + V2(1.1, Side * .85);
        Guard.Face = {1, 0}; // Hip-to-hip, running with the drive.
        Guard.Stance = Guard.Plant = 0;
        M.A[3].P = P.P + V2(-4, 0);
        FIntent Plan;
        const auto Seed = M.HandleRolls.GetCurrentSeed();
        TestTrue(TEXT("Turn out of a shaded drive"), Dribble(FPlanRead(M, 0), Plan, {}, {}));
        TestEqual(TEXT("Preview preserves fumble stream"), M.HandleRolls.GetCurrentSeed(), Seed);
        FMatch Actual = M;
        Actual.Act(0, Plan.Edge, 1 / M.T.Verification.SimulationHz);
        const auto &Runner = Actual.A[0];
        TestTrue(TEXT("Ordinary command starts Spin"), Runner.MoveClip.ToString().StartsWith(TEXT("OB_Spin_")));
        TestTrue(TEXT("Exit on the opposite hip"), Runner.Stride.Y * Side < 0);
        FIntent Other;
        M.A[3].P = P.P + Runner.Stride * M.T.Gap;
        M.A[3].Plant = M.A[3].Stance = 0;
        TestTrue(TEXT("Decline a turn into help"), !Dribble(FPlanRead(M, 0), Other, {}, {}) ||
                 (Other.Edge.Flick | Runner.Stride) <= 0);
        M.A[3].P = P.P + V2(-4, 0);
        Guard.P = P.P + V2(1.1, 0);
        TestFalse(TEXT("No side to exploit"), Dribble(FPlanRead(M, 0), Other, {}, {}));
        Guard.P = P.P + V2(1.1, Side * .85);
        M.Clock = M.MoveTiming(Runner.MoveClip).BreakResolveS;
        TestFalse(TEXT("Reserve time for a shot"), Dribble(FPlanRead(M, 0), Other, {}, {}));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDribbleReadTest, "T3.Policy.DribbleRead",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDribbleReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    M.Live = 3;
    M.Clock = 8;
    auto &P = M.A[0];
    auto &Q = M.A[2];
    P.P = M.Rim(0) - V2(6, 0);
    P.Face = {1, 0};
    P.Mark = 2;
    P.Exposed = P.Shield = 0;
    M.Data[0].Handle = 90;
    Q.Face = {-1, 0};
    Q.P = P.P + V2(1.4, 0);
    Q.Plant = M.T.PlantTime;
    M.A[3].P = P.P + V2(-3, 4);
    auto Read = [&](FIntent &N) { return Dribble(FPlanRead(M, 0), N, {}, {}); };
    const int Seed = M.Rand.GetCurrentSeed();
    FIntent N;
    TestTrue(TEXT("Set mark earns a change of direction"), Read(N));
    {
        FMatch Break = M;
        Break.Data[0].Range = 99;
        Break.Data[0].Power = Break.Data[0].Finish = 40;
        auto &Runner = Break.A[0];
        Runner.P = Break.Rim(0) - V2(Break.T.DunkRadius, 0);
        Runner.Fuel = Break.T.DunkCost;
        Break.A[2].P = Break.A[3].P = Runner.P - V2(5, 0);
        FCommands Go;
        Go.Move = {1, 0};
        Go.Shoot = Go.Turbo = true;
        const auto Dunk = FPlanRead(Break, 0).Look(Go);
        TestTrue(TEXT("Shooter can take the open power finish"), Dunk.Utility > 0 && !Dunk.Risk);
        Runner.Fuel = 0;
        TestTrue(TEXT("No power finish without fuel"), Break.Choose(0, Go) != EFinish::Power);
        Runner.P = Break.Rim(0) - V2(Break.T.Arc + Break.T.Decision.ArrivalM, 0);
        Go.Turbo = false;
        Go.Move = {};
        const auto Three = FPlanRead(Break, 0).Look(Go);
        Break.Data[0].Range = 40;
        TestTrue(TEXT("Better Range increases open three value"), Three.Utility > FPlanRead(Break, 0).Look(Go).Utility);
    }
    {
        FIntent Low;
        const float EliteLoss = M.HandleLossPct(0);
        M.Data[0].Handle = M.T.Drive.MoveMinHandle - 1;
        TestTrue(TEXT("Gameplay charges more for weak Handle"), M.HandleLossPct(0) > EliteLoss);
        TestFalse(TEXT("No weak handle move against single coverage"), Read(Low));
        FMatch Trap = M;
        Trap.A[1].Lock = M.Clock;
        Trap.A[3].P = P.P + V2(1.6, 1.6);
        FLane Retreat;
        Retreat.Index = 0;
        Retreat.Target = P.P - P.Face;
        TestTrue(TEXT("Weak handle can escape a double without an outlet"),
                 Dribble(FPlanRead(Trap, 0), Low, {}, Retreat));
        M.Data[0].Handle = 90;
        FMatch Chain = M;
        Chain.Passives = true;
        Chain.Data[0].Id = "ji_yeon_park";
        Chain.Data[0].ReplacesMove = "Crossover:Spin";
        Chain.StartCross(0, N.Edge.Flick, false);
        auto &H = Chain.A[0];
        const auto &Move = Chain.MoveTiming(H.MoveClip);
        H.CrossAge = Move.ChainCancelStartS;
        FIntent Link;
        Link.Crosses = 1;
        TestTrue(TEXT("Pressure inside cancel window"), Dribble(FPlanRead(Chain, 0), Link, {}, {}));
        TestTrue(TEXT("Gameplay accepts chain"), Chain.TryChain(0, Link.Edge));
        TestFalse(TEXT("No poke during chain"), Chain.CanPoke(2, H.P, 0, true));
        H.CrossAge = Move.ChainCancelEndS + 1 / M.T.Verification.SimulationHz;
        TestFalse(TEXT("Window closed"), Dribble(FPlanRead(Chain, 0), Link, {}, {}));
    }
    TestTrue(TEXT("Clear planted defender"), FMath::Abs(N.Edge.Flick.Y) >= M.T.Drive.MoveSideMin);
    M.A[3].P = P.P + Unit(N.Edge.Flick) * M.T.Gap;
    FIntent Opposite;
    TestTrue(TEXT("Avoid help on the preferred side"),
             !Read(Opposite) || (Opposite.Edge.Flick.Y * N.Edge.Flick.Y < 0));
    M.A[3].P = P.P + V2(-3, 4);
    const auto Defender = M.Data[2];
    M.Data[2].Id = "mina_takahashi";
    // End the lunge facing the ball. A lunge through its centre can
    // legally miss the cone even with no lateral separation.
    M.Data[2].SignatureValue = Gap(P.P, Q.P) - M.T.Body;
    FMatch Reach = M;
    Reach.A[2].P += Unit(P.P - Q.P) * M.Data[2].SignatureValue;
    TestTrue(TEXT("Rush has a legal contact"), Reach.CanPoke(2, P.P, M.T.RushWarn + M.T.RushTime, true));
    M.Data[2].SignatureCost = 0;
    Q.Used = M.Id - 1;
    {
        // DRIBBLE_FEEL rule 3: after the switch a flank reach must be
        // on the ball side. A legal rush at rest need not beat both exits.
        FIntent Escape;
        TestTrue(TEXT("Switch away from a live Needle Rush"), Read(Escape));
        Reach.StartCross(0, Escape.Edge.Flick, false, true, Escape.Edge.Spin);
        auto &Carrier = Reach.A[0];
        const auto &Timing = Reach.MoveTiming(Carrier.MoveClip);
        const float Contact = FMath::Min3(M.T.RushWarn + M.T.RushTime, Timing.DurationS, Timing.BreakResolveS);
        const float Early = FMath::Max(0.f, Contact - M.T.Decision.PerceptionS);
        const V2 At = P.P + Reach.HandleDelta(Carrier, 0, Early);
        TestFalse(TEXT("Rush misses the protected hand"), Reach.CanPoke(2, At, Early, true));
        Carrier.Left = !Carrier.Left;
        TestTrue(TEXT("Same rush reaches the exposed hand"), Reach.CanPoke(2, At, Early, true));

        // Close the protected exit. The exposed route is viable only without Rush.
        const V2 HelpStart = M.A[3].P;
        M.A[3].P = P.P + Unit(Escape.Edge.Flick) * M.T.Gap;
        FIntent Exposed;
        Q.Used = M.Id;
        TestTrue(TEXT("Open opposite exit with Rush spent"), Read(Exposed));
        Q.Used = M.Id - 1;
        FIntent Threatened;
        TestFalse(TEXT("Respect a live Needle Rush on the exposed side"), Read(Threatened));
        M.A[3].P = HelpStart;
    }
    M.Data[2] = Defender;
    TestEqual(TEXT("No preview draws"), M.Rand.GetCurrentSeed(), Seed);
    M.Data[0].Handle = M.T.Drive.ChainHandle - 1;
    TestFalse(TEXT("No novice repeat"), Read(N));
    M.Data[0].Handle = 90;
    P.LastCross = M.Live;
    TestFalse(TEXT("Honor cooldown"), Read(N));
    P.LastCross = M.Live - M.T.CooldownS;
    TestFalse(TEXT("No wide repeat in poke range"), Read(N));
    P.LastCross = M.Live - M.T.ResetGapS - M.T.CooldownS;
    M.Clock = M.MoveTiming(NextCross(M, 0)).BreakResolveS + M.T.BonusStepS;
    TestFalse(TEXT("Reserve a release"), Read(N));
    M.Clock = 8;
    FLook Open;
    Open.Utility = 2;
    TestFalse(TEXT("Take an open shot"), Dribble(FPlanRead(M, 0), N, Open, {}));
    Q.P = P.P - V2(2, 0);
    TestFalse(TEXT("No flair in the open lane"), Read(N));
    M.A[3].P = P.P + V2(1.4, 0);
    M.A[3].Plant = M.T.PlantTime;
    FIntent Switch;
    TestTrue(TEXT("Attack the switch before marks update"), Read(Switch));
    M.A[3].P = P.P + V2(-3, 4);
    M.A[3].Plant = 0;
    Q.P = P.P + V2(1.4, 0);
    Q.Plant = 0;
    Q.Velocity = {2, 0};
    P.Velocity = {4, 0};
    N = {};
    TestTrue(TEXT("Brake against retreat"), Read(N));
    FMatch Trial = M;
    Trial.Act(0, N.Edge, 1 / M.T.Verification.SimulationHz);
    TestEqual(TEXT("Forecast matches accepted clip"), NextCross(M, 0), Trial.A[0].MoveClip);
    auto Forecast = Trial.A[0];
    const float Tick = 1 / M.T.Verification.SimulationHz;
    const auto &Timing = M.MoveTiming(Forecast.MoveClip);
    for (float At = 0; At < Timing.FirstExposureSStart; At += Tick)
    {
        Project(Trial, 0, Forecast, Tick);
        Trial.CrossMove(0, Tick);
        TestTrue(TEXT("Setup bounce follows authored travel"), Forecast.P.Equals(Trial.A[0].P, UE_KINDA_SMALL_NUMBER));
    }
    TestTrue(TEXT("Gameplay selects hesitation"),
             OffenseView::Cross(Trial, 0, NAME_None).ToString().StartsWith(TEXT("OB_Hesitation")));
    P.P = M.Rim(0) - V2(2, 0);
    Q.P = P.P - V2(3, 0);
    Q.Velocity = {};
    M.A[3].P = P.P + V2(.7, 1.2);
    M.A[3].Face = {1, 0};
    // The helper is recovering on the outside hip and has spent Roofline.
    M.A[3].Used = M.Id;
    M.A[3].Lock = M.MoveTiming("OB_Euro_Step").LayTime + M.T.Shot.FinishHoldS + M.T.Land;
    Q.Lock = M.A[3].Lock;
    M.Data[0].Finish = 100;
    M.Clock = M.A[3].Lock + M.T.Shot.LastReleaseBufferS;
    N = {};
    TestTrue(TEXT("Gather outside the helper"), Read(N) && N.Edge.Shoot);
    TestTrue(TEXT("Euro finish"), OffenseView::Pick(M, 0, "Layup_L", NAME_None) == "OB_Euro_Step");
    auto Runner = P;
    Runner.Lay = UE_SMALL_NUMBER;
    Runner.MoveClip = "OB_Euro_Step";
    Runner.Lean = {1, 0};
    Runner.TravelM = M.T.LayTravel;
    const auto &Euro = M.MoveTiming(Runner.MoveClip);
    Project(M, 0, Runner, Tick);
    TestTrue(TEXT("One gather tick"), FMath::IsNearlyEqual(Runner.Lay, Tick, UE_KINDA_SMALL_NUMBER));
    TestTrue(TEXT("Euro follows the lateral root"), Runner.P.Equals(P.P + Euro.Travel(Tick) * Runner.TravelM, UE_KINDA_SMALL_NUMBER));
    M.A[3].P = P.P + V2(1, 0);
    N = {};
    Read(N);
    TestFalse(TEXT("No direct finish through help"), N.Edge.Shoot);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimateTimingTest, "T3.Policy.UltimateTiming",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChargedCatchTest, "T3.Policy.ChargedCatch",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FChargedCatchTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119);
    M.Gain(2);
    M.Live = M.Clock = M.Time = 8;
    M.ControlAt = 0;
    auto &H = M.A[2];
    H.P = M.Rim(1) + V2(M.T.Arc, 0);
    H.Caught = M.Data[2].UltimateCatchS - M.T.Decision.ReleaseMarginS;
    H.Meter = M.Data[2].UltimateCost;
    M.A[0].P = H.P + V2(4, 3);
    auto &Guard = M.A[1];
    Guard.P = H.P + V2(0, M.Data[1].UltimateRadiusM - M.T.Decision.ArrivalM);
    Guard.Face = Unit(H.P - Guard.P);
    // Isolate the charged counter from an ordinary close-and-poke.
    M.TeamReach[0] = M.Data[2].UltimatePokeEndS;
    TestTrue(TEXT("Use a fresh catch immediately"), FPlanRead(M, 2).Ultimate());
    Guard.Meter = M.Data[1].UltimateCost;
    TestFalse(TEXT("No guaranteed counter even late in a touch"), FPlanRead(M, 2).Ultimate());
    Guard.P = H.P + V2(4, -3);
    TestFalse(TEXT("A charged stopper can return during the tell"), FPlanRead(M, 2).Ultimate());
    Guard.P = M.Rim(0);
    TestTrue(TEXT("Fire when the stopper cannot return in time"), FPlanRead(M, 2).Ultimate());
    H.Caught += M.T.Decision.PerceptionS;
    TestFalse(TEXT("Do not force an expired catch"), FPlanRead(M, 2).Ultimate());
    M.Gain(3);
    M.A[3].P = M.Rim(1) + V2(M.T.Arc, 0);
    H.P = M.Rim(1) + V2(2, 0);
    Guard.P = M.A[0].P = M.Rim(0);
    TestTrue(TEXT("Set up the charged catch before the pass"), M.Setup(2, M));
    TestTrue(TEXT("Move to the outside edge of the scoring arc"),
             M.Plans[2].Urgent && Gap(M.Plans[2].Target, M.Rim(1)) >= M.Data[2].UltimateArcM);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPumpReadTest, "T3.Policy.PumpRead",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPumpReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    auto &B = M.T.Defense;
    TestTrue(TEXT("Tap precedes gather"), B.FakeHoldS > 0 && B.FakeHoldS < M.T.ReadTime);
    TestEqual(TEXT("Guard floor"), BiteChance(B, 100, 0), B.BiteMin);
    TestEqual(TEXT("Threat cap"), BiteChance(B, 0, 100), B.BiteMax);
    TestTrue(TEXT("Range threat"), BiteChance(B, 80, 80) > BiteChance(B, 80, 79));
    TestTrue(TEXT("Guard discipline"), BiteChance(B, 80, 79) < BiteChance(B, 50, 79));
    FBiteSampler First, Second;
    int Bites = 0;
    for (int K = 0; K < 100; ++K)
    {
        const bool Bite = First.Draw(119, B.BiteChance);
        TestEqual(TEXT("Repeatable bite sequence"), Second.Draw(119, B.BiteChance), Bite);
        Bites += Bite;
    }
    TestTrue(TEXT("No extended droughts"), FMath::Abs(Bites - 100 * B.BiteChance) <= 1);
    const int Before = M.Rand.GetCurrentSeed();
    M.A[0].P = {};
    M.A[2].P = {1, 0};
    M.A[2].Face = {-1, 0};
    M.A[3].P = {5, 5};
    TestEqual(TEXT("Contested"), PumpMark(M), 2);
    M.A[2].Air = .1f;
    TestEqual(TEXT("Airborne cannot jump again"), PumpMark(M), -1);
    M.A[2].Air = 0;
    M.A[2].P = {4, 0};
    TestEqual(TEXT("Open"), PumpMark(M), -1);
    M.A[2].P = {2, 0};
    M.A[2].Velocity = {-4, 0};
    TestEqual(TEXT("Closeout"), PumpMark(M), 2);
    FMatch Replay = M;
    int Yes = 0;
    for (int Tick = 0; Tick < 120; ++Tick)
    {
        M.Live = Replay.Live = Tick / M.T.Verification.SimulationHz;
        const bool Pick = PumpRoll(M, 0, B.FakeChance);
        TestEqual(TEXT("Seeded replay"), PumpRoll(Replay, 0, B.FakeChance), Pick);
        Yes += Pick;
    }
    TestTrue(TEXT("Both decisions occur"), Yes > 0 && Yes < 120);
    TestEqual(TEXT("Gameplay stream untouched"), M.Rand.GetCurrentSeed(), Before);

    M.A[0].P = M.Rim(0) - V2(5, 0);
    M.A[2].P = M.A[0].P + V2(1, 0);
    M.Clock = M.Time = 8;
    TestEqual(TEXT("Eligible jumper"), PumpTarget(M), 2);
    M.Clock = 2;
    TestEqual(TEXT("Shot clock"), PumpTarget(M), -1);
    M.Clock = 8;
    M.Time = 2;
    TestEqual(TEXT("Game clock"), PumpTarget(M), -1);
    M.Time = 8;
    M.A[0].P = {};

    // Feed a real tap from a human seat, then test both delayed response branches.
    M.Selected = 0;
    M.A[2].P = {1, 0};
    M.A[2].Velocity = {};
    const float Dt = 1 / M.T.Verification.SimulationHz;
    FCommands Tap;
    Tap.Shoot = true;
    M.HandleShot(0, Tap, Dt);
    Tap = {};
    Tap.Release = true;
    M.HandleShot(0, Tap, Dt);
    TestTrue(TEXT("Human tap produces visible fake"), M.A[0].Pose == "PumpFake");
    for (int Bite : {0, 1})
    {
        FMatch Trial = M;
        Trial.T.Defense.BiteMin = Trial.T.Defense.BiteMax = float(Bite);
        Trial.Decide(2, Trial, Dt);
        const auto Input = Trial.Steer(2, Dt);
        TestEqual(TEXT("Jump only on a bite"), Input.Jump, bool(Bite));
        if (Bite)
        {
            const float BeforeJump = Trial.A[2].Fuel;
            Trial.Act(2, Input, Dt);
            TestTrue(TEXT("Normal airborne defender"), Trial.A[2].NormalJump && Trial.A[2].Air > 0);
            TestEqual(TEXT("Bite pays normal block cost"), Trial.A[2].Fuel, BeforeJump - Trial.Legs.TurboCost);
            TestFalse(TEXT("First jump is fresh"), Tired(Trial, 2));
            Trial.Live += Trial.T.Jump + Trial.T.Land;
            Trial.A[2].Blocks.Jump(Trial.Live, Trial.Legs);
            TestTrue(TEXT("Repeat jump opens a drive"), Tired(Trial, 2));
            Trial.Live += Trial.Legs.IntervalS + Dt;
            TestFalse(TEXT("Recovered legs"), Tired(Trial, 2));
            Trial.A[2].Fuel = 0;
            TestTrue(TEXT("No fuel still favors the drive"), Tired(Trial, 2));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPerceptionTest, "T3.Policy.Perception",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPerceptionTest::RunTest(const FString &)
{
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    const float Dt = 1 / M.T.Verification.SimulationHz;
    const int32 Before = M.Rand.GetCurrentSeed();
    for (M.Live = 0; M.Live < M.T.Decision.PerceptionS - UE_SMALL_NUMBER; M.Live += Dt)
    {
        M.ObserveCourt(Dt);
        TestEqual(TEXT("Wait for the delayed snapshot"), M.Audit.Coverage, 0);
    }
    M.ObserveCourt(Dt);
    TestEqual(TEXT("All CPU controls share the delay"), M.Audit.Coverage, 15);
    TestEqual(TEXT("Scouting consumes no game draws"), M.Rand.GetCurrentSeed(), Before);
    M.Selected = 0;
    M.Plans[0].Edge.Pass = true;
    TestFalse(TEXT("Selection discards the bot's pass"), M.Steer(0, Dt).Pass);
    M.A[1].Velocity = V2(M.Speed(1), 0);
    auto Brake = HoopsAI::Receive(M, 1, M.A[1], M.A[1].P - V2(.1, 0), Dt, Dt);
    TestTrue(TEXT("Brake after crossing the lead point"), Brake.Move.IsNearlyZero());
    auto Run = HoopsAI::Receive(M, 1, M.A[1], M.A[1].P + V2(1, 0), Dt, Dt);
    TestTrue(TEXT("Chase the pass without exceeding full stick"), Run.Move.X > 0 && Run.Move.Size() <= 1.);
    TestEqual(TEXT("Six-second gate"), HoopsAI::Gate(M, 6), 1.4f);
    TestEqual(TEXT("Four-second interpolation"), HoopsAI::Gate(M, 4), 1.2f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContinuousPlayTest, "T3.Policy.ContinuousPlay",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FContinuousPlayTest::RunTest(const FString &)
{
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    M.Live = 1;
    M.A[0].P = M.Rim(0) - V2(7, 0);
    M.A[0].Meter = 107;
    TestTrue(TEXT("Spend with overflow"), M.Commit(0, V2(1, 0)));
    TestEqual(TEXT("Keep change"), M.A[0].Meter, 7);
    M.ReleaseUltimate();
    M.Ball = M.Rim(0);
    M.Z = M.T.RimHeight;
    M.A[0].P = M.Ball;
    V2 Start[4];
    for (int I = 0; I < 4; ++I)
        Start[I] = M.A[I].P;
    M.Basket();
    TestEqual(TEXT("Immediate charge on the make and change of sides"), M.A[0].Meter,
              7 + M.T.MakeAward + M.T.Shared);
    for (int I = 0; I < 4; ++I)
        TestTrue(TEXT("No warp on a make"), M.A[I].P == Start[I]);
    bool Bounce = false;
    const float Dt = 1 / M.T.Verification.SimulationHz;
    for (int F = 0; F < 600 && M.Phase == EPlay::Inbound; ++F)
    {
        float Fuel[4];
        double Speed[4];
        for (int I = 0; I < 4; ++I)
        {
            Fuel[I] = M.A[I].Fuel;
            Speed[I] = M.A[I].Velocity.Size();
        }
        M.Step(Dt, {});
        Bounce |= M.FallSpeed > 0;
        for (int I = 0; I < 4; ++I)
        {
            const auto &P = M.A[I];
            if (P.Sprinting)
                TestTrue(TEXT("Only a paid defensive sprint can exceed jog pace"),
                    M.TeamOf(I) != M.Team && (P.Hot || P.Fuel < Fuel[I]));
            TestTrue(TEXT("Inbound movement respects the athlete's current cap"),
                     V2::Distance(P.P, Start[I]) <= FMath::Max(Speed[I], M.Speed(I, P.Sprinting)) * Dt + .0001);
            Start[I] = M.A[I].P;
        }
    }
    TestTrue(TEXT("Ball rebounds before pickup"), Bounce);
    TestTrue(TEXT("Inbound completed"), M.Phase == EPlay::Carry && M.Team == 1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReboundTest, "T3.Policy.RecoveredBlocks",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FReboundTest::RunTest(const FString &)
{
    for (EPlay Attempt : {EPlay::Shot, EPlay::Dunk, EPlay::Pass})
    {
        FMatch M;
        M.Start(-1, 119);
        M.Gain(0);
        M.Phase = Attempt;
        const int Before = M.A[2].Meter;
        M.Loose(2, false);
        M.Gain(2);
        TestEqual(TEXT("Boards only on missed field goals"), M.A[2].Meter - Before,
                  M.T.Shared + (Attempt == EPlay::Pass ? 0 : M.T.BoardAward));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAbilityReads, "T3.Policy.AbilityReads",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAbilityReads::RunTest(const FString &)
{
    // Exercise the real delayed-decision entry point on already perceived
    // windows. No awards, simulation draws or changes to roster defaults.
    const FName Rosters[][4] = {
        {"val_kovacs", "mina_takahashi", "camille_laurent", "amara_okafor"},
        {"dani_reyes", "ji_yeon_park", "soraia_vance", "freya_lindqvist"},
        {"sina_taufa", "ishani_menon", "luana_ferraz", "tala_dizon"},
        {"defne_aksoy", "nadege_pierre_louis", "saran_batbayar", "nour_el_sayed"}};
    for (auto &Roster : Rosters)
    {
        FMatch Base;
        Base.Start(-1, 119, Roster);
        for (int I = 0; I < 4; ++I)
        {
            FMatch M = Base;
            const auto &D = M.Data[I];
            const auto &K = D.UltimatePrimary;
            const int Owner = D.UltimatePoints ? I : I ^ 2;
            M.Gain(Owner);
            M.Live = 5;
            M.ControlAt = M.Takeaway = 4;
            M.Clock = 10;
            V2 Hoop = M.Rim(M.Team), Axis(FMath::Sign(Hoop.X), 0);
            for (int J = 0; J < 4; ++J)
            {
                M.A[J].Cancel();
                M.A[J].P = Hoop - Axis * 2. + V2(0, J % 2 ? 3. : -3.);
                M.A[J].Velocity = {};
                M.A[J].Meter = 0;
                M.A[J].Mark = J ^ 2;
            }
            auto &P = M.A[I];
            P.Meter = D.UltimateCost;
            auto &H = M.A[Owner];
            H.Caught = .3f;
            H.P = Hoop - Axis * 4.;
            if (D.UltimatePoints)
            {
                // Isolate legal trigger geometry. TellClose covers an available poke.
                M.TeamReach[1 - M.Team] = D.UltimatePokeEndS;
                if (K == "PivotSpinDunk") H.P=Hoop-Axis*D.UltimateTiming.StartDistanceM;
                if (K == "UpAndUnder") M.A[I ^ 2].P = H.P + Axis * 2.;
                if (K == "PartnerMonsterDunk")
                    H.P = Hoop - Axis * 8. + V2(0, 4);
                if (K == "BlindGlassLob")
                    H.P = Hoop - Axis * 10.;
                if (K == "ShammgodDunk") H.P=Hoop-Axis*8.;
                if (K == "DoubleSpinFade") H.P=Hoop-Axis*3.;
                if (K == "DoubleSpinFade" || K == "ShammgodDunk") M.A[I ^ 2].P=H.P+Axis*2.;
                if (K == "SplitLaser")
                {
                    H.P = -Axis * 5.;
                    H.Velocity = Axis * 3.;
                }
                if (K != "BlindGlassLob" && K != "SplitLaser")
                    M.A[I ^ 1].P = H.P - Axis * 2.;
                else
                    M.A[I ^ 2].P = M.A[I ^ 1].P + Axis;
            }
            else
            {
                H.Committed = true;
                H.Finish = EFinish::Lay;
                if (K == "RimCatch") H.P = Hoop - Axis * 2.5;
                P.P = H.P + Axis * 2.;
                P.Plant = M.T.PlantTime;
                if (K == "BlackoutPin")
                {
                    H.P -= Axis;
                    H.Finish = EFinish::Jumper;
                }
                if (K == "ChasePin")
                    P.P = H.P - Axis;
                if (K == "CageStrip")
                {
                    H.Committed = false;
                    P.Pinch = D.UltimateArmS;
                    M.A[I ^ 1].Pinch = D.UltimateArmS;
                    M.A[I ^ 1].P = H.P + V2(0, 1);
                    M.A[I ^ 1].Face = V2(0, -1);
                }
                if (K == "LaneCutOutlet")
                {
                    M.Phase = EPlay::Pass;
                    M.Origin = M.Ball = H.P - Axis * 5.;
                    M.Goal = Hoop;
                }
                P.Face = HoopsAI::Unit(H.P - P.P);
            }
            TestTrue(D.Id.ToString() + TEXT(" legal setup"), M.CanUltimate(I, Axis));
            TestTrue(D.Id.ToString() + TEXT(" takes window"), M.Bot(I, .05f).Ultimate);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTellDefense, "T3.Policy.TellDefense",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTellDefense::RunTest(const FString &)
{
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    M.Live = 1;
    M.A[0].P = M.Rim(0) - V2(8, 0);
    M.A[0].Meter = M.Data[0].UltimateCost;
    TestTrue(TEXT("Valid tell"), M.Commit(0, V2(1, 0)));
    M.A[0].Shield = 0;
    M.A[3].P = M.Origin + V2(1, 0);
    M.A[3].Face = V2(-1, 0);
    M.A[3].Mark = 1;
    M.Elapsed = M.T.TellStart - M.T.Poke - .03f;
    TestFalse(TEXT("Wait until contact can strip"), M.Bot(3, .05f).Reach);
    M.Elapsed += .05f;
    TestTrue(TEXT("Help defender attacks a visible tell"), M.Bot(3, .05f).Reach);
    M.Elapsed = M.T.TellEnd - M.T.Poke + .03f;
    TestFalse(TEXT("Do not reach late"), M.Bot(3, .05f).Reach);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClosingLooks, "T3.Policy.ClosingLooks",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClosingLooks::RunTest(const FString &)
{
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    M.Live = 52;
    M.Clock = 10;
    M.Time = 8;
    M.Score[0] = 1;
    M.A[0].P = M.Rim(0) - V2(1, 0);
    M.A[1].P = V2(1, 5);
    M.A[2].P = V2(-6, 2);
    M.A[3].P = V2(-6, -2);
    auto Finish = M.Bot(0, .05f);
    TestTrue(TEXT("Protect takes an uncontested finish"), Finish.Special || Finish.Shoot);

    M.Gain(2);
    auto &P = M.A[2];
    P.P = M.Rim(1) + V2(6.2, 0);
    P.Face = V2(-1, 0);
    P.Caught = .25f;
    M.A[3].P = V2(1, -4);
    auto Step = HoopsAI::FPlanRead(M, 2).BestShot(true);
    TestTrue(TEXT("An open arc catch sets up Left Margin"), Step.Utility > 0);
    P.P += V2(.56, .56);
    P.ReadTimer = M.Data[2].SignatureValue;
    FCommands Jumper;
    Jumper.Shoot = true;
    auto Look = HoopsAI::FPlanRead(M, 2).Look(Jumper);
    TestEqual(TEXT("Read jumper targets the quick release"), Look.Hold, M.LeftMarginTarget());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparedStop, "T3.Policy.PreparedStop",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPreparedStop::RunTest(const FString &)
{
    const FName Roster[] = {"dani_reyes", "ji_yeon_park", "soraia_vance", "freya_lindqvist"};
    FMatch M;
    M.Start(-1, 119, Roster);
    M.Gain(0);
    M.Live = 5;
    auto &P = M.A[3];
    P.Cancel();
    P.Meter = 80;
    P.P = M.Rim(0) - V2(M.Data[3].UltimateRadiusM + 1, 0);
    M.A[0].P = M.Rim(0) - V2(4, 0);
    TestTrue(TEXT("Recover before full charge"), M.Setup(3, M) && M.Plans[3].Urgent);
    TestFalse(TEXT("No premature stop"), M.Plans[3].Edge.Ultimate);
    P.P = M.Rim(0) - V2(2, 0);
    P.Meter = M.Data[3].UltimateCost;
    P.Face = V2(-1, 0);
    TestTrue(TEXT("Plant before commitment"), M.Bot(3, .05f).Stance);
    P.Plant = M.T.PlantTime;
    M.Phase = EPlay::Dunk;
    M.Origin = M.A[0].P;
    const auto Waiting = M.Steer(3, 1.f / 60);
    TestTrue(TEXT("Hold feet until next read"), Waiting.Stance && !Waiting.Ultimate);
    TestTrue(TEXT("Counter perceived takeoff"), M.Bot(3, .05f).Ultimate);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOutletAfterSwat, "T3.Policy.OutletAfterSwat",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutletAfterSwat::RunTest(const FString &)
{
    FMatch M;
    M.Start(-1, 97);
    M.Gain(0);
    M.Live = 4;
    M.Clock = 6;
    M.A[0].P = M.Rim(0) - V2(2, 0);
    M.A[1].P = M.Rim(0) - V2(3, 1);
    M.A[2].P = M.Rim(0) - V2(1, 0);
    M.A[3].P = M.Rim(0) - V2(2, 2);
    for (int I = 0; I < 4; ++I)
    {
        M.A[I].Mark = I ^ 2;
        M.A[I].Cancel();
    }
    auto &Plan = M.Plans[0];
    Plan.Id = M.Id;
    Plan.Owner = M.Owner;
    Plan.Phase = M.Phase;
    Plan.Selected = M.Selected;
    Plan.BestRange = 2;
    Plan.ProgressAt = 1;
    Plan.Escapes = 2;
    M.Bot(0, .05f);
    TestEqual(TEXT("No third retreat"), Plan.Escapes, 2);
    M.Bot(1, .05f);
    TestTrue(TEXT("Second escape requests outlet"), M.A[1].Route == ERoute::Flash);
    Plan.Escapes = 0;
    M.BlockedAttempt = true;
    M.A[1].Route = ERoute::Space;
    M.Bot(1, .05f);
    TestTrue(TEXT("Swat requests opposite cut"), M.A[1].Route == ERoute::Flash);
    TestTrue(TEXT("Respect handler spacing"),
             HoopsAI::Gap(M.Plans[1].Target, M.A[0].P) >= M.T.Partner.LaneClearM);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVerticalContest, "T3.Policy.VerticalContest",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVerticalContest::RunTest(const FString &)
{
    FMatch M;
    M.Start(-1, 119);
    M.Gain(0);
    M.Live = 3;
    for (int I = 0; I < 4; ++I)
    {
        M.A[I].Mark = I ^ 2;
        M.A[I].Cancel();
        M.A[I].Used = M.Id;
    }
    auto &H = M.A[0];
    H.P = M.Rim(0) - V2(5, 0);
    H.Finish = EFinish::Jumper;
    H.Hold = M.T.ReadTime;
    H.Committed = true;
    M.A[2].P = H.P + V2(1.25, 0);
    M.A[2].Face = V2(-1, 0);
    auto Contest = M.Bot(2, .05f);
    TestTrue(TEXT("Challenge jumper with a high hand"), Contest.Palm && !Contest.Jump);
    M.Phase = EPlay::Shot;
    M.Contested = true;
    M.Audit.FieldGoal(M, false);
    M.BlockedAttempt = true;
    M.Audit.FieldGoal(M, false);
    TestEqual(TEXT("A swat is separate from a miss"), M.Audit.ContestedMisses, 1);
    TestEqual(TEXT("Track blocked contested shots"), M.Audit.ContestedBlocks, 1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBravadoRead, "T3.Policy.Bravado",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBravadoRead::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(0, 119);
    M.Gain(0);
    M.Live = 4;
    auto &H = M.A[0];
    auto &D = M.A[2];
    H.P = M.Rim(0) - V2(3, 0);
    D.P = M.Rim(0);
    D.Face = V2(-1, 0);
    D.Used = M.Id;
    D.Fuel = 40;
    M.A[3].P = V2(0, 5);
    H.Fuel = D.Fuel + M.T.DunkCost;
    TestEqual(TEXT("Payment erases the edge"), RimReserve(M, 0), 0.f);
    H.Fuel += 15;
    TestTrue(TEXT("Bank cost and margin"), RimReserve(M, 0) >= D.Fuel + M.T.DunkCost);
    H.Fuel -= M.T.DunkCost;
    M.Launch(0, false);
    M.Data[2].Steal = 85;
    M.T.Defense.BravadoChallengeRate = 0;
    float At = 0;
    V2 Move;
    const int Before = M.Rand.GetCurrentSeed();
    TestTrue(TEXT("Risk from displayed turbo"), PosterThreat(M, 2));
    TestFalse(TEXT("Zero rate stays down"), FPlanRead(M, 2).Block(2, false, At, Move));
    M.T.Defense.BravadoChallengeRate = 1;
    TestTrue(TEXT("Challenge normal dunk"), FPlanRead(M, 2).Block(2, false, At, Move));
    TestFalse(TEXT("Offense prices qualifying contact"), FPlanRead(M, 0).Block(2, false, At, Move));
    TestEqual(TEXT("Forecast leaves gameplay RNG untouched"), M.Rand.GetCurrentSeed(), Before);
    M.Sky = true;
    TestFalse(TEXT("Exclude Skywire"), PosterThreat(M, 2));
    M.Sky = false;
    M.OopFinish = true;
    TestFalse(TEXT("Exclude alley-oop"), PosterThreat(M, 2));
    M.OopFinish = false;
    M.Ultimate = true;
    TestFalse(TEXT("Exclude scoring Ultimate"), PosterThreat(M, 2));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBravadoContact, "T3.Policy.BravadoContact",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBravadoContact::RunTest(const FString &)
{
    // Swap control at the same rim. The defending controller jumps on
    // a scripted frame. The CPU must schedule its own jump from perception.
    for (int HumanSide : {0, 1})
    {
        FMatch Trial;
        Trial.Start(HumanSide, 119);
        Trial.Gain(0);
        Trial.Live = 4;
        Trial.Clock = 8;
        Trial.Selected = HumanSide * 2;
        Trial.T.Defense.BravadoChallengeRate = 1;
        for (int I = 0; I < 4; ++I)
        {
            Trial.A[I].Cancel();
            Trial.A[I].Used = Trial.Id;
            Trial.A[I].Meter = 0;
            Trial.A[I].Velocity = {};
            Trial.A[I].P = V2(0, I < 2 ? 5. : -5.);
        }
        Trial.A[0].P = Trial.Rim(0) - V2(3, 0);
        Trial.A[0].Fuel = 80;
        Trial.A[2].P = Trial.Rim(0);
        Trial.A[2].Face = V2(-1, 0);
        Trial.A[2].Fuel = 20;
        Trial.Data[2].Steal = 85;
        Trial.Launch(0, false);
        for (int Frame = 0; Frame < 90 && Trial.Phase == EPlay::Dunk && !Trial.Posters; ++Frame)
        {
            FCommands Input;
            Input.Jump = HumanSide == 1 && Frame == 30;
            Trial.Step(1.f / 60, Input);
        }
        TestEqual(HumanSide == 0 ? TEXT("Player dunks on CPU") : TEXT("CPU dunks on player"),
                  Trial.Posters, 1);
    }
    return true;
}
#endif
