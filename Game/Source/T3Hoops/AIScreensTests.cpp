#include "AIScreens.h"
#include "AIPower.h"
#include "AIAdvantage.h"
#include "TrioPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ScreenPass.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPressBreakTest, "T3.Policy.Screens.PressBreak",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPressBreakTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (int Team : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, false, FString(), Size);
        const int H = M.First(Team), D = M.First(1 - Team), S = H + 1;
        M.Gain(H);
        M.Selected = H;
        const V2 In = Unit(M.Rim(Team)), Side = Across(In), Ball = In * -6.;
        M.A[H].P = Ball;
        M.A[S].P = Ball + In * 3. + Side;
        for (int J : M.Opponents(H)) M.A[J].P = Ball + In * 9.;
        M.A[D].P = Ball + In * 1.3;
        M.A[D].Face = -In;
        M.A[D].Mark = H;
        M.A[H].Mark = D;
        if (Size == 3)
        {
            M.A[H+2].P = Ball + In * 5. - Side * 2.;
            M.A[D+1].P = M.A[H+2].P - In * .5;
        }
        M.MadePossession = false;
        PlanTeam(M, M);
        TestFalse(TEXT("Live recovery keeps its transition"), M.Audit.Trio.BackcourtPress);
        M.MadePossession = true;
        PlanTeam(M, M);
        TestTrue(TEXT("Closest teammate helps"), M.Audit.Trio.BackcourtPress && M.Audit.Trio.Roller == S);
        M.Decide(S, M, 1.f / 60);
        TestTrue(TEXT("Runs back to the guard"), M.A[S].Route == ERoute::Approach &&
            M.Plans[S].Urgent && Gap(M.Plans[S].Target, M.A[D].P) < 1.5);
        if (Size == 3)
        {
            const int W = H + 2;
            M.Decide(W, M, 1.f / 60);
            const V2 Target = M.Plans[W].Target;
            TestTrue(TEXT("Covered wing separates into a clear lane"), M.A[W].Route == ERoute::Space &&
                Gap(Target, M.A[D+1].P) > M.T.Pass.OpenM &&
                LineGap(M.A[D+1].P, Ball, Target) > M.T.Gap);
            M.A[W].P = Target;
            M.A[D+1].P = Target - In * .5;
            M.Decide(W, M, 1.f / 60);
            TestTrue(TEXT("Wing moves again when followed"), Gap(Target, M.Plans[W].Target) > M.T.Pass.OpenM);
        }
        M.A[S].P = M.Plans[S].Target;
        M.Decide(S, M, 1.f / 60);
        TestTrue(TEXT("Helper plants"), M.A[S].Route == ERoute::Set);
        M.A[D].P = Ball + In * 6.;
        PlanTeam(M, M);
        TestFalse(TEXT("Pressure cleared"), M.Audit.Trio.BackcourtPress);
        M.A[H].P = In;
        M.A[D].P = In * 2.;
        PlanTeam(M, M);
        TestFalse(TEXT("Frontcourt returns to normal offense"), M.Audit.Trio.BackcourtPress);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanCallTest, "T3.Policy.Screens.HumanCall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHumanCallTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr float Dt = 1.f / 60;
    for (int Team : {0, 1})
    for (int Sign : {-1, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, false, FString(), 3);
        const int H = M.First(Team), D = M.First(1 - Team), S = H + 2;
        M.Gain(H);
        M.Selected = H;
        M.Live = 3;
        const V2 In = Unit(M.Rim(Team)), Side = Across(In) * Sign;
        const V2 At = M.Rim(Team) - In * 8.;
        M.A[H].P = At;
        M.A[H+1].P = At - Side * 2.8;
        M.Data[H+1].Power = 30;
        auto &P = M.A[S];
        P.P = At + Side * 3.;
        M.Data[S].Power = 99;
        M.Data[S].Range = Sign > 0 ? 95 : 30;
        M.Data[S].Finish = Sign > 0 ? 30 : 95;
        for (int J : M.Opponents(H)) M.A[J].P = At + In * 6.;
        auto &Q = M.A[D];
        Q.P = At + In * 1.25;
        Q.Face = -In;
        Q.Mark = H;
        M.A[H].Mark = D;
        M.Economy.Power[Team] = 150;
        TestFalse(TEXT("No trio power bids"), PowerAtRisk(M, Team));
        TestFalse(TEXT("No paid shot"), FPlanRead(M,H).BestShot(true).Cmd.Special);
        M.LocalTeams = true;
        for (int J : M.Players()) M.Cpu[J] = M.IsTeammate(H, J);
        M.Script[H].CallScreen = true;
        M.Script[H].Move = Side;
        M.Step(Dt, {});
        TestTrue(TEXT("LB reached the CPU plan"), M.A[H].Call > 0 && M.Plans[S].CalledPick);
        M.Decide(S, M, Dt);
        TestTrue(TEXT("One strong responder sprints to requested hip"),
            M.Plans[S].CalledPick && !M.Plans[H+1].CalledPick && P.Route == ERoute::Approach &&
            ((P.Destination - Q.P) | Side) > 0 && Gap(P.Destination, Q.P) <= M.T.Gap + M.T.Decision.ArrivalM &&
            M.Steer(S, Dt).Turbo);
        P.P = P.Destination;
        M.Decide(S, M, Dt);
        TestTrue(TEXT("Plant must first set feet"), P.Route == ERoute::Set &&
            P.RouteTime > M.T.Partner.ScreenHoldS);
        P.RouteTime = M.T.Partner.ScreenHoldS;
        M.Live += 1;
        M.Decide(S, M, Dt);
        TestTrue(TEXT("Idle handler keeps legal screen"), P.Route == ERoute::Set &&
            P.RouteTime <= M.T.Partner.ScreenHoldS && M.Steer(S, Dt).Move.IsNearlyZero());
        if (Sign < 0)
        {
            // Walk the handler's mark into the legal plant through the gameplay sweep.
            Q.P = P.P - Side * (M.T.Gap + .01);
            Q.Face = Side;
            Q.Bowl.GoUnder = false;
            M.Data[D].Power = M.Data[D].Steal = 30;
            TestTrue(TEXT("Guard actually hits the screen"),
                M.Sweep(D, Side * .1, Dt, false) && Q.Bowl.ScreenBy == S);
            M.A[H].P = P.P + In * .5;
            M.A[H].Velocity = In * (M.T.DriveSpeed + 1);
        }
        else M.Live += 1.51f;
        M.Decide(S, M, Dt);
        TestTrue(TEXT("Used pick rolls and timed-out shooter pops"),
            P.Route == (Sign > 0 ? ERoute::Pop : ERoute::Roll) && !M.Plans[S].CalledPick &&
            M.Plans[S].Run && Gap(P.P, M.Plans[S].Target) > M.T.Decision.ArrivalM);
        CallPick(M, Side);
        M.Phase = EPlay::Pass;
        M.Steer(S, Dt);
        TestTrue(TEXT("Pass cancels the call"), !M.Plans[S].CalledPick && P.Route == ERoute::Space);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIPickReadTest, "T3.Policy.Screens.PressureAndCall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIPickReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (int Team : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, false, FString(), Size);
        const int H = M.First(Team), D = M.First(1 - Team), S = H + Size - 1;
        M.Gain(H);
        M.Live = 3;
        const V2 In = Unit(M.Rim(Team)), Side = Across(In);
        auto &P = M.A[S];
        const V2 At = M.Rim(Team) - In * 8.;
        M.A[H].P = At;
        for (int J : M.Opponents(H)) M.A[J].P = At + In * 6.;
        M.A[D].P = At + In * 1.25;
        M.A[D].Face = -In;
        M.A[H+1].P = At - Side * 2.;
        P.P = At + Side * 3.;
        M.Data[S].Power = M.Data[S].Finish = 95;
        M.Data[S].Range = M.Data[S].Handle = 35;
        PlanTeam(M, M);
        // Pin the entire matchup. Overriding only the point pair can leave
        // the screener marked by that same guard, simulating a double team.
        for (int K = 0; K < Size; ++K)
        {
            M.A[H + K].Mark = D + K;
            M.A[D + K].Mark = H + K;
        }
        auto SupportRead = [&]()
        {
            Support(M, FPlanRead(M, S), 1.f / M.T.Decision.Hz);
        };
        M.A[D].P = At + In * 3.5;
        M.A[D].Velocity = {};
        TestFalse(TEXT("Hold width against a distant stationary guard"), WantsScreen(M, M));
        M.A[D].P = At + In * 5.5;
        M.A[D].Velocity = -In * 4.;
        M.Plans[S].RimFuel = M.T.MaxTurbo;
        SupportRead();
        TestEqual(TEXT("Keep enough turbo for a hard pick and gather"),
            M.Plans[S].RimFuel, M.T.DunkCost + M.BowlRules.HardCost);
        TestTrue(TEXT("Meet the projected shoulder on a long closeout without exhausting the roll"),
            P.Route == ERoute::Approach && ((P.Destination - At) | In) > M.DefenseRules.EngageM &&
            M.Plans[S].Run && !M.Plans[S].Urgent);
        P.Route = ERoute::Space;
        M.A[D].Velocity = Side * 4.;
        TestFalse(TEXT("A parallel run keeps the outlet wide"), WantsScreen(M, M));
        M.A[D].Velocity = {};
        M.A[D].P = At + In * (M.DefenseRules.EngageM - .05);
        SupportRead();
        TestTrue(TEXT("Approach as soon as guard can engage stance"), P.Route == ERoute::Approach);
        P.Route = ERoute::Space;
        M.A[D].P = At + In * 3.5;
        M.A[D].Velocity = -In * 3.;
        SupportRead();
        TestTrue(TEXT("Meet a closing guard before the trap without spending a plant"),
            P.Route == ERoute::Approach && !M.ScreenWait[Team]);
        P.Route = ERoute::Space;
        M.A[D].P = At + In * 2.;
        M.A[D].Velocity = -In;
        SupportRead();
        TestTrue(TEXT("Lead a moving guard beyond the feet-setting interval from width"),
            ((P.Destination - M.A[D].P) | In) < M.T.Decision.ArrivalM - M.T.Partner.SetFeetS);
        P.Route = ERoute::Space;
        M.A[D].P = At + In * 1.25 + Side * .4;
        M.A[D].Velocity = {};
        P.P = M.A[D].P - In * 2. + Side * .6;
        SupportRead();
        TestTrue(TEXT("Keep the near hip when shade would send the screener through the guard"),
            P.Route == ERoute::Approach && ((P.Destination - M.A[D].P) | Side) > 0);
        P.Route = ERoute::Space;
        P.P = At + Side * 3.;
        M.A[D].P = At + In * 1.25;
        SupportRead();
        TestTrue(TEXT("Close guard brings rated big or partner"), P.Route == ERoute::Approach);
        TestTrue(TEXT("Only the assigned roller starts automatically"), IsScreenRoller(M, S));
        for (int Mate : M.Teammates(H))
            if (Mate != S) TestFalse(TEXT("Leave the other outlet free"), IsScreenRoller(M, Mate));
        TestTrue(TEXT("Setup preserves the active approach"),
            ScreenInProgress(P, M.Plans[S]) && !M.Setup(S, M) && P.Route == ERoute::Approach);
        FMatch Entry = M;
        Entry.Transition = -1;
        Entry.ObserveCourt(1 / M.T.Verification.SimulationHz);
        const auto &Seen = Entry.Samples.Last().Player[S];
        TestTrue(TEXT("Observe an approaching screen without the target"),
            Seen.Route == ERoute::Approach && Seen.RouteTime > 0 && Seen.Destination != P.Destination);
        Attack(Entry, FPlanRead(Entry, H));
        const auto &Plan = Entry.Plans[H];
        TestTrue(TEXT("Draw the guard toward the screen with a live lateral dribble"),
            !Plan.Edge.Pass && !Plan.Edge.Shoot && !Plan.Run && ((Plan.Target - At) | Side) > 0 &&
            ((Plan.Target - At) | In) <= 0);
        const auto &B = M.T.Partner;
        P.RouteTime -= B.ApproachS + B.SetFeetS;
        SupportRead();
        TestTrue(TEXT("A closeout leaves a full run for a wide roller under pressure"),
            P.Route == ERoute::Approach && P.RouteTime >= B.ApproachS - UE_KINDA_SMALL_NUMBER);
        P.RouteTime = M.T.Partner.ScreenHoldS * .5f;
        SupportRead();
        TestTrue(TEXT("Stay on course while close pressure persists"), P.Route == ERoute::Approach);
        P.P = P.Destination;
        SupportRead();
        TestTrue(TEXT("Plant outside cone"), P.Route == ERoute::Set && !M.ScreenAware(S, D));
        TestTrue(TEXT("A long approach cannot expire the cooldown during the plant"),
            M.ScreenWait[Team] >= P.RouteTime);
        TestTrue(TEXT("Setup preserves the plant"),
            ScreenInProgress(P, M.Plans[S]) && !M.Setup(S, M) && P.Route == ERoute::Set);
        M.Audit.TrioMotion.Update(M);
        TestEqual(TEXT("Publish to M1 for the point defender"), M.Audit.TrioMotion.Slots[S].Cue.Target, D);

        M.A[H].Velocity = In * M.T.DriveSpeed * 1.1;
        P.RouteTime = M.T.Partner.ScreenHoldS * .75f;
        M.Plans[S].RimFuel = M.T.MaxTurbo;
        SupportRead();
        TestEqual(TEXT("Protect the gather without reserving a full poster on a set pick"),
            M.Plans[S].RimFuel, M.T.DunkCost);
        TestTrue(TEXT("Hold for a handler accelerating toward the guard"), P.Route == ERoute::Set);
        M.A[H].P += In * 2.;
        SupportRead();
        TestTrue(TEXT("Roll when the handler turns the corner"), P.Route == ERoute::Roll);
        M.A[H].P = At;
        M.A[H].Velocity = {};

        // Do not plant face to face just because the bodies are close.
        M.ScreenWait[Team] = 0;
        P.Route = ERoute::Space;
        M.A[D].P = At + In * 2.;
        P.P = M.A[D].P - In * (M.T.Gap + M.T.Decision.ArrivalM * .9);
        SupportRead();
        TestTrue(TEXT("Circle a stationary guard from the visible side"),
            M.ScreenVisible(S, D) && P.Route == ERoute::Approach);
        P.P = P.Destination;
        SupportRead();
        TestTrue(TEXT("Plant on the blind shoulder"), !M.ScreenVisible(S, D) && P.Route == ERoute::Set);

        // A retreating guard still needs the shoulder route.
        M.ScreenWait[Team] = 0;
        P.Route = ERoute::Space;
        M.A[D].P = At + In * 2.;
        P.P = M.A[D].P - In * M.T.Partner.ScreenSideM;
        M.A[D].Velocity = In * 2.;
        SupportRead();
        TestTrue(TEXT("Do not stop in front of a retreating guard"), P.Route == ERoute::Approach);
        M.A[D].Velocity = -In * 2.;
        SupportRead();
        TestTrue(TEXT("Set in a crossing guard's path"), P.Route == ERoute::Set);

        M.Selected = H;
        M.Clock = 1;
        M.ScreenWait[Team] = 3;
        M.A[H+1].Route = ERoute::Backdoor;
        M.A[H+1].P = At + Side;
        if (Size == 3) P.P = At + In * 3.;
        M.A[H].Call=M.T.Partner.CallS;
        HoopsAI::CallPick(M);
        TestTrue(TEXT("AI request interrupts a live cut immediately despite cooldown and clock"),
            M.Plans[H+1].CalledPick && M.A[H+1].Route == ERoute::Approach);
        if (Size == 3)
        {
            PlanTeam(M, M);
            TestTrue(TEXT("Only nearest CPU screens"), M.Audit.Trio.Roller == H+1 && P.Route == ERoute::Space);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIPickExitTest, "T3.Policy.Screens.ContactExits",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIPickExitTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (auto Branch : {EScreenResult::Over, EScreenResult::Under, EScreenResult::Caught, EScreenResult::LaidOut})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, false, FString(), Size);
        M.Gain(0);
        const int S = Size - 1, D = Size;
        auto &P = M.A[S];
        auto &Q = M.A[D];
        M.A[0].Mark = D;
        M.A[0].P = {-1, 0};
        P.P = {0, 0};
        P.Route = ERoute::Space;
        Q.Mark = 0;
        Q.P = {0, M.T.Gap + .01};
        Q.Face = {0, -1};
        Q.Bowl.GoUnder = Branch == EScreenResult::Under;
        M.Data[D].Power = M.Data[D].Steal = Branch == EScreenResult::LaidOut ? 35 : 55;
        M.Data[S].Power = Branch == EScreenResult::LaidOut ? 99 : Branch == EScreenResult::Caught ? 55 : 30;
        M.Data[S].Finish = 80;
        M.Data[S].Range = Branch == EScreenResult::Under ? 95 : 40;
        // Exercise the gameplay path with no Scout harness. Only the live
        // sweep may notify the HUD, never a probe or a delayed AI read.
        int Events = 0, Hero = INDEX_NONE, Other = INDEX_NONE;
        M.UI_LaidOut.AddLambda([&](int Screener, int Defender)
        {
            ++Events;
            Hero = Screener;
            Other = Defender;
        });
        const V2 Roll = M.Rim(0), Pop(3, 5);
        TestTrue(TEXT("AI plants a screen in live play"), !M.Harness &&
            PlayScreen(M, FPlanRead(M, S), false, Roll, Pop) && P.Route == ERoute::Set);
        P.RouteTime = M.T.Partner.ScreenHoldS;
        FMatch Before = M;
        M.Sweep(D, {0, -.1}, 1.f / 60, true);
        TestEqual(TEXT("Plant and probe are silent"), Events, 0);
        TestTrue(TEXT("Live contact resolves the planned pick"),
            M.Sweep(D, {0, -.1}, 1.f / 60, false) && Q.Bowl.ScreenResult == Branch);
        const bool Flat = Branch == EScreenResult::LaidOut;
        TestEqual(TEXT("Only a knockdown fires the banner"), Events, int(Flat));
        if (Flat)
            TestTrue(TEXT("Banner credits the screener against the guard"), Hero == S && Other == D);
        const bool Won = Branch == EScreenResult::Caught || Flat;
        PlayScreen(M, FPlanRead(Before, S), false, Roll, Pop);
        TestTrue(TEXT("Do not read unseen contact"), P.Route == ERoute::Set);
        const auto Read = ReadScreen(M);
        TestTrue(TEXT("Handler and screener read the same live guard"),
            Read.Guard == D && Read.Screener == S && Read.Won == Won && Read.Attached() != Won);
        TestEqual(TEXT("Shared advantage sees only a beaten guard"), Advantage(M, 0).Beaten, Won);
        PlayScreen(M, FPlanRead(M, S), false, Roll, Pop);
        if (Won)
            TestTrue(TEXT("Roll on won pick"), P.Route == ERoute::Roll && M.Plans[S].Target == Roll);
        else
        {
            TestTrue(TEXT("Reset wide against attached guard"), P.Route == ERoute::Space &&
                     M.Plans[S].Target == Pop && !M.Plans[S].CalledPick);
            TestEqual(TEXT("Only wait for the clearance before retrying"), M.ScreenWait[M.Team], M.T.Partner.HoldS);
            TestFalse(TEXT("Do not replant on the same contact"), WantsScreen(M, M));
            M.ScreenWait[M.Team] = 0;
            Q.Bowl.ScreenLeft = 0;
            P.P = Pop;
            TestTrue(TEXT("Re-screen when the guard stays close"),
                PlayScreen(M, FPlanRead(M, S), false, Roll, Pop) && P.Route == ERoute::Approach);
        }
        Q.Bowl.ScreenLeft = 0;
        TestEqual(TEXT("A cleared contact cannot trigger a new read"), ReadScreen(M).Guard, INDEX_NONE);
        TestEqual(TEXT("Screen reads and releases never replay the banner"), Events, int(Flat));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIPickOutletTest, "T3.Policy.Screens.PressureOutlet",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIPickOutletTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Team : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, false, FString(), 3);
        const int H = M.First(Team), D = M.First(1 - Team), W = H + 1, S = H + 2;
        M.Gain(H);
        M.Live = 4;
        const V2 In = Unit(M.Rim(Team)), Side = Across(In);
        const V2 At = M.Rim(Team) - In * 8.;
        for (int J : M.Players()) M.A[J].Cancel();
        M.A[H].P = At;
        M.A[W].P = At - Side * M.T.Partner.SpaceM;
        M.A[S].P = At + Side * M.T.Partner.SpaceM;
        M.A[D].P = At + In;
        M.A[D+1].P = At + Side;
        M.A[D+2].P = At + In * 5.;
        M.Data[S].Power = M.Data[S].Finish = 99;
        M.Data[S].Range = M.Data[S].Handle = 20;
        PlanTeam(M, M);
        TestTrue(TEXT("Spare wing lets the roller help against a trap"),
            IsScreenRoller(M, S) && Crowded(M, H, M.T.HandRange) && HasScreenOutlet(M, S));
        M.A[W].Down = 1;
        TestFalse(TEXT("A fallen wing cannot replace the outlet"), HasScreenOutlet(M, S));
        M.A[W].Down = 0;
        M.A[D+2].P = M.A[W].P + In;
        TestFalse(TEXT("Keep a passing window when the wing is covered"), HasScreenOutlet(M, S));
        M.A[D+2].P = At + In * 5.;
        Support(M, FPlanRead(M, S), 1.f / M.T.Decision.Hz);
        TestTrue(TEXT("Attack the near shoulder with a spare outlet"), M.A[S].Route == ERoute::Approach);

        M.A[H].Mark = D;
        M.A[D].P = At - In * .9;
        M.A[D].Down = 1;
        M.A[D+1].P = At + Side * 4.;
        TestFalse(TEXT("Leave a won lane open"), WantsScreen(M, M));
        M.A[D+1].P = At + In * 1.4;
        M.A[D+1].Face = -In;
        TestTrue(TEXT("A new guard in the lane can draw the pick"), WantsScreen(M, M));
        Support(M, FPlanRead(M, S), 1.f / M.T.Decision.Hz);
        TestTrue(TEXT("Screen the replacement instead of chasing the fallen mark"),
            M.A[S].Route == ERoute::Approach && ((M.A[S].Destination - At) | In) > 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIPickNearTest, "T3.Policy.Screens.NearHipOnCatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIPickNearTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Team : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, false, FString(), 3);
        const int H = M.First(Team), D = M.First(1 - Team), W = H + 1, S = H + 2;
        M.Gain(H);
        M.Live = 4;
        const V2 In = Unit(M.Rim(Team)), Side = Across(In);
        const V2 At = M.Rim(Team) - In * 8.;
        for (int J : M.Players()) M.A[J].Cancel();
        M.A[H].P = At;
        for (int J : M.Opponents(H)) M.A[J].P = At + In * 6.;
        M.A[D].P = At + In;
        M.A[D].Face = -In;
        M.A[W].P = M.A[D].P + Side * M.T.Gap;
        M.A[S].P = At - Side * 3.;
        M.Data[S].Power = M.Data[S].Finish = 99;
        M.Data[S].Range = M.Data[S].Handle = 20;
        const FName WingId = M.Data[W].Id, RollerId = M.Data[S].Id;
        M.Data[W].Id = "ari";
        M.Data[S].Id = "dante";
        TestFalse(TEXT("Keep the big in reach"), PreferNearPick(M, M, S, W));
        for (FName Id : {FName("amara_okafor"), FName("malik"), FName("bo")})
        {
            M.Data[W].Id = Id;
            TestTrue(TEXT("Nearby specialist takes the blind hip"), PreferNearPick(M, M, S, W));
            M.Plans[S].CalledPick = true;
            TestFalse(TEXT("Specialist respects a called pick"), PreferNearPick(M, M, S, W));
            M.Plans[S].CalledPick = false;
        }
        M.Data[S].Id = "malik";
        TestFalse(TEXT("Keep the roller when both specialize"), PreferNearPick(M, M, S, W));
        M.Data[W].Id = WingId;
        M.Data[S].Id = RollerId;
        M.A[S].P = At - Side * 6.;
        M.Selected = W;
        TestFalse(TEXT("Never assign the human to an automatic pick"), PreferNearPick(M, M, S, W));
        M.Selected = -1;
        PlanTeam(M, M);
        TestTrue(TEXT("Use the receiver already at the blind hip"),
            M.Audit.Trio.Roller == W && M.Audit.Trio.Wing == S);
        Support(M, FPlanRead(M, W), 1.f / M.T.Decision.Hz);
        Support(M, FPlanRead(M, S), 1.f / M.T.Decision.Hz);
        TestTrue(TEXT("One plant while the big stays available"),
            M.A[W].Route == ERoute::Set && !ScreenInProgress(M.A[S], M.Plans[S]));
        const float Wait = M.ScreenWait[Team];
        PlanTeam(M, M);
        TestEqual(TEXT("Holding the ball preserves recovery"), M.ScreenWait[Team], Wait);
        M.Passer = H;
        M.Owner = W;
        M.A[W].Route = ERoute::Space;
        M.A[W].Mark = D;
        M.A[D].P = At + In * 6.;
        ScreenOnCatch(M, M);
        TestEqual(TEXT("An open catch preserves spacing"), M.ScreenWait[Team], Wait);
        M.A[D].P = At + In;
        PlanTeam(M, M);
        TestEqual(TEXT("A pressured receiver waits for the old hip to clear"),
            M.ScreenWait[Team], M.T.Partner.HipTimeS);
        TestFalse(TEXT("A pressured catch still needs clearance"), WantsScreen(M, M));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIPickSwingTest, "T3.Policy.Screens.SwingAfterEscape",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIPickSwingTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (bool Under : {false, true})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), 3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live = 4;
        M.Clock = M.T.Possession - M.Live;
        M.Transition = -1;
        const V2 At = M.Rim(0) - V2(10, 0);
        for (int J : M.Players())
        {
            auto &P = M.A[J];
            P.Cancel();
            P.P = M.Rim(0);
            P.Velocity = {};
        }
        M.A[0].P = At;
        M.A[0].Face = {0, 1};
        M.A[1].P = At + V2(1, M.T.Partner.SpaceM);
        M.A[3].P = At + V2(1.3, -1.2);
        M.A[3].Face = {1, 0};
        M.A[3].Bowl.GoUnder = Under;
        M.A[2].P = M.A[3].P + V2(M.T.Gap, 0);
        M.A[2].Route = ERoute::Set;
        M.A[2].RouteTime = M.T.Partner.ScreenHoldS;
        M.Data[2].Power = 30;
        M.Data[2].Finish = 99;
        M.Data[2].Range = M.Data[2].Handle = 20;
        M.Data[3].Power = M.Data[3].Steal = 55;
        for (int J : M.Players()) M.A[J].Prev = M.A[J].P;
        PlanTeam(M, M);
        M.Audit.Trio.Passes = 1;
        M.Passer = 2;
        M.A[0].Caught = 0;
        const FPlanRead Read(M, 0);
        const auto Wing = Read.Delivery();
        TestTrue(TEXT("Safe weak-side catch available"), Wing.Receiver == 1 && Wing.Open &&
            !Wing.Risk && Wing.Value >= 0 && !Wing.Mandatory);
        TestTrue(TEXT("Defender stays attached"), M.ResolveScreen(2, 3) ==
            (Under ? EScreenResult::Under : EScreenResult::Over));
        Attack(M, Read);
        TestTrue(TEXT("Reverse before the normal swing interval"),
            M.Plans[0].Edge.Pass && M.Plans[0].Edge.PassTarget == 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenPassHookTest,"T3.Policy.Screens.PassWindow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenPassHookTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (bool Contact : {false,true})
    {
        FMatch M;
        M.Start(-1,404,nullptr,180,false,FString(),3);
        M.Gain(0);
        M.Live=5;
        constexpr int Cutter=1, Setter=2, Guard=4;
        auto& Pick=M.Audit.Picks[Setter];
        Pick.Trip=M.Id;
        Pick.Ball=M.Owner;
        Pick.User=Cutter;
        Pick.Guard=Guard;
        Pick.At=M.Live;
        Pick.Axis=V2(1,0);
        M.A[Setter].P=V2::ZeroVector;
        M.A[Setter].Route=ERoute::Set;
        M.A[Guard].P=V2(0,M.T.Gap);
        M.A[Guard].Face=V2(0,1);
        M.A[Guard].Mark=Cutter;
        M.A[Cutter].Mark=Guard;
        M.A[Cutter].P=V2(-.1,.68);
        if (Contact)
        {
            M.ResolveScreen(Setter,Guard);
        }
        else
        {
            M.Selected=Cutter;
            ScreenUse::Track(M);
            TestFalse(TEXT("No credit while approaching"),ScreenPassBonus(M,Cutter));
            M.A[Cutter].P.X=.1;
            ScreenUse::Track(M);
        }
        TestTrue(TEXT("Original cutter qualifies after crossing or impact"),ScreenPassBonus(M,Cutter));
        TestFalse(TEXT("No credit for holding the pick"),ScreenPassBonus(M,Setter));
        M.A[Setter].Route=ERoute::Roll;
        TestTrue(TEXT("Rolling setter qualifies"),ScreenPassBonus(M,Setter));
        M.A[Setter].Route=ERoute::Pop;
        TestTrue(TEXT("Popping setter qualifies"),ScreenPassBonus(M,Setter));
        M.A[Setter].Route=ERoute::Space;
        TestFalse(TEXT("Generic spacing is not a release"),ScreenPassBonus(M,Setter));
        auto& Call=M.Audit.Set;
        Call.Trip=M.Id;
        Call.Index=0;
        Call.Phase=3;
        Call.Slots[2]=Setter;
        M.A[Setter].Route=ERoute::Backdoor;
        TestTrue(TEXT("Slip in the beat after the pick"),ScreenPassBonus(M,Setter));
        M.Selected=Setter;
        M.A[Setter].Velocity=V2(2,0);
        TestTrue(TEXT("Moving human setter"),ScreenPassBonus(M,Setter));
        M.Live+=.6f;
        if (Contact) M.ResolveScreen(Setter,Guard);
        else ScreenUse::Track(M);
        M.Live+=.3f;
        TestFalse(TEXT("An old crossing or cached impact cannot extend the window"),ScreenPassBonus(M,Cutter));
    }
    return true;
}
#endif
