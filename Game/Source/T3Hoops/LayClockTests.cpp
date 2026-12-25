#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLayClockTest,"T3.HUD.LayClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLayClockTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (const int Seed : {1502,152})
    for (const bool CPU : {false,true})
    {
        FMatch M;
        M.Start(0,Seed,nullptr,180,false,FString(),3);
        M.ConfigureQuickMatch();
        M.Live=1;
        M.Gain(0);
        for (int I:M.Players()) M.A[I].P={-6.,double(I)};
        M.Selected=CPU ? -1 : 0;
        auto& P=M.A[0];
        P.Cancel();
        P.P=M.Rim(0)-V2(2.12,0);
        P.Face=V2(1,0);
        P.RunIn=V2(Seed==1502 ? 2.74 : 4.56,0);
        P.PressD=2.12f;
        P.Finish=EFinish::Lay;
        M.StartLay(0,"OB_Finger_Roll",false);
        const float Span=P.LaySpan;
        const float Authored=M.MoveTiming(P.MoveClip).LayTime;
        TestTrue(TEXT("Real span clamps authored time to 620-880 ms"),
            FMath::IsNearlyEqual(Span,FMath::Clamp(Authored,.62f,.88f),.0001f));
        const float Peak=M.LayTiming.Peak*Span;
        TestTrue(TEXT("Generated AI aim stays in real window"),P.LayAim>=0 && P.LayAim<=Span);
        // Place the AI threshold safely before the last tick, where Shoot clears the cue.
        if (CPU) P.LayAim=.69f*Span;
        const float Target=CPU ? P.LayAim : Peak;
        bool Diverged=false, Latched=false;
        int Tick=0;
        while (M.Phase==EPlay::Carry && P.Lay && Tick<60)
        {
            const float Age=Tick*Dt;
            TestTrue(TEXT("Real clock tracks wall ticks"),FMath::IsNearlyEqual(P.LayElapsed,Age,.0001f));
            Diverged |= FMath::Abs(P.LayElapsed-P.Lay)>.002f;
            const bool Press=!Latched && Age+Dt>=Target-.00001f;
            FCommands Input;
            if (CPU) Input=M.Steer(0,Dt);
            else Input.Release=Press;
            TestEqual(TEXT("Release follows elapsed time"),Input.Release,Press);
            if (Press && !CPU)
            {
                TestTrue(TEXT("Human meter active before release"),P.ShotCue()==EShotCue::Layup);
                TestTrue(TEXT("Meter peak uses real seconds"),M.LayTiming.Quality(P.LayElapsed,Span)>=1.f);
            }
            M.HandleShot(0,Input,Dt);
            ++Tick;
            if (Press && M.Phase==EPlay::Carry)
            {
                Latched=true;
                TestTrue(TEXT("Button stores real release time"),FMath::IsNearlyEqual(P.LayButton,Tick*Dt,.0001f));
            }
        }
        TestTrue(TEXT("Authored and real clocks diverge"),Diverged);
        TestTrue(TEXT("Release latched once"),Latched);
        TestTrue(TEXT("Shot begins on the first tick covering span"),
            M.Phase==EPlay::Shot && Tick*Dt>=Span-.0001f && Tick*Dt<Span+Dt+.0001f);
        AddInfo(FString::Printf(TEXT("seed=%d CPU=%d span=%.4f authored=%.4f target=%.4f ticks=%d"),
            Seed,int(CPU),Span,Authored,Target,Tick));
    }
    return true;
}
#endif
