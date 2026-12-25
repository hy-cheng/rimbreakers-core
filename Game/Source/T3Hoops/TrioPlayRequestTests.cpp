#include "AIScreens.h"
#include "TrioPlay.h"
#include "DriveRead.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioRequestTest, "T3.Policy.Three.PlayRequests",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioRequestTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using EAction = FTrioMotion::EAction;
    FMatch M;
    M.Start(0, 119, nullptr, 180, false, FString(), 3);
    M.Gain(0);
    M.Live = 4;
    M.A[0].P = {4, 0};
    M.A[1].P = {4, 2};
    M.A[2].P = {6, -5};
    M.Data[2].Power = M.Data[2].Finish = 95;
    M.Data[2].Handle = M.Data[2].Range = 40;
    M.Data[1].Power = M.Data[1].Finish = 40;
    M.Data[1].Handle = M.Data[1].Range = 95;
    PlanTeam(M, M);
    TestEqual(TEXT("Rated big on the automatic action"), M.Audit.Trio.Roller, 2);
    M.A[0].Call=M.T.Partner.CallS;
    HoopsAI::CallPick(M);
    M.A[1].Route = ERoute::Backdoor;
    M.A[1].RouteTime = M.T.Partner.CutS;
    PlanTeam(M, M);
    Support(M, FPlanRead(M, 1), 1.f / M.T.Decision.Hz);
    Support(M, FPlanRead(M, 2), 1.f / M.T.Decision.Hz);
    TestTrue(TEXT("AI call pulls only the nearest available teammate out of a cut"),
        M.Audit.Trio.Roller == 1 && M.A[1].Route == ERoute::Approach && M.A[2].Route != ERoute::Approach);
    M.A[1].P = M.A[1].Destination;
    Support(M, FPlanRead(M, 1), 1.f / M.T.Decision.Hz);
    const int GuardSlot = M.A[0].Mark;
    M.A[GuardSlot].P = M.A[1].P + V2(0, M.T.Gap);
    M.A[GuardSlot].Face={0,1};
    auto &Requests = M.Audit.TrioMotion;
    Requests.Update(M);
    TestTrue(TEXT("Blind defender cannot pre-commit"),Requests.Slots[GuardSlot].Cue.Action==EAction::Screen);
    M.A[GuardSlot].Face={0,-1};
    Requests.Update(M);
    const auto &Set = Requests.Slots[1], &Nav = Requests.Slots[GuardSlot];
    TestTrue(TEXT("Shared screen request does not invent contact"),
        Set.Cue.Actor == 1 && Nav.Cue.Target == GuardSlot &&
        (Nav.Cue.Action == EAction::Over || Nav.Cue.Action == EAction::Under));
    const float Started = Set.Started;
    M.Live += .1f;
    Requests.Update(M);
    TestEqual(TEXT("A continuing pick does not restart"), Set.Started, Started);
    // This fixture verifies a paired bump, so force the close matchup after role selection.
    M.Data[GuardSlot].Steal=M.Data[GuardSlot].Power=M.Data[1].Power;
    M.A[1].RouteTime = M.T.Partner.ScreenHoldS;
    M.Sweep(GuardSlot, {0, -.05}, 1.f / 60, true);
    TestFalse(TEXT("Probing the same lane cannot play a bump"), M.ScreenHit || Nav.Cue.Action == EAction::Impact);
    TestTrue(TEXT("Real sweep confirms contact"), M.Sweep(GuardSlot, {0, -.05}, 1.f / 60) && M.ScreenHit);
    TestTrue(TEXT("Gameplay publishes impact on the real sweep"), Nav.Cue.Action == EAction::Impact);
    Requests.Update(M);
    TestTrue(TEXT("Both slots enter the impact together"),
        Set.Cue.Action == EAction::Impact && Nav.Cue.Action == EAction::Impact && Nav.Started == M.Live);
    M.A[1].Route = ERoute::Roll;
    Requests.Update(M);
    TestTrue(TEXT("Roll releases the defender"),
        Set.Route == ERoute::Roll && Set.Cue.Action == EAction::Route && Nav.Cue.Target < 0);
    M.Phase = EPlay::Shot;
    M.A[GuardSlot].Route = ERoute::Box;
    M.A[GuardSlot].Sealed = true;
    M.A[GuardSlot].Rival = 1;
    Requests.Update(M);
    TestTrue(TEXT("Confirmed seal shares one request"),
        Set.Cue.Action == EAction::Seal && Nav.Cue.Target == 1 && Nav.Started == Set.Started);
    M.A[GuardSlot].Sealed = false;
    Requests.Update(M);
    TestTrue(TEXT("Glass release drops both requests"), Set.Cue.Target < 0 && Nav.Cue.Target < 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioShoulderTest, "T3.Policy.Three.HelpShoulder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioShoulderTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), 3);
        const int H = M.First(Side) + 2;
        M.Gain(H);
        M.Live = 6;
        const V2 Hoop = M.Rim(Side), Axis = Unit(Hoop);
        M.A[H].P = Hoop - Axis * 3.;
        for (int J : M.Opponents(H))
            M.A[J].P = Hoop - Axis * 6. + V2(0, (J % 3 - 1) * 4.);
        PlanTeam(M, M);
        M.Live += .35f;
        PlanTeam(M, M);
        const int Helper = M.Audit.Trio.Helper;
        if (!TestTrue(TEXT("Lost hip draws a helper"), M.IsPlayer(Helper))) return false;
        Guard(M, FPlanRead(M, Helper), 1 / M.T.Decision.Hz);
        const auto &Plan = M.Plans[Helper];
        TestTrue(TEXT("Helper contests from a shoulder instead of planting on the drive line"),
                 Plan.Palm && LineGap(Plan.Target, M.A[H].P, Hoop) >= M.T.Gap);
        M.Live += M.T.Defense.HelpCooldownS + 1 / M.T.Decision.Hz;
        PlanTeam(M, M);
        TestEqual(TEXT("A stalled drive cannot keep swapping helpers"), M.Audit.Trio.Rotations, 1);
        M.A[H].P = Hoop - Axis * 8.;
        PlanTeam(M, M);
        M.A[H].P = Hoop - Axis * 3.;
        PlanTeam(M, M);
        M.Live += .35f;
        PlanTeam(M, M);
        TestEqual(TEXT("A new drive can draw a fresh helper"), M.Audit.Trio.Rotations, 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioRollerReadTest, "T3.Policy.Three.RollerForecast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioRollerReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Lineup[] = {"ishani_menon", "mina_takahashi", "sina_taufa",
                            "ji_yeon_park", "amara_okafor", "luana_ferraz"};
    M.Start(-1, 119, Lineup, 180, true, FString(), 3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live = 8;
    M.Clock = 10;
    for (int I : M.Players())
    {
        M.A[I].Cancel();
        M.A[I].Fuel = M.T.MaxTurbo;
        M.A[I].Velocity = V2::ZeroVector;
        M.A[I].P = M.Rim(1) + V2(1, (I % 3 - 1) * 4.);
    }
    M.A[0].P = M.Rim(0) - V2(4.8, 3);
    // The handler picked up the dribble. The on-ball defender has
    // committed her last funded jump to the jumper, not the roller.
    M.A[0].DeadDribble = true;
    M.A[3].P = M.A[0].P + V2(.70, .35);
    M.A[3].Face = Unit(M.A[0].P - M.A[3].P);
    M.A[3].Fuel = M.Legs.TurboCost;
    M.BeginJump(3, M.A[3].Face, 1.f/60, false);
    M.A[1].P = M.Rim(0) - V2(1, 6);
    M.A[2].P = M.Rim(0) - V2(4.2, 0);
    M.A[2].Velocity = V2(M.Speed(2,true), 0);
    M.A[2].Route = ERoute::Roll;
    PlanTeam(M, M);
    TestEqual(TEXT("Neutral RT+A and the AI read the same roll"), M.AlleyOopTarget(0), 2);
    TestEqual(TEXT("Ruby rolls from the third slot"), M.Audit.Trio.Roller, 2);
    const int Seed = M.DunkRolls.GetCurrentSeed();
    const float Forecast = M.AlleyOopForecast(0, 2);
    const FPlanRead Read(M, 0);
    auto Preview = M.Audit;
    const float LobValue = OopValue(Read, Preview, 2);
    UE_LOG(LogTemp, Display, TEXT("ROLLER_READ 3v3 forecast=%.3f lob=%.3f shot=%.3f"),
           Forecast, LobValue, Read.BestShot().Utility);
    TestTrue(TEXT("Clear roller meets the forecast floor"), Forecast >= .6f);
    Attack(M, FPlanRead(M, 0));
    const auto &Play = M.Plans[0].Edge;
    TestTrue(TEXT("Lock the lob on the roller, not the other outlet"),
             Play.Pass && Play.Lob && Play.PassTarget == 2);
    TestEqual(TEXT("Keep live dunk draws untouched"), M.DunkRolls.GetCurrentSeed(), Seed);
    M.A[5].P = V2(M.SolveAlleyOop(0, {}, 2).Catch);
    M.Live += 1;
    M.Plans[0] = {};
    Attack(M, FPlanRead(M, 0));
    TestFalse(TEXT("Third defender can take the apex away"), M.Plans[0].Edge.Lob);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioSwingTest, "T3.Policy.Three.Reversal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioSwingTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int First : {1, 2})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), 3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        PlanTeam(M, M);
        M.Phase = EPlay::Pass;
        PlanTeam(M, M);
        TestEqual(TEXT("A throw alone does not change the next read"), M.Audit.LastOutlet[0], -1);
        M.Gain(First);
        PlanTeam(M, M);
        TestEqual(TEXT("Remember the catch"), M.Audit.LastOutlet[0], First);
        M.Gain(3);
        M.Gain(0);
        M.Live = 8;
        M.Clock = 10;
        M.Data[2] = M.Data[1];
        for (int I : M.Players())
        {
            auto &P = M.A[I];
            P.Cancel();
            P.Velocity = V2::ZeroVector;
            P.Face = V2(1, 0);
            P.Fuel = M.T.MaxTurbo;
            P.P = M.Rim(1);
        }
        M.A[0].P = M.Rim(0) - V2(7, 0);
        M.A[1].P = M.Rim(0) - V2(5, 5);
        M.A[2].P = M.Rim(0) - V2(5, -5);
        PlanTeam(M, M);
        const FPlanRead Read(M, 0);
        const auto Swing = Read.Delivery();
        TestTrue(TEXT("Reverse a level read without inflating the price"),
                 Swing.Receiver == 3 - First && Swing.Value >= 0 && Swing.Value == Read.DeliveryTo(3 - First).Value);
        M.A[3].P = FMath::Lerp(M.A[0].P, M.A[3 - First].P, .5);
        M.A[3].Face = Unit(M.A[0].P - M.A[3].P);
        TestEqual(TEXT("A hand in the lane vetoes the reversal"), Read.Delivery().Receiver, First);

        // A rim protector prevents a breakaway, leaving a clean advance
        // before the half-court probe. Keep the same reversal preference.
        M.A[3].P = M.Rim(0);
        M.A[0].P = M.Rim(0) - V2(10, 0);
        for (int J : M.Players()) M.A[J].Prev = M.A[J].P;
        M.Transition = -1;
        M.Audit.Trio.Started = M.Live - M.T.Partner.SwingS;
        M.Clock = M.T.Possession - M.T.Partner.SwingS;
        // At the same early read, stay in motion when even the receiver
        // is still deep. Keep a guard at the rim to exclude a breakaway.
        FMatch BuildUp = M;
        for (int J : BuildUp.TeamPlayers(0))
        {
            auto &Player = BuildUp.A[J];
            Player.P -= V2(M.T.Partner.SpaceM, 0);
            Player.Prev = Player.P;
        }
        const FPlanRead Start(BuildUp, 0);
        const auto Deep = Start.Delivery();
        TestTrue(TEXT("Optional pass would still leave the receiver deep"), Deep.Open && !Deep.Mandatory &&
                 Deep.Value >= 0 && Gap(Deep.End, Start.Hoop) > M.T.Shot.OrdinaryThreeMaxM);
        Attack(BuildUp, Start);
        const auto &Plan = BuildUp.Plans[0];
        TestTrue(TEXT("Keep advancing while both outlets are deep"),
                 !Plan.Edge.Pass && Gap(Plan.Target, Start.Hoop) < Gap(Start.P.P, Start.Hoop));

        // The same unpressured, deep outlet is a useful second swing, but
        // a progress timeout alone should not trigger a third exchange.
        for (int Completed : {1, 2})
        {
            FMatch Set = BuildUp;
            Set.Audit.Trio.Passes = Completed;
            auto &N = Set.Plans[0];
            N = {};
            N.BestRange = Gap(Set.A[0].P, Set.Rim(0));
            N.ProgressAt = Set.Live - Set.T.Partner.HoldS - Set.T.Decision.PerceptionS;
            Attack(Set, FPlanRead(Set, 0));
            if (Completed == 1)
                TestTrue(TEXT("Swing to the open outlet"), N.Edge.Pass && N.Edge.PassTarget == Deep.Receiver);
            else
                TestTrue(TEXT("Change the angle on the dribble after the swing"),
                    !N.Edge.Pass && N.EscapeUntil > Set.Live && Gap(N.Target, Set.A[0].P) > Set.T.Decision.ArrivalM);

            // After the initial probe, both outlets are level with the ball.
            // Keep the first swing, then use the free dribbling lane.
            N = {};
            Set.Audit.Trio.Started = Set.Live - Set.T.Partner.ProbeS - Set.T.Decision.PerceptionS;
            Set.Clock = Set.T.Possession - (Set.Live - Set.Audit.Trio.Started);
            Set.A[0].Caught = Set.T.Partner.SwingS;
            for (int J : Set.Teammates(0))
                Set.A[J].Prev.X = Set.A[J].P.X = Set.A[0].P.X;
            Attack(Set, FPlanRead(Set, 0));
            TestEqual(TEXT("Keep the swing without another lateral exchange"), N.Edge.Pass, Completed == 1);
        }

        const auto Lead = Read.Delivery();
        TestTrue(TEXT("Open advance is safe and optional"), Lead.Open && !Lead.Mandatory && !Lead.Risk);
        Attack(M, Read);
        TestTrue(TEXT("Use the open outlet before the probe"),
                 M.Plans[0].Edge.Pass && M.Plans[0].Edge.PassTarget == Lead.Receiver);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioEarnedTest, "T3.Policy.Three.EarnedWindow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioEarnedTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Roster[] = {"val_kovacs", "mina_takahashi", "sina_taufa",
                            "ji_yeon_park", "amara_okafor", "luana_ferraz"};
    M.Start(-1, 119, Roster, 180, true, FString(), 3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live = 4;
    M.Clock = M.T.Possession - M.Live;
    auto &H = M.A[0];
    H.Face = V2(1, 0);
    // Stay outside ordinary dunk range but inside the arc. From 6.8 m
    // the uncontested three can be worth more than a guaranteed two.
    const float Range = (M.T.DunkRadius + FMath::Min(M.T.Arc, M.Data[0].SignatureValue)) * .5f;
    H.P = M.Rim(0) - H.Face * Range;
    H.Velocity = H.Face * M.Speed(0, true);
    H.Fuel = M.T.MaxTurbo;
    for (int I : M.Players())
        if (I != 0)
        {
            M.A[I].P = M.Rim(1);
            M.A[I].Lock = M.Time;
        }
    PlanTeam(M, M);
    Attack(M, FPlanRead(M, 0));
    TestFalse(TEXT("Full turbo does not fund a signature"), M.Plans[0].Edge.Special);
    M.Award(0, FMatch::Make, 0);
    // Teammate awards now fund their own Ultimates only. A stale team
    // balance must not divert the open handler from ordinary basketball.
    M.Award(2, FMatch::Assist, 0);
    M.Award(1, FMatch::Stop, 0);
    M.Plans[0] = {};
    Attack(M, FPlanRead(M, 0));
    TestTrue(TEXT("Awards charge Ultimates without team Power"),
        H.Meter > 0 && M.TeamPower(0) == 0 && !M.Ready(0) && !M.Plans[0].Edge.Special);
    M.Economy.Power[0] = 150;
    M.Plans[0] = {};
    // Decide applies the breakaway read after Attack, before steering.
    M.Decide(0, M, 1.f / M.T.Decision.Hz);
    const auto &Plan = M.Plans[0];
    TestTrue(TEXT("Keep attacking the open rim even with a stale balance"),
        !M.Ready(0) && !Plan.Edge.Special && !Plan.Edge.Pass &&
        (Plan.Edge.Shoot || ((Plan.Target - H.P) | H.Face) > 0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioFinalTest, "T3.Policy.Three.FinalStride",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioFinalTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
        for (int Side : {0, 1})
        {
            FMatch M;
            M.Start(-1, 119, nullptr, 180, true, FString(), Size);
            M.ConfigureQuickMatch();
            const int I = M.First(Side);
            M.Gain(I);
            M.Score[1 - Side] = 2;
            M.Time = M.T.Perfect + M.T.Shot.LastReleaseBufferS;
            M.Live = 180 - M.Time;
            M.Clock = M.T.Possession;
            for (int J : M.Players())
                if (J != I)
                {
                    M.A[J].P = M.Rim(1 - Side);
                    M.A[J].Lock = 2.f;
                }
            M.A[I].P = M.Rim(Side) - Unit(M.Rim(Side)) * (M.T.Shot.OrdinaryThreeMaxM + 2.);
            PlanTeam(M, M);
            Attack(M, FPlanRead(M, I));
            const auto &N = M.Plans[I];
            TestTrue(TEXT("Advance before winding up a deep heave"), N.Urgent && N.Run && !N.Edge.Shoot);
            M.Plans[I] = {};
            M.Time = M.T.ReadTime + M.T.Shot.LastReleaseBufferS;
            Attack(M, FPlanRead(M, I));
            TestTrue(TEXT("Keep a release at the horn"), N.Edge.Shoot && N.Hold >= M.T.ReadTime);
            // The receiver is open but still in the backcourt. Turning and
            // passing across the floor would leave less time to get in range.
            const int Mate = M.Teammates(I)[0];
            const V2 In = Unit(M.Rim(Side));
            M.Time = M.T.Shot.BestLookByS;
            M.A[Mate].Lock = 0;
            M.A[Mate].P = M.A[I].P + Across(In) * M.T.Partner.SpaceM;
            M.A[I].Face = -Across(In);
            M.A[Mate].Prev = M.A[Mate].P;
            M.Plans[I] = {};
            const FPlanRead Late(M, I);
            TestTrue(TEXT("Keep the faster sprint instead of a deep wrap"), Late.DeliveryTo(Mate).Value < 0);
            Attack(M, Late);
            TestTrue(TEXT("Advance directly with a free lane"), N.Run && N.Urgent && !N.Edge.Pass && !N.Edge.Shoot);
            auto &Guard = M.A[M.First(1 - Side)];
            Guard.P = Guard.Prev = M.A[I].P + In * M.T.Pass.PressureM * .95;
            M.Time = M.T.Shot.DesperationBelowS;
            M.A[Mate].P = M.A[Mate].Prev = M.Rim(1 - Side);
            TestTrue(TEXT("Pressure cannot justify a catch beyond sprint and release range"),
                Late.DeliveryTo(Mate).Value < 0);
            Guard.P = M.Rim(1 - Side);
            M.A[Mate].Lock = 2.f;
            M.Time = 90;
            M.Clock = M.T.Shot.DesperationBelowS;
            M.Plans[I] = {};
            Attack(M, FPlanRead(M, I));
            TestTrue(TEXT("Use the available shot clock to get inside the heave line"),
                     N.Urgent && N.Run && !N.Edge.Shoot && Gap(N.Target, M.Rim(Side)) < Gap(M.A[I].P, M.Rim(Side)));
            M.Clock = M.T.ReadTime + M.T.Shot.LastReleaseBufferS;
            M.Plans[I] = {};
            Attack(M, FPlanRead(M, I));
            TestTrue(TEXT("Shorter possession clock still reserves the release"),
                     N.Edge.Shoot && N.Hold >= M.T.ReadTime && N.Hold < M.Clock);
        }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateLobSetupTest, "T3.Policy.Three.LateLobSetup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateLobSetupTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Roster[] = {"ishani_menon", "nour_el_sayed", "val_kovacs",
                            "luana_ferraz", "soraia_vance", "saran_batbayar"};
    FMatch M;
    M.Start(-1, 97, Roster, 180, true, FString(), 3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Score[1] = M.T.Inside;
    M.Clock = M.T.Possession;
    M.Time = M.T.Shot.BestLookByS;
    M.Live = 180 - M.Time;
    M.A[0].Meter = M.ChargeCost(0, true);
    M.A[0].Caught = 0;
    for (int J : M.Players())
    {
        M.A[J].P = M.TeamOf(J) ? M.Rim(0) : M.Rim(1) + V2(4, (J - 1) * 3);
        M.A[J].Prev = M.A[J].P;
        M.A[J].Velocity = {};
    }
    PlanTeam(M, M);
    TestTrue(TEXT("No lob window yet despite full charge"),
        M.CanAfford(0, true) && M.UltimatePartner(0, {}) < 0);
    for (float Left : {M.T.Shot.BestLookByS, M.T.Shot.LateGameS})
    {
        M.Time = Left;
        M.Live = 180 - Left;
        M.Plans[0] = {};
        M.Decide(0, M, 1.f / M.T.Decision.Hz);
        const auto &N = M.Plans[0];
        TestTrue(TEXT("Advance while the roller catches up on the final possession"),
            N.Run && N.Urgent && Gap(N.Target, M.Rim(0)) < Gap(M.A[0].P, M.Rim(0)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateSwingTest, "T3.Policy.Three.LateSwing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateSwingTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119, nullptr, 180, true, FString(), 3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Clock = M.T.Shot.BestLookByS;
    M.Live = M.T.Possession - M.Clock;
    M.Transition = -1;
    for (int J : M.Players())
    {
        M.A[J].Cancel();
        M.A[J].P = M.Rim(1);
        M.A[J].Velocity = {};
    }
    const float Depth = M.T.Shot.OrdinaryThreeMaxM;
    M.A[0].P = M.Rim(0) - V2(Depth, 0);
    M.A[1].P = M.Rim(0) - V2(Depth - M.T.Pass.AheadM * .5, 0).GetRotated(45.);
    M.A[0].Face = Unit(M.A[1].P - M.A[0].P);
    M.A[1].Face = Unit(M.Rim(0) - M.A[1].P);
    M.A[2].Lock = M.Clock;
    M.A[3].P = M.Rim(0);
    M.Data[0].Range = 10;
    M.Data[1].Range = 99;
    for (int J : M.Players()) M.A[J].Prev = M.A[J].P;
    PlanTeam(M, M);
    const FPlanRead Read(M, 0);
    const auto Pass = Read.Delivery();
    TestTrue(TEXT("Lateral catch has a clean three before the deadline"),
             Pass.Receiver == 1 && !Pass.Mandatory && Pass.OpenPoints == M.T.Outside);
    Attack(M, Read);
    TestTrue(TEXT("Move the late attempt to the open shooter"),
             M.Plans[0].Edge.Pass && M.Plans[0].Edge.PassTarget == 1);

    // Audit an intentionally poor shot against the same live passing lane.
    // The alternative has to be available before the release deadline.
    FMatch Probe = M;
    Probe.A[0].Meter = 0;
    Probe.A[0].Used = Probe.Id;
    FCommands Press;
    Press.Shoot = true;
    const FPlanRead AuditRead(Probe,0);
    const auto Poor = AuditRead.Look(Press);
    TestTrue(TEXT("The shot is very low probability and the wing offers better EV"),
             Poor.Points == M.T.Outside && Poor.Probability < M.T.Shot.LateMinThreeP &&
             Pass.ExchangeLane && Pass.OpenEV > Poor.EV);
    Probe.Audit.Decision(Probe,0,Press,Poor.Hold);
    TestTrue(TEXT("An open three remains a good choice even for a weaker shooter"),
        Poor.OpenThree && !Poor.Contested && !Probe.Audit.Hopeless && !Probe.Audit.Low);
    // Put a contest on the side opposite the wing. Keep that hand out
    // of the passing lane so the better option is still attainable.
    auto &Mark = Probe.A[4];
    Mark.P = Mark.Prev = Probe.A[0].P + V2(0,.7);
    Mark.Face = Unit(Probe.A[0].P - Mark.P);
    Mark.Lock = Probe.Clock;
    const auto Guarded = AuditRead.Look(Press);
    const auto Wing = AuditRead.DeliveryTo(1);
    TestTrue(TEXT("The same release now has a contest and a better safe feed"),
        Guarded.Contested && !Guarded.OpenThree && Wing.ExchangeLane && !Wing.Risk && Wing.OpenEV > Guarded.EV);
    Probe.Audit.Decision(Probe,0,Press,Guarded.Hold);
    TestEqual(TEXT("An early contested low three with the better pass is flagged"),Probe.Audit.Hopeless,1);
    Probe.A[1].Lock = Probe.Clock;
    Probe.Audit.Decision(Probe,0,Press,Poor.Hold);
    TestEqual(TEXT("Locking the receiver removes the alternative"),Probe.Audit.Hopeless,1);
    Probe.A[1].Lock = 0;
    Probe.Clock = M.T.Shot.DesperationBelowS;
    const int Before = Probe.Audit.Low;
    Probe.Audit.Decision(Probe,0,Press,Poor.Hold);
    TestEqual(TEXT("Exactly two seconds is a desperation attempt"),Probe.Audit.Hopeless,1);
    TestEqual(TEXT("The early EV gate has the same boundary"),Probe.Audit.Low,Before);
    M.Passer = 1;
    M.A[0].Caught = 0;
    TestEqual(TEXT("Late swing still respects the return lock"), Read.DeliveryTo(1).OpenPoints, 0);
    M.A[0].Caught = M.T.Pass.ReturnLockS;
    TestEqual(TEXT("Shooter is available after the defense resets"),
              Read.Delivery(false, M.T.Outside).OpenPoints, int(M.T.Outside));
    M.Clock = Pass.Flight + M.T.Shot.FinishHoldS;
    TestEqual(TEXT("No follow-up shot if the catch uses the clock"), Read.DeliveryTo(1).OpenPoints, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAdvanceSpacingTest, "T3.Policy.Three.AdvanceSpacing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAdvanceSpacingTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), 3);
        M.ConfigureQuickMatch();
        const int H = M.First(Side);
        M.Gain(H);
        M.A[H].P = M.Rim(1 - Side);
        M.Time = M.T.Shot.BestLookByS;
        M.Clock = M.T.Possession;
        M.Score[1 - Side] = M.T.Outside;
        M.ThreeRadiusM = M.T.Partner.SetRangeM;
        PlanTeam(M, M);
        for (int S : M.Teammates(H))
        {
            Support(M, FPlanRead(M, S), 1.f / M.T.Decision.Hz);
            const auto &N = M.Plans[S];
            const float Range = Gap(N.Target, M.Rim(Side));
            TestTrue(TEXT("Sprint into playable three-point range"),
                N.Run && N.Urgent && M.BeyondThree(Range, N.Target.Y) && Range <= M.T.Shot.OrdinaryThreeMaxM);
        }
        TestTrue(TEXT("Split the closing defenders across opposite wings"),
            M.Plans[H+1].Target.Y * M.Plans[H+2].Target.Y < 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecoveredGatherTest, "T3.Policy.Three.RecoveredGather",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRecoveredGatherTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Lineup[] = {"luana_ferraz", "defne_aksoy", "amara_okafor",
                            "tala_dizon", "nadege_pierre_louis", "camille_laurent"};
    FMatch M;
    M.Start(-1, 404, Lineup, 180, true, FString(), 3);
    M.ConfigureQuickMatch();
    const int I = 4;
    M.Gain(I);
    M.Live = 70;
    M.Clock = M.T.Shot.DesperationBelowS;
    M.BlockedAttempt = true;
    for (int J : M.Players())
    {
        M.A[J].Cancel();
        M.A[J].P = M.Rim(0);
        M.A[J].Velocity = {};
        M.A[J].Fuel = M.A[J].Meter = 0;
    }
    M.A[I].P = M.Rim(1) - Unit(M.Rim(1)) * M.T.Under * .75;
    M.A[2].P = M.Rim(1);
    // Require an above-maximum value in this fixture to isolate the
    // forced release after recovery from a block.
    for (int K = 1; K < M.T.Shot.EvByTimeS.Num(); K += 2)
        M.T.Shot.EvByTimeS[K] = M.T.Outside + 1;
    FCommands Neutral;
    Neutral.Shoot = true;
    const float ClipS = M.MoveTiming(GatherClip(M, I, M.T.Shot.FinishHoldS)).LayTime;
    TestTrue(TEXT("Neutral input starts a layup"), M.Choose(I, Neutral) == EFinish::Lay);
    const float Dt = 1.f / M.T.Verification.SimulationHz;
    for (bool Uncapped : {false, true})
    {
        FMatch Trial = M;
        // The artificial above-maximum floor still applies at exactly two
        // seconds. Exercise the rushed gather one simulation tick inside.
        if (!Uncapped)
        {
            PlanTeam(Trial, Trial);
            Attack(Trial, FPlanRead(Trial, I));
            TestFalse(TEXT("Exactly two seconds cannot waive the EV floor"), Trial.Plans[I].Edge.Shoot);
            Trial = M;
        }
        Trial.Clock -= Dt;
        // The live Euro uses elapsed meter time. Replay the original long
        // gather separately to exercise the forced step-back at the same clock.
        if (Uncapped)
            Trial.LayTiming.LongS = ClipS;
        const float Span = Trial.LayTiming.Span(ClipS);
        const float Latest = Trial.Clock - Trial.T.Decision.ReleaseMarginS;
        if (Uncapped)
            TestTrue(TEXT("The full Euro cannot clear the clock"), Span + Trial.T.ReadTime > Trial.Clock);
        else
            TestTrue(TEXT("The timed Euro fits the clock"), Span + Trial.T.Shot.FinishHoldS <= Latest);

        PlanTeam(Trial, Trial);
        Attack(Trial, FPlanRead(Trial, I));
        const auto &N = Trial.Plans[I];
        if (Uncapped)
        {
            const auto *Step = Trial.StepBackProfile(I, N.Edge.Move);
            TestTrue(TEXT("The forced release takes the shorter step-back"),
                N.Edge.Shoot && Trial.Choose(I, N.Edge) == EFinish::StepBack && Step && Step->ShotReleaseS <= Latest);
        }
        else
            TestTrue(TEXT("Keep the timed Euro when it fits"),
                N.Edge.Shoot && Trial.Choose(I, N.Edge) == EFinish::Lay);

        Trial.Act(I, N.Edge, Dt);
        for (int Frame = 1; Trial.Phase == EPlay::Carry && (Frame + 1) * Dt <= Trial.Clock; ++Frame)
            Trial.Act(I, Trial.Steer(I, Dt), Dt);
        TestTrue(TEXT("The chosen shot leaves the hand before the clock expires"),
            Trial.Phase == EPlay::Shot && Trial.Scoop == !Uncapped);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioGapTest, "T3.Policy.Three.FreeShoulder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioGapTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Team : {0, 1})
    for (double Shade : {-1., 1.})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), 3);
        M.ConfigureQuickMatch();
        const int I = M.First(Team), J = M.First(1 - Team);
        M.Gain(I);
        M.Live = 3;
        M.Clock = M.T.Possession - M.Live;
        const FPlanRead R(M, I);
        const V2 In = Unit(R.Hoop), Side = Across(In) * Shade;
        auto &H = M.A[I], &Q = M.A[J];
        H.P = R.Hoop - In * 8.;
        H.Face = In;
        for (int K : M.Players())
            if (K != I && K != J)
            {
                M.A[K].P = H.P - In * 4.;
                M.A[K].Lock = 2;
            }
        Q.Face = -In;
        Q.P = H.P + In * 1.4 + Side * .45;
        H.Fuel = Q.Fuel = 80;
        M.Data[I].Power = M.Data[J].Power = 55;
        PlanTeam(M, M);
        FIntent Pressure;
        for (auto &Seen : Pressure.Seen)
            Seen = Q;
        const double Speed = M.Speed(I, true);
        TestTrue(TEXT("Slow the approach to the visible guard"),
            DriveApproachSpeed(M, Pressure, H.P, In, Speed) < Speed);
        TestEqual(TEXT("Keep the exit away from the guard at full speed"),
            DriveApproachSpeed(M, Pressure, H.P, -Side, Speed), Speed);
        for (auto &Seen : Pressure.Seen)
            Seen.P = H.P + In * .25 + Side * (M.T.Gap + M.T.Drive.HipRoomM + M.T.Decision.ArrivalM);
        TestEqual(TEXT("A defender outside the path cannot stop an advance"),
            DriveApproachSpeed(M, Pressure, H.P, In, Speed), Speed);
        TestTrue(TEXT("Even matchup rejects a direct collision"), BlockedDrive(R, R.Hoop));
        Attack(M, R);
        auto &N = M.Plans[I];
        TestTrue(TEXT("The early probe finds a gap"), !BlockedDrive(R, N.Target) && ((N.Target - H.P) | In) > 0);
        const int Roller = M.Audit.Trio.Roller;
        auto &Big = M.A[Roller];
        Big.Lock = 0;
        Big.Route = ERoute::Space;
        Big.RouteTime = 0;
        M.Audit.Trio.Screens = 1;
        M.ScreenWait[Team] = 0;
        Support(M, FPlanRead(M, Roller), 1.f / M.T.Decision.Hz);
        TestTrue(TEXT("A shaded guard draws a second screen outside the normal set"),
            Big.Route == ERoute::Approach && ((Big.Destination - H.P) | Side) < 0);
        Big.P = Big.Destination;
        Big.Lock = 2;
        Big.Route = ERoute::Set;
        Big.RouteTime = M.T.Partner.ScreenHoldS;
        N = {};
        Attack(M, R);
        TestTrue(TEXT("Turn the pick away from the shaded hip"),
            ((N.Target - H.P) | Side) < 0 && ((N.Target - H.P) | In) > 0 && !BlockedDrive(R, N.Target));
        M.Data[I].Power = 95;
        TestFalse(TEXT("Clear strength advantage with no rim help"), BlockedDrive(R, R.Hoop));
        M.Data[I].Power = 55;
        Q.Fuel = 30;
        TestFalse(TEXT("Clear fuel advantage with no rim help"), BlockedDrive(R, R.Hoop));
        M.A[J + 1].P = R.Hoop;
        TestTrue(TEXT("Help at the rim removes the exception"), BlockedDrive(R, R.Hoop));
        M.A[J + 1].P = H.P - In * 4.;
        Q.P = H.P + In * (M.DefenseRules.EnterM - .1f);
        Q.Stance = M.T.PlantTime;
        TestTrue(TEXT("Containment vetoes the turbo mismatch"), M.IsContained(I) && BlockedDrive(R, R.Hoop));
    }
    return true;
}
#endif
