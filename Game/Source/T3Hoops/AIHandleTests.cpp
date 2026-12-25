#include "AIHandle.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
void HandleCourt(FMatch &M, int Side, float Range)
{
    M.Start(-1,119,nullptr,180,true,FString(),3);
    M.ConfigureQuickMatch();
    const int I = M.First(Side), J = M.First(1 - Side);
    M.Gain(I);
    M.Phase = EPlay::Carry;
    M.Audit.Seed = 119;
    M.Live = 12;
    M.Clock = 10;
    M.Time = 120;
    M.Transition = -100;
    const V2 In = HoopsAI::Unit(M.Rim(Side));
    for (int K : M.Players())
    {
        auto &P = M.A[K];
        P.Cancel();
        P.P = M.Rim(1 - Side) + V2(0,K-3);
        P.Velocity = {};
        P.Face = M.TeamOf(K) == Side ? In : -In;
        P.Mark = (K + 3) % 6;
        P.Meter = 0;
        P.Fuel = 90;
        P.Used = M.Id;
        if (M.IsTeammate(I,K)) P.Lock = M.Clock;
    }
    auto &H = M.A[I];
    H.P = M.Rim(Side) - In * Range;
    H.Caught = .3f;
    H.Left = H.StepBackCard = false;
    H.Exposed = H.Shield = H.ReadTimer = 0;
    H.LastCross = -100;
    M.Passer = I+1;
    M.A[J].P = H.P + In * 1.4;
    M.A[J].Plant = M.T.PlantTime;
    M.Data[I].Handle = 90;
    M.Data[I].ReplacesMove.Reset();
    M.Data[J].Power = 40;
    M.Ball = H.P;
    auto &N = M.Plans[I];
    N = {};
    N.Id = M.Id;
    N.Owner = I;
    N.Phase = M.Phase;
    N.Selected = M.Selected;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHandleSpotChoiceTest,"T3.Policy.Handle.SpotChoice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHandleSpotChoiceTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using namespace SigMoves;
    for (int Side : {0,1})
    {
        FMatch Court;
        HandleCourt(Court, Side, 6);
        const int I = Court.Owner;
        const V2 In = Unit(Court.Rim(Side));
        for (double Range : {1.0, 2.75, 3.0})
        {
            FMatch M = Court;
            M.A[I].P = M.Rim(Side) - In * Range;
            M.A[M.A[I].Mark].P = M.A[I].P + In;
            FIntent Plan;
            TestFalse(TEXT("No perimeter flick inside the rim band"),Dribble(FPlanRead(M,I),Plan,{},{}));
            TestTrue(TEXT("No hidden stick command"),Plan.Edge.Flick.IsNearlyZero() && !Plan.Edge.Pick);
        }
        {
            FMatch M = Court;
            auto &N = M.Plans[I];
            const FPlanRead Read(M,I);
            TestTrue(TEXT("A first size-up is available"), Dribble(Read,N,{},{}));
            RecordHandle(M,Read,N.Edge);
            const float Until = N.NextSizeUp;
            TestTrue(TEXT("The pause is one to 1.8 seconds"), Until >= M.Live+1 && Until <= M.Live+1.8f);
            N.Edge = {};
            // Check the timing independently of per-touch move caps and variety.
            N.Crosses = 0;
            M.A[I].MoveLedger = {};
            M.Live = Until - .05f;
            TestFalse(TEXT("Do not chain another size-up after the stick resets"), Dribble(Read,N,{},{}));
            TestTrue(TEXT("No second move or reroll"), N.Edge.Flick.IsNearlyZero() && N.NextSizeUp == Until);
            M.Live = Until;
            TestTrue(TEXT("Another size-up can be priced after the pause"), Dribble(Read,N,{},{}));
        }
        const int Seed = Court.Rand.GetCurrentSeed();
        constexpr int K = FMoveLedger::Keys;
        int Counts[K]{};
        int Accepted = 0, Peak = 0;
        for (int Trial=0;Trial<60;++Trial)
        {
            FIntent Plan;
            Court.Id++;
            const FPlanRead R(Court,I);
            if (!Dribble(R,Plan,{},{})) break;
            const auto &C = Plan.Edge;
            const int Key = FMoveLedger::Key(C.ContextFamily,C.Take);
            TestTrue(TEXT("Use the shared B or LT+B path"),C.Pick && C.ContextFamily == EFamily::Dribble &&
                     C.Take != ETake::Auto && !C.Flick.IsNearlyZero());
            TestTrue(TEXT("Rotate equivalent safe exits"),Court.A[I].MoveLedger.Last != Key);
            const auto Before = Court.A[I].MoveLedger.Total;
            RecordHandle(Court,R,C);
            TestTrue(TEXT("A single commitment"),Court.A[I].MoveLedger.Total == Before+1);
            FMatch Actual = Court;
            Actual.Act(I,C,1.f/Court.T.Verification.SimulationHz);
            TestTrue(TEXT("Move accepted by gameplay"),Actual.A[I].CrossAge > 0 && !Actual.A[I].MoveClip.IsNone());
            ++Accepted;
            Peak = FMath::Max(Peak,++Counts[Key]);
        }
        TestEqual(TEXT("All planted-guard choices resolve"),Accepted,60);
        TestTrue(TEXT("No dominant handle on equivalent repeated reads"),Peak * 100 <= Accepted * 35);
        TestEqual(TEXT("No gameplay draw from planning"),Court.Rand.GetCurrentSeed(),Seed);
        UE_LOG(LogTemp,Display,TEXT("AI HANDLE_TEST side=%d spot=perimeter choices=%d peak=%d"),Side,Accepted,Peak);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHandlePostSequenceTest,"T3.Policy.Handle.PostSequence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHandlePostSequenceTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using namespace SigMoves;
    for (int Side : {0,1})
    {
        FMatch M;
        HandleCourt(M,Side,3.5f);
        const int I = M.Owner;
        auto &P = M.A[I];
        const V2 In = Unit(M.Rim(Side));
        P.Face = -In;
        P.ForwardRig = true;
        M.A[P.Mark].ForwardRig = false;
        M.Data[I].Power = 95;
        M.Data[I].Finish = 90;
        auto &N = M.Plans[I];
        const float Dt = 1.f / M.T.Verification.SimulationHz;
        const FPlanRead R(M,I);
        TestTrue(TEXT("Guarded block catch is a post read"),HandleSpot(R).Spot == ESpot::Post);
        TestTrue(TEXT("Big holds the post on a guarded feed"),PlayInterior(R,N) &&
            N.Edge.ContextFamily == EFamily::PostUp && N.Edge.Post);
        RecordHandle(M,R,N.Edge);
        M.Act(I,M.Steer(I,Dt),Dt);
        TestTrue(TEXT("Seal is active and armed"),P.Post.Active && P.Post.Armed);
        TestTrue(TEXT("Hold between planner ticks"),M.Steer(I,Dt).Post);
        const double Before = Gap(P.P,R.Hoop);
        bool Exited = false;
        for (int Tick=0;Tick<90 && !Exited;++Tick)
        {
            M.Live += Dt;
            if (Tick%3 == 0)
            {
                N.Edge = {};
                N.HoldPost = false;
                if (!PlayInterior(R,N)) break;
                Exited = N.Edge.ContextFamily != EFamily::None;
                RecordHandle(M,R,N.Edge);
            }
            M.Act(I,M.Steer(I,Dt),Dt);
        }
        TestTrue(TEXT("Back down then choose one exit"),Exited && Gap(P.P,R.Hoop) < Before && P.MoveLedger.Total == 2);
        TestTrue(TEXT("Exit actually starts"),P.Post.Drop || P.Post.Hook || P.CrossAge || P.Hold || P.Pose=="PumpFake");

        FMatch Fake;
        HandleCourt(Fake,Side,1.8f);
        auto &H = Fake.A[I];
        H.ForwardRig = false;
        Fake.A[H.Mark].ForwardRig = true;
        Fake.A[H.Mark].P = H.P + In;
        Fake.Data[I].Power = Fake.Data[I].Finish = 45;
        Fake.Data[H.Mark].Power = 90;
        Fake.Data[I].HeightInches = Fake.Data[H.Mark].HeightInches;
        auto &Plan = Fake.Plans[I];
        const FPlanRead Low(Fake,I);
        TestTrue(TEXT("Guarded rim catch sells a fake"),PlayInterior(Low,Plan) &&
            Plan.Edge.ContextFamily == EFamily::PumpFake);
        const int Attempts = Fake.Audit.Shots;
        Fake.Audit.Decision(Fake,I,Plan.Edge,Plan.Hold);
        TestEqual(TEXT("Fake is a tap in the decision audit"), Fake.Audit.Shots, Attempts);
        Fake.Act(I,Fake.Steer(I,Dt),Dt);
        TestTrue(TEXT("Use the live fake and bite path"),H.Pose=="PumpFake" && H.DeadDribble &&
            !H.Post.Active && !H.Committed && !H.Lay && PumpMark(Fake,true)==H.Mark);
        H.Lock = 0;
        Fake.Clock = Fake.T.Shot.DesperationBelowS;
        TestFalse(TEXT("Never spend the deadline on another setup"),PlayInterior(Low,Plan));
    }
    return true;
}
#endif
