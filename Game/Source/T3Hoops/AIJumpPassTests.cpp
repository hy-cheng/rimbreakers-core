#include "AIJumpPass.h"
#include "Scouting.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIJumpPassChoiceTest, "T3.Policy.DriveKick.JumpPass",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIJumpPassChoiceTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    for (int Slot : {1, 2})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), 3);
        M.ConfigureQuickMatch();
        const int I = M.First(Side), To = I + Slot, Other = I + 3 - Slot;
        M.Gain(I);
        M.Live = M.Clock = 7;
        M.Time = 100;
        M.Transition = -100;
        M.T.Pass.OopAppetite = 0;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        for (int J : M.Players())
        {
            auto &P = M.A[J];
            P.Cancel();
            P.Mark = (J + 3) % M.PlayerCount();
            P.P = P.Prev = M.Rim(1 - Side) + V2(0, J - M.First(1 - Side));
            P.Velocity = {};
            P.Face = M.TeamOf(J) == Side ? In : -In;
            P.Meter = 0;
            P.Fuel = M.T.MaxTurbo;
            M.Data[J].Range = 98;
            M.Data[J].Finish = 60;
        }
        auto &H = M.A[I];
        M.Data[I].StarArchetype = "Highflyer";
        M.Data[I].Finish = 20;
        M.Ball = H.P = H.Prev = Rim - In * 4.;
        H.Velocity = In * M.Speed(I);
        M.A[To].P = M.A[To].Prev = Rim - In * 3.5 + V2(0, 5.8);
        M.A[Other].P = M.A[Other].Prev = Rim - In * 3.5 + V2(0, -5.8);
        H.Face = Unit(M.A[To].P - H.P);
        auto &Guard = M.A[H.Mark];
        Guard.P = Guard.Prev = (H.P + M.A[Other].P) * .5;
        Guard.Face = Unit(H.P - Guard.P);
        auto &Helper = M.A[M.A[To].Mark];
        Helper.P = Helper.Prev = Rim;
        auto &Help = M.Audit.Help;
        Help = {};
        ReadJumpPass(M, M, I);
        H.Finish = EFinish::Lay;
        H.PressD = 4;
        H.Hold = .06f;
        H.Lean = In;
        TestTrue(TEXT("Legal rim pickup"), M.CanJumpPass(I));
        auto DecideTarget = [&]() {
            ReadJumpPass(M, M, I);
            return JumpPassTarget(M, I);
        };
        TestEqual(TEXT("No pass before help commits"), DecideTarget(), INDEX_NONE);
        Help.Id = M.Id;
        Help.Handler = I;
        Help.Helper = M.A[To].Mark;
        Help.Vacated = To;
        Help.Until = M.Live + 1;
        const auto Feed = FPlanRead(M,I).DeliveryTo(To, false, nullptr, M.JumpPassReleaseS());
        TestTrue(TEXT("Live graded arc option"), Feed.ExchangeLane && Feed.KickEV > 0);
        TestEqual(TEXT("New help leaves a better scoring wing"), DecideTarget(), To);
        M.Live += .01f;
        TestEqual(TEXT("No cached pass between decisions"), JumpPassTarget(M,I), INDEX_NONE);
        M.Clock = .35f;
        TestEqual(TEXT("Ball and catch release need time"), DecideTarget(), INDEX_NONE);
        M.Clock = 7;
        M.A[To].Down = 1;
        TestEqual(TEXT("Cannot throw to a fallen receiver"), DecideTarget(), INDEX_NONE);
        M.A[To].Down = 0;
        Helper.P = Helper.Prev = (H.P + M.A[To].P) * .5;
        Helper.Face = Unit(H.P - Helper.P);
        TestFalse(TEXT("Hand denies the flight"), FPlanRead(M,I).DeliveryTo(To,false,nullptr,M.JumpPassReleaseS()).ExchangeLane);
        TestEqual(TEXT("No pass through an occupied lane"), DecideTarget(), INDEX_NONE);
        Helper.P = Helper.Prev = Rim;
        H.Hold = 0;
        ReadJumpPass(M, M, I);
        H.Hold = .06f;
        TestEqual(TEXT("Pre-pickup rotation does not trigger a late kick"), DecideTarget(), INDEX_NONE);
        Help = {};
        H.Hold = 0;
        ReadJumpPass(M, M, I);
        H.Hold = .06f;
        Help.Id = M.Id;
        Help.Handler = I;
        Help.Helper = M.A[To].Mark;
        Help.Vacated = To;
        Help.Until = M.Live + 1;
        Helper.P = Helper.Prev = Guard.P = Guard.Prev = M.Rim(1 - Side);
        TestEqual(TEXT("Keep a clean rim"), DecideTarget(), INDEX_NONE);
        // The ball is in the air before a second public sample can see it.
        // The weak side is open, the helper is outside the static lane and
        // will arrive at the rim at contact. Never use a live defender pose.
        Helper.P = Helper.Prev = Rim - V2(0,4);
        Helper.Velocity = V2(0,4. / M.T.DunkTime);
        M.A[Other].Lock = M.Clock;
        const float Incoming = FPlanRead(M,I).HelpRisk(M.T.DunkTime,Help.Helper);
        TestTrue(TEXT("Approach costs less than a real block"),
            M.Open(I) && Incoming > 0 && Incoming < M.T.Shot.BlockRisk);
        Helper.Velocity *= -1;
        TestEqual(TEXT("Departing helper adds no second block charge"),
            FPlanRead(M,I).HelpRisk(M.T.DunkTime,Help.Helper),0.f);
        Helper.Velocity *= -1;
        M.Samples.Reset();
        M.Data[I].StarArchetype = "Scorer";
        M.Cpu[I] = true;
        M.NextRead = M.Live + M.T.Decision.PerceptionS;
        M.ObserveCourt(1.f / M.T.Verification.SimulationHz);
        M.Live = M.NextRead;
        M.Phase = EPlay::Dunk;
        M.DunkIndex = -1;
        M.Duration = M.T.DunkTime;
        M.Elapsed = 0;
        M.Origin = H.P;
        M.Goal = Rim;
        H.Finish = EFinish::Power;
        H.Hold = 0;
        M.Audit.JumpRead.At = -1;
        Helper.P = Helper.Prev = M.Rim(1-Side);
        Helper.Velocity = {};
        TestTrue(TEXT("Owner has a cancellable dunk"),M.CanJumpPass(I));
        M.ObserveCourt(1.f / M.T.Verification.SimulationHz);
        TestEqual(TEXT("Takeoff keeps the first scheduled decision"), M.Audit.JumpRead.At,M.Live);
        TestEqual(TEXT("Delayed closing helper beats the nominal dunk"),JumpPassTarget(M,I),To);
        M.Phase = EPlay::Shot;
        TestEqual(TEXT("No jump pass after release"), DecideTarget(), INDEX_NONE);

        // No help tag. The wing leaves her own shooter to intercept the
        // finish well outside ball pressure, before she crowds the pass.
        M.Phase = EPlay::Carry;
        Help = {};
        Helper.P = Helper.Prev = Rim + V2(0,4);
        Helper.Velocity = {};
        ReadJumpPass(M,M,I);
        M.Phase = EPlay::Dunk;
        Helper.Velocity = V2(0,4. / M.T.DunkTime);
        TestEqual(TEXT("Moving away is not a rotation"),DecideTarget(),INDEX_NONE);
        TestEqual(TEXT("No helper latched on retreat"),M.Audit.JumpRead.Helper,INDEX_NONE);
        Helper.Velocity *= -1;
        TestTrue(TEXT("Rotation starts outside ball pressure"),
            Gap(Helper.P,H.P) > M.T.Pass.PressureM && M.CanJumpPass(I));
        TestEqual(TEXT("A new rotation into the finish frees the far wing"),DecideTarget(),To);
        TestEqual(TEXT("Track the rotating defender"),M.Audit.JumpRead.Helper,M.A[To].Mark);
        M.Data[I].StarArchetype = "Highflyer";
        TestEqual(TEXT("Highflyer keeps dunk against a closing helper"),DecideTarget(),INDEX_NONE);
        M.Data[I].StarArchetype = "Scorer";
        Helper.P = Helper.Prev = (H.P + M.A[To].P) * .5;
        Helper.Velocity = {};
        Helper.Face = Unit(H.P - Helper.P);
        TestEqual(TEXT("An occupied flight still vetoes the jump throw"),DecideTarget(),INDEX_NONE);
    }
    return true;
}
#endif
