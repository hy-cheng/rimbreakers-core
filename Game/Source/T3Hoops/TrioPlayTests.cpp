#include "AIScreens.h"
#include "TrioPlay.h"

#include "fixture.h"

CORE_TEST(FInteriorSwitchTest, "T3.Policy.Team.InteriorSwitch")
bool FInteriorSwitchTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    for (int Scenario : {0, 1, 2, 3})
    {
        FMatch M;
        const FName Lineup[]={"val_kovacs","camille_laurent","sina_taufa",
                              "dani_reyes","amara_okafor","mina_takahashi"};
        FName Slots[6];
        for (int I=0; I<6; ++I) Slots[(I+3*Side)%6]=Lineup[I];
        M.Start(-1,119,Slots,180,true);
        M.ConfigureQuickMatch();
        const int H=M.First(Side), Outside=H+1, Inside=H+2;
        const int Point=M.First(1-Side), Big=Point+1, Guard=Point+2;
        M.Gain(H);
        M.Id=1;
        M.Live=5;
        M.Clock=M.T.Possession-3;
        const V2 Hoop=M.Rim(Side), Axis=Unit(Hoop);
        for (int J:M.Players())
        {
            M.A[J].Cancel();
            M.A[J].Velocity={};
            M.A[J].Mark=M.TeamOf(J)==Side ? J+Point-H : J+H-Point;
        }
        M.Ball=M.A[H].P=Hoop-Axis*6+V2(0,-4);
        M.A[Point].P=M.A[H].P+Unit(Hoop-M.Ball);
        M.A[Outside].P=Hoop-Axis*5.8;
        M.A[Inside].P=Hoop-Axis*4;
        M.A[Big].P=Hoop-Axis*3.5;
        M.A[Guard].P=Hoop-Axis*4.1;
        if (Scenario==1) M.A[Guard].P=Hoop-Axis*2; // too far to cover shooter
        if (Scenario==2) M.Selected=Guard;
        if (Scenario==3) M.A[Guard].Stun=.3f;
        PlanTeam(M,M);
        TestEqual(TEXT("Only a safe two-way AI exchange earns the call"),
            M.Audit.Trio.InteriorCaller,Scenario==0 ? Big : -1);
        if (Scenario==0)
        {
            const float Started=M.Audit.Trio.InteriorAt;
            M.Live+=.1f;
            PlanTeam(M,M);
            TestTrue(TEXT("Pair covers both marks and does not repeat the call"),
                M.A[Big].Mark==Inside && M.A[Inside].Mark==Big &&
                M.A[Guard].Mark==Outside && M.A[Outside].Mark==Guard &&
                M.Audit.Trio.InteriorAt==Started);
        }
    }
    return true;
}

CORE_TEST(FFloorBalanceTest, "T3.Policy.Transition.FloorBalance")
bool FFloorBalanceTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0, 1})
    for (bool Human : {false, true})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true);
        M.ConfigureQuickMatch();
        const int H = M.First(Side), High = H + Size - 1;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        M.Gain(H);
        M.Id = 2;
        M.Live = 10;
        M.Phase = EPlay::Shot;
        M.Duration = 1;
        M.ReboundSpot = Rim - In;
        for (int J : M.TeamPlayers(Side))
            M.A[J].P = Rim - In * (J == High ? 7 : J == H ? 2 : 4);
        if (Human)
        {
            M.Human = Side;
            M.Selected = High;
        }
        PlanTeam(M, M);
        const int Back = M.Audit.Trio.Safety;
        TestEqual(TEXT("Farthest available AI waits back"), Back, Human ? H + 1 : High);
        if (!M.IsPlayer(Back)) continue;
        Board(M, FPlanRead(M, Back));
        TestTrue(TEXT("Cover the outlet instead of following the shot"),
            M.A[Back].Route == ERoute::Outlet && (M.Plans[Back].Target | In) <= 0);
        M.Phase = EPlay::Loose;
        M.A[Back].P = M.ReboundSpot;
        PlanTeam(M, M);
        TestEqual(TEXT("The safety stays assigned through the carom"), M.Audit.Trio.Safety, Back);
        M.A[Back].Sealed = true;
        M.RimHit = true;
        M.Gain(M.First(1 - Side));
        TestTrue(TEXT("Defensive board clears seals and starts a live stop"),
            !M.A[Back].Sealed && M.AfterLiveStop(M.T.Pass.OutletWindowS));
        PlanTeam(M, M);
        TestEqual(TEXT("No old shot role on the next possession"), M.Audit.Trio.Safety, -1);
        M.Phase = Human ? EPlay::Dunk : EPlay::Shot;
        M.Gain(H);
        TestTrue(TEXT("Secured counter without a loose frame counts as a stop"),
            M.AfterLiveStop(M.T.Pass.OutletWindowS));
        M.Restart(1 - Side, false, true);
        M.Gain(M.PassReceiver);
        TestFalse(TEXT("A made-basket inbound never grants a transition window"),
            M.AfterLiveStop(M.T.Pass.OutletWindowS));
    }
    return true;
}

CORE_TEST(FTransitionCoverageTest, "T3.Policy.Transition.Coverage")
bool FTransitionCoverageTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0, 1})
    for (int Scenario : {0, 1, 2, 3, 4})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true);
        M.ConfigureQuickMatch();
        const int H = M.First(Side), D = M.First(1 - Side), Big = D + Size - 1;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        M.Gain(H);
        M.Id = 2;
        M.Live = 10;
        M.Clock = M.T.Possession;
        M.Transition = Scenario == 1 ? -1 : M.Live;
        for (int J : M.Players())
        {
            auto &P = M.A[J];
            P.Cancel();
            P.Velocity = {};
            P.Fuel = M.T.MaxTurbo;
            P.Face = M.TeamOf(J) == Side ? In : -In;
            P.P = In * -4 + V2(0, 2 * (J % Size));
            M.Data[J].Steal = J == Big ? 95 : 40;
        }
        M.A[H].P = {};
        // A high Guard rating or a made basket must not displace the
        // earliest arrival. Keep the safety home when a human controls D.
        M.A[D].P = In * 3 + V2(0, .5);
        M.A[Big].P = -In * 2;
        M.A[H].Caught = 0;
        if (Scenario == 2)
        {
            M.A[H+1].P = Spot(M, M.T.Partner.SpotsMCorner, 1);
            M.Data[H+1].Range = 60;
            M.Data[H+2].Range = 95;
        }
        if (Scenario == 3) M.Selected = D;
        PlanTeam(M, M);
        auto &Call = M.Audit.Trio;
        const float Dt = 1 / M.T.Verification.SimulationHz;
        TestTrue(TEXT("Every change retreats with a CPU anchor"), Call.Retreating &&
            Call.Protector == (Scenario == 3 ? Big : D));
        if (Scenario == 2)
            TestTrue(TEXT("Cover the corner first"), Call.Shooter == H+1 &&
                M.A[H+1].Mark != D && M.A[H+1].Mark != Call.Stopper);
        for (int J : M.TeamPlayers(1 - Side))
        {
            if (J == M.Selected)
            {
                TestTrue(TEXT("No automated stick on human"), M.Steer(J, Dt).Move.IsNearlyZero());
                continue;
            }
            auto &N = M.Plans[J];
            N.Id = M.Id;
            N.Owner = H;
            N.Selected = M.Selected;
            N.Phase = M.Phase;
            Guard(M, FPlanRead(M, J), Dt);
            if (Scenario == 4) M.A[J].Fuel = .5f * M.T.SprintCost * Dt;
            TestTrue(TEXT("Sprint even below the normal reserve"), N.Urgent && M.Steer(J, Dt).Turbo);
            if (J == Call.Protector)
                TestTrue(TEXT("The unchallenged safety stages at the free throw line"),
                    N.Target.Equals(In*(M.T.Length*.5-4.6),.01));
            else if (J == Call.Stopper)
                TestTrue(TEXT("Meet the ball above the paint"), Gap(N.Target, Rim) >= M.DunkLimits.RimAttackM &&
                    Gap(N.Target, Rim) <= M.ThreeLine() + .01);
            M.A[J].Fuel = 0;
            TestFalse(TEXT("No free sprint"), M.Steer(J, Dt).Turbo);
        }
        M.Live += 4;
        M.A[H].Velocity = In * M.Speed(H, true);
        PlanTeam(M, M);
        TestTrue(TEXT("A long push gets no timeout"), Call.Retreating);
        M.Selected = -1;
        M.A[H].Caught = M.T.Partner.HipTimeS;
        M.A[H].Velocity = {};
        for (int K = 0; K < Size; ++K)
        {
            M.A[H + K].P = Rim - In * M.T.Defense.HelpInM + V2(0, K * 2);
            M.A[Big - K].P = M.A[H + K].P + In;
        }
        PlanTeam(M, M);
        TestFalse(TEXT("Settled offense ends retreat"), Call.Retreating);
        for (int K = 0; K < Size; ++K)
            TestTrue(TEXT("Nearest reciprocal pickup"), M.A[H + K].Mark == Big - K && M.A[Big - K].Mark == H + K);
    }
    return true;
}

CORE_TEST(FTrioCoverageTest, "T3.Policy.Three.RotateAndRelease")
bool FTrioCoverageTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 119, nullptr, 180, true);
    M.ConfigureQuickMatch();
    M.Gain(5);
    M.Live = 6;
    M.Clock = 10;
    const V2 Hoop = M.Rim(M.Team);
    M.A[5].P = Hoop + V2(3, 0);
    M.A[4].P = Hoop + V2(5, 5);
    M.A[3].P = Hoop + V2(5, -5);
    for (int J : M.Opponents(5))
        M.A[J].P = Hoop + V2(6, (J - 1) * 4.);
    FMatch V = M;
    PlanTeam(M, V);
    V.Live += .35f;
    PlanTeam(M, V);
    const auto &Help = V.Audit.Help;
    TestTrue(TEXT("One helper inherits the ball after a lost hip"),
             Help.HelpedDrive && Help.Vacated >= 0 && Help.Helper >= 0 && V.A[5].Mark == Help.Helper);
    for (int I : V.TeamPlayers(0))
        TestTrue(TEXT("No abandoned shooter"), V.A[V.A[I].Mark].Mark == I);
    V.Clock = 1;
    const int Seed = V.Rand.GetCurrentSeed();
    Attack(M, FPlanRead(V, 5));
    TestTrue(TEXT("Late possession commits instead of another pass"),
             M.Plans[5].Edge.Shoot && M.Plans[5].Hold <= V.Clock && !M.Plans[5].Edge.Pass);
    TestEqual(TEXT("Planning consumes no live draw"), V.Rand.GetCurrentSeed(), Seed);
    // At the end of regulation the same short deadline is a game decision.
    V.Time = 1;
    V.Clock = 8;
    V.Score[1] = 2;
    M.Plans[5] = {};
    Attack(M, FPlanRead(V, 5));
    TestFalse(TEXT("Protect a lead at the horn"), M.Plans[5].Edge.Shoot);
    V.Score[1] = 0;
    V.Score[0] = 5;
    V.A[5].P = V2::ZeroVector;
    M.Plans[5] = {};
    Attack(M, FPlanRead(V, 5));
    TestFalse(TEXT("Do not heave from midcourt down two scores"), M.Plans[5].Edge.Shoot);
    V.A[5].P = Hoop + V2(3, 0);
    V.Time = M.Time;
    V.Phase = EPlay::Shot;
    V.Duration = V.T.ShotTime;
    V.ReboundSpot = Hoop;
    V.Origin = V.A[5].P;
    V.Goal = Hoop;
    for (int J : V.TeamPlayers(0))
    {
        Board(M, FPlanRead(V, J));
        TestTrue(TEXT("All defenders read the glass"), M.A[J].Route == ERoute::Box);
    }
    return true;
}

CORE_TEST(FTrioReadsTest, "T3.Policy.Three.TagOrStay")
bool FTrioReadsTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch Base;
    Base.Start(-1, 119, nullptr, 180, true);
    Base.ConfigureQuickMatch();
    int Reads = 0, Recoveries = 0;
    for (int Trial = 0; Trial < 20; ++Trial)
    {
        FMatch M = Base;
        const int Team = (Trial / 2) % 2;
        const int H = M.First(Team) + Trial % 3;
        M.Gain(H);
        M.Live = 6;
        M.Clock = M.T.Possession - 6;
        const V2 Hoop = M.Rim(Team), In = Unit(Hoop);
        const V2 Side(0, Trial % 4 < 2 ? 1. : -1.);
        const auto Pair = M.Teammates(H), Guards = M.Opponents(H);
        const int Big = Pair[Trial % 2], Wing = Pair[1 - Trial % 2];
        M.Data[Big].Power = M.Data[Big].Finish = 95;
        M.Data[Big].Range = M.Data[Big].Handle = 50;
        M.Data[Wing].Range = M.Data[Wing].Handle = 95;
        M.Data[Wing].Power = M.Data[Wing].Finish = 50;
        M.A[H].P = Hoop - In * (6.5 + .05 * (Trial % 5));
        M.A[Big].P = Hoop - In * 2. - Side * 1.5;
        M.A[Wing].P = Hoop - In + Side * 6.;
        const bool Tag = (Trial % 2) == 0;
        const int Covered = Tag ? Big : Wing;
        for (int J : Guards)
            M.A[J].P = M.A[H].P - In * (J + 2.);
        M.A[Guards[2]].P = FMath::Lerp(M.A[H].P, M.A[Covered].P, .8);
        M.A[Guards[2]].Face = Unit(M.A[H].P - M.A[Covered].P);
        for (int J : M.Players())
            M.A[J].Prev = M.A[J].P;
        PlanTeam(M, M);
        Attack(M, FPlanRead(M, H));
        const auto &C = M.Plans[H].Edge;
        Reads += C.Pass && C.PassTarget == (Tag ? Wing : Big);

        M.A[H].P = Hoop - In * 3.;
        M.A[Guards[0]].P = Hoop - In * 5.;
        M.A[Guards[1]].P = Hoop - In * 6. + Side * 4.;
        M.A[Guards[2]].P = Hoop - In * 6. - Side * 4.;
        PlanTeam(M, M);
        M.Live += .35f;
        PlanTeam(M, M);
        int Helpers = 0;
        for (int J : Guards)
        {
            Guard(M, FPlanRead(M, J), 1 / M.T.Decision.Hz);
            Helpers += M.A[J].Route == ERoute::Help;
            TestTrue(TEXT("Rotation retains reciprocal marks"), M.A[M.A[J].Mark].Mark == J);
        }
        TestTrue(TEXT("Never two helpers"), Helpers <= 1);
        M.Phase = EPlay::Pass;
        M.PassReceiver = Wing;
        M.Goal = M.A[Wing].P;
        M.Origin = M.A[H].P;
        M.Duration = .4f;
        M.Elapsed = .35f;
        PlanTeam(M, M);
        const int Close = M.A[Wing].Mark;
        Guard(M, FPlanRead(M, Close), 1 / M.T.Decision.Hz);
        Recoveries += Helpers == 1 && M.A[Close].Route == ERoute::Closeout && M.Plans[Close].Urgent;
    }
    AddInfo(FString::Printf(TEXT("Tag/stay %d/20, single help and recovery %d/20"), Reads, Recoveries));
    TestTrue(TEXT("Find the open pocket or corner"), Reads >= 16);
    TestTrue(TEXT("Rotate once and close out"), Recoveries >= 16);
    return true;
}
