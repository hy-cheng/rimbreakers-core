#include "AIShotTiming.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIJumperTimingTest, "T3.Policy.Jumper.Timing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAIJumperTimingTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FLayupTiming Timing;
    TestTrue(TEXT("Range endpoints and midpoint are in seconds"),
        FMath::IsNearlyEqual(Timing.Spread(0), .21f) && FMath::IsNearlyEqual(Timing.Spread(70), .0875f) &&
        FMath::IsNearlyEqual(Timing.Spread(100), .035f));

    constexpr float Dt = 1.f / 60;
    for (int I : {0, 3})
    {
        FMatch M;
        M.Start(-1, 73, nullptr, 180, true, TEXT("Solstice"), 3);
        M.Gain(I);
        M.Live = 1;
        M.Clock = 10;
        M.Data[I].Range = 70;
        auto &P = M.A[I];
        P.P = M.Rim(M.Team) * .5;
        for (int J : M.Opponents(I))
            M.A[J].P = -P.P;
        P.Finish = EFinish::Jumper;
        const auto W = ShotOpenness::Windows(M, I, ShotOpenness::Read(M, I, P.P, P.Finish));
        const auto MakeSeed = M.Rand.GetCurrentSeed(), LaySeed = M.LayRolls.GetCurrentSeed();
        int Early = 0, Late = 0, Green = 0;
        constexpr int N = 512;
        for (int Shot = 0; Shot < N; ++Shot)
        {
            P.Hold = 0;
            M.Steer(I, Dt);
            P.Hold = UE_SMALL_NUMBER;
            M.Plans[I].Hold = W.TargetS;
            M.Steer(I, Dt);
            const float Aim = M.Audit.JumperAim;
            const float Offset = Aim - W.TargetS;
            Early += Offset < 0;
            Late += Offset > 0;
            Green += FMath::Abs(Offset) <= W.GreenS;
            if (FMath::Abs(Offset) > .08751f)
                return TestTrue(TEXT("No draw outside the Range spread"), false);
            P.Hold = Aim - Dt * 1.5f;
            const auto Before = M.Steer(I, Dt);
            P.Hold += Dt;
            const auto After = M.Steer(I, Dt);
            if (Before.Release || !After.Release || !After.SpecialUp || M.Audit.JumperAim != Aim)
                return TestTrue(TEXT("One fixed aim until the button crosses the threshold"), false);
        }
        TestTrue(TEXT("Both signs and the live green fraction"), Early > N * .4f && Late > N * .4f &&
            FMath::Abs(float(Green) / N - FMath::Min(1.f, W.GreenS / .0875f)) < .08f);
        TestTrue(TEXT("One independent draw per hold, no gameplay or layup draw"),
            M.Audit.JumperAttempts == N && M.Rand.GetCurrentSeed() == MakeSeed && M.LayRolls.GetCurrentSeed() == LaySeed);
        UE_LOG(LogTemp, Display, TEXT("AI JUMPER size=3 actor=%d range=70 earlySide=%d lateSide=%d green=%d/%d width=%.4f"),
            I, Early, Late, Green, N, W.GreenS);

        // Execute a real button press, hold and release through the shared shot rules.
        P.Hold = 0;
        M.Steer(I, Dt);
        FCommands Press;
        Press.Shoot = true;
        M.Act(I, Press, Dt);
        TestTrue(TEXT("Ordinary jumper starts"), P.ShotCue() == EShotCue::Jumper);
        float Release = 0;
        for (int Tick = 0; Tick < 90 && M.Phase == EPlay::Carry; ++Tick)
        {
            const auto C = M.Steer(I, Dt);
            if (C.Release)
                Release = P.Hold + Dt;
            M.Act(I, C, Dt);
        }
        TestTrue(TEXT("Actual release lands on the first eligible tick"), M.Phase == EPlay::Shot &&
            Release >= M.Audit.JumperAim - .0001f && Release < M.Audit.JumperAim + Dt);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIJumperControlsTest, "T3.Policy.Jumper.Controls",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAIJumperControlsTest::RunTest(const FString &)
{
    constexpr float Dt = 1.f / 60;
    FMatch M;
    M.Start(-1, 119, nullptr, 180, true, TEXT("Solstice"), 3);
    M.Gain(0);
    M.Live = 1;
    M.Clock = 10;
    auto &P = M.A[0];
    P.Hold = Dt;
    M.Selected = 0;
    M.Steer(0, Dt);
    M.Selected = -1;
    M.Plans[0].FollowFake = true;
    M.Plans[0].Hold = 2 * Dt;
    TestTrue(TEXT("An intentional tap stays a fake"), M.Steer(0, Dt).Release);
    M.Plans[0].FollowFake = false;
    P.Finish = EFinish::Power;
    M.Steer(0, Dt);
    P.Finish = EFinish::Lay;
    P.Lay = Dt;
    P.LayAim = 2 * Dt;
    P.LayElapsed = Dt;
    TestTrue(TEXT("Layup follows the layup aim"), M.Steer(0, Dt).Release);
    TestTrue(TEXT("Human, fake, dunk and layup consume no jumper draws"), M.Audit.JumperAttempts == 0);
    {
        FMatch Catch = M;
        auto &Receiver = Catch.A[0];
        Receiver.Cancel();
        Catch.Passer = 1;
        Receiver.Caught = Dt;
        Receiver.LastCross = -100;
        Receiver.Finish = EFinish::Jumper;
        Receiver.Hold = Dt;
        Catch.Plans[0].Hold = Catch.T.ReadTime;
        const auto W = ShotOpenness::Windows(Catch,0,ShotOpenness::Read(Catch,0,Receiver.P,Receiver.Finish));
        const float Spread = Catch.LayTiming.Spread(Catch.Data[0].Range);
        TestFalse(TEXT("No forced minimum release on a clean catch"), HoopsAI::ReleaseJumper(Catch,0,Dt));
        const float Draw = Catch.Audit.JumperAim;
        TestTrue(TEXT("Live hold uses normal seeded error"), FMath::Abs(Draw-W.TargetS) <= Spread+.0001f);
        HoopsAI::ReleaseJumper(Catch,0,Dt);
        TestTrue(TEXT("Catch consumes one timing roll"), Catch.Audit.JumperAttempts==1 && Draw==Catch.Audit.JumperAim);
    }
    P.Cancel();
    M.Data[0].Range = 100;
    for (EFinish K : {EFinish::Jumper, EFinish::Fade, EFinish::StepBack})
    {
        P.Finish = K;
        P.ReadTimer = K == EFinish::Jumper ? 1.f : 0.f;
        P.Hold = 0;
        M.Steer(0, Dt);
        P.Hold = Dt;
        M.Clock = 10;
        const auto W = ShotOpenness::Windows(M, 0, ShotOpenness::Read(M, 0, P.P, K));
        M.Plans[0].Hold = W.TargetS;
        const uint32 Count = M.Audit.JumperAttempts;
        M.Steer(0, Dt);
        const float Aim = M.Audit.JumperAim;
        TestTrue(TEXT("Use the current target, including Second Sight"), FMath::Abs(Aim - W.TargetS) <= .03501f);
        M.Audit.JumperAttempts = Count;
        M.Audit.JumperAim = 0;
        M.Steer(0, Dt * .5f);
        TestEqual(TEXT("Same seed and attempt at a different frame rate"), M.Audit.JumperAim, Aim);
        M.Clock = Dt;
        TestFalse(TEXT("Never release before commitment"), M.Steer(0, Dt).Release);
        P.Hold = M.T.ReadTime;
        TestTrue(TEXT("Beat the horn"), M.Steer(0, Dt).Release);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIJumperValueTest, "T3.Policy.Jumper.ExpectedValue",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAIJumperValueTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1, 73, nullptr, 180, true, TEXT("Solstice"), 3);
    M.Gain(0);
    M.Data[0].Range = 55;
    M.Data[0].Finish = 95;
    const auto Seed = M.Rand.GetCurrentSeed();
    constexpr int Samples = 1024;
    for (float Range : {2.75f, 6.f})
    for (float Contest : {0.f, 1.f, 1.4f})
    {
        const V2 At = M.Rim(0) - V2(Range, 0);
        ShotOpenness::FRead Open;
        Open.Team = Contest;
        Open.WideOpen = Contest == 0;
        const auto W = ShotOpenness::Windows(M, 0, Open, Range);
        for (float Latest : {M.T.ReadTime, W.TargetS - .06f, M.ShotLimit(0)})
        {
            const float Aim = FMath::Min(Latest, W.TargetS);
            const auto EV = ExpectedJumper(M, 0, At, EFinish::Jumper, Open, Aim, Latest, false);
            double Total = 0;
            for (int K = 0; K < Samples; ++K)
            {
                const float Error = M.LayTiming.Spread(55) * ((K + .5f) * 2 / Samples - 1);
                const float Hold = FMath::Clamp(Aim + Error, M.T.ReadTime, Latest);
                Total += M.Grade(0, At, EFinish::Jumper, Hold, 0, false, false, &Open).Pct;
            }
            TestTrue(TEXT("Expected percentage matches the actual clamped shot roll"),
                FMath::Abs(Total / Samples - EV.Pct) < .05);
        }
    }
    TestTrue(TEXT("Forecast cannot learn or advance release draws"),
        M.Rand.GetCurrentSeed() == Seed && !M.Audit.JumperAttempts && !M.Audit.JumperAim);
    for (bool Floater : {false, true})
    {
        auto &P = M.A[0];
        P.Cancel();
        M.Steer(0, 1.f / 60);
        P.Finish = EFinish::Jumper;
        P.FloatShot = Floater;
        P.Comet = !Floater;
        P.Hold = 1.f / 60;
        M.Clock = 10;
        const uint32 Before = M.Audit.JumperAttempts;
        M.Steer(0, 1.f / 60);
        P.Hold = M.Audit.JumperAim - 1.f / 60;
        const auto C = M.Steer(0, 1.f / 60);
        TestTrue(TEXT("Bank and floater release with the skill button"),
            C.SpecialUp && C.Release && M.Audit.JumperAttempts == Before + 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIJumperPressureTest, "T3.Policy.Jumper.PlayerDefense",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAIJumperPressureTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(1,119,nullptr,180,false,TEXT("Solstice"),3);
    M.Gain(0);
    M.Live = 10;
    M.Clock = 12;
    M.Data[0].Range = 88;
    auto &P = M.A[0];
    P.P = M.Rim(0) * .5;
    P.Hold = 1.f / 60;
    for (int J : M.Opponents(0))
        M.A[J].P = -P.P;
    auto &D = M.A[3];
    D.Face = V2(-1,0);
    constexpr int N = 4096;
    for (float Gap : {4.f, 1.94f, 1.38f, .8f, .6f})
    {
        D.P = P.P + V2(Gap,0);
        P.Finish = Gap < .7f ? EFinish::Fade : EFinish::Jumper;
        const auto Open = ShotOpenness::Read(M,0,P.P,P.Finish);
        const auto W = ShotOpenness::Windows(M,0,Open);
        M.Plans[0].Hold = W.TargetS;
        const auto EV = ExpectedJumper(M,0,P.P,P.Finish,Open,W.TargetS,M.ShotLimit(0),false);
        double Before = 0, After = 0;
        int Red = 0;
        M.Audit.JumperAttempts = 0;
        for (int K = 0; K < N; ++K)
        {
            M.Audit.JumperAim = 0;
            ReleaseJumper(M,0,P.Hold);
            auto GradeAtTick = [&](float Aim)
            {
                const float Hold = FMath::CeilToFloat((Aim - .0001f) * 60) / 60;
                return M.Grade(0,P.P,P.Finish,Hold,0,false,false,&Open);
            };
            Before += GradeAtTick(M.Audit.JumperBase).Pct;
            const auto G = GradeAtTick(M.Audit.JumperAim);
            After += G.Pct;
            Red += G.Band == FShotGrade::EBand::Early || G.Band == FShotGrade::EBand::Late;
        }
        Before /= N;
        After /= N;
        UE_LOG(LogTemp,Display,TEXT("CPU PRESSURE n=%d range=88 c=%.3f fade=%d before=%.2f after=%.2f red=%d ev=%.2f"),
            N,Open.Team,int(P.Finish==EFinish::Fade),Before,After,Red,EV.Pct);
        TestTrue(TEXT("Planner matches 60 Hz sampled release chances"), FMath::Abs(After-EV.Pct)<1.);
        if (Gap > 3)
            TestTrue(TEXT("Open shooters retain every clean look"), Open.WideOpen && Before==After && !Red);
        else if (Gap > 1.5f)
            TestTrue(TEXT("Light pressure costs some greens"), Open.Team>0 && Open.Team<.5f && After<Before && After>Before-6);
        else
            TestTrue(TEXT("Tough shots risk red timing"), Open.Team>=.5f && Red>N/4 && After<Before-6);
    }
    const float FadeAim = M.Audit.JumperAim;
    P.Finish = EFinish::Jumper;
    ReleaseJumper(M,0,P.Hold);
    TestTrue(TEXT("Fading increases error on the same draw"),
        FMath::Abs(FadeAim-M.Audit.JumperBase)>FMath::Abs(M.Audit.JumperAim-M.Audit.JumperBase));
    D.P = -P.P;
    ReleaseJumper(M,0,P.Hold);
    TestTrue(TEXT("Earned space restores original aim without reroll"), M.Audit.JumperAim==M.Audit.JumperBase &&
        M.Audit.JumperAttempts==N);
    D.P = P.P + V2(.8,0);
    M.LocalTeams = true;
    for (int I=0; I<6; ++I) M.Cpu[I]=true;
    M.Cpu[4]=false;
    ReleaseJumper(M,0,P.Hold);
    TestTrue(TEXT("Local defender closeout affects the same attempt"), M.Audit.JumperAim!=M.Audit.JumperBase);
    P.LaySpan = .8f;
    P.LayAim = P.LaySpan*M.LayTiming.Peak - .03f;
    TestTrue(TEXT("Contested layup widens early error"), LayReleaseAim(M,0)<P.LayAim);
    M.Cpu[4]=true;
    TestEqual(TEXT("CPU-only layups keep original timing"), LayReleaseAim(M,0),P.LayAim);
    M.Cpu[0]=M.Cpu[4]=false;
    TestEqual(TEXT("Human timing is untouched"), LayReleaseAim(M,0),P.LayAim);
    return true;
}
#endif
