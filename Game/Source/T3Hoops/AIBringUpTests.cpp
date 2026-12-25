#include "Scouting.h"
#include "SetBook.h"
#include "SetPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
const FName BringUpSix[] = {"val_kovacs","saran_batbayar","nadege_pierre_louis",
                            "soraia_vance","camille_laurent","amara_okafor"};

void StartBringUp(FMatch &M)
{
    M.Start(-1, 42, BringUpSix, 180, true, FString(), 3);
    M.ConfigureQuickMatch();
    M.T.Possession = M.Clock = 12.f;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBringUpReadTest, "T3.Policy.Transition.BringUp",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBringUpReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    {
        FMatch M;
        StartBringUp(M);
        const int I = M.First(Side), W = I+1, Big = I+2, D = M.First(1-Side);
        const V2 Rim = M.Rim(Side), In = Unit(Rim), Lateral = Across(In);
        M.Gain(I);
        M.Live = 10;
        M.Time = 100;
        M.Transition = -100;
        auto Place = [&](int J, V2 At) {
            auto &P = M.A[J];
            P.Cancel();
            P.P = P.Prev = At;
            P.Face = In;
            P.Velocity = {};
            P.Fuel = M.T.MaxTurbo;
        };
        for (int J : M.RivalOrder(I)) Place(J, Rim + Lateral * (J-D-1));
        Place(I, -In * 6.5);
        Place(W, In * 4.5 - Lateral * 3.);
        Place(Big, -In * 8.);
        M.Ball = M.A[I].P;
        auto &N = M.Plans[I];
        N.Id = M.Id;
        N.Owner = I;
        N.Phase = M.Phase;
        N.Selected = M.Selected;
        N.Target = Rim;
        for (auto &Q : N.Seen) Q.P = Rim;
        const auto Jog = M.Steer(I, 1.f/60);
        TestTrue(TEXT("A settled defense allows a full jog without a sprint debit"),
                 !Jog.Turbo && (Jog.Move | In) > .98);
        M.Transition = M.Live;
        N.Run = N.Urgent = true;
        const auto Burst = M.Steer(I, 1.f/60);
        TestTrue(TEXT("Transition keeps its urgent sprint"), Burst.Turbo && (Burst.Move | In) > .98);
        M.Transition = -100;
        auto &Call = M.Audit.Trio;
        Call.Id = M.Id;
        Call.Started = M.Live;
        Call.Handler = I;
        Call.Wing = W;
        Call.Roller = Big;
        M.Audit.Set.Forced = 0;
        Place(I, -In * .4);
        UpdateSet(M, M);
        TestTrue(TEXT("Inside radial entry range but still in the backcourt"), M.Audit.Set.Phase < 0);
        Place(I, Rim - In * Book::Top.Spot.Depth);
        UpdateSet(M, M);
        TestEqual(TEXT("Frontcourt starts formation"), M.Audit.Set.Phase, 0);
        M.Live += Book::SettleS + .01f;
        UpdateSet(M, M);
        TestEqual(TEXT("Begin the entry with the post runner still trailing"), M.Audit.Set.Phase, 1);

        Place(I, -In * 2.);
        Place(D, M.A[I].P + Lateral * 1.5);
        M.A[D].Lock = 2;
        M.A[I].Face = Unit(M.A[W].P - M.A[I].P);
        M.Ball = M.A[I].P;
        FCommands Pass;
        TestTrue(TEXT("An open forward runner beats dribbling against a press"),
                 PassAheadUnderPressure(FPlanRead(M,I), Pass) && Pass.Pass && Pass.PassTarget == W);
        Place(W, -In * 4.);
        TestFalse(TEXT("An open trailer does not qualify"), PassAheadUnderPressure(FPlanRead(M,I), Pass));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpeningPaceTest, "T3.Policy.Transition.OpeningPace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOpeningPaceTest::RunTest(const FString &)
{
    FMatch M;
    StartBringUp(M);
    M.Harness = true;
    const auto &B = M.Audit.BringUpAudit;
    // Follow the real tip and any relay. Do not credit an early turnover
    // or a pass still in flight as a frontcourt action.
    for (int Frame = 0; Frame < 16*60 && M.Id <= 1 && !B.Done; ++Frame)
        M.Step(1.f/60, {});
    TestTrue(TEXT("The first possession crosses by four seconds"),
             B.Trip == 1 && B.Inbound && B.Cross >= B.Start && B.Cross - B.Start <= 4.f);
    TestTrue(TEXT("First action by seven seconds with time to finish"),
             B.Done && M.Live - B.Start <= 7.f && M.Clock > M.T.Shot.BestLookByS);
    return true;
}
#endif
