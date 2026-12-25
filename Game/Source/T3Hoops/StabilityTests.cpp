#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissingMotionTest,"T3.Stability.MissingMotion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMissingMotionTest::RunTest(const FString&)
{
    const FName Lineup[]={"tala_dizon","freya_lindqvist","mina_takahashi","camille_laurent"};
    FMatch M;
    M.Start(-1,119,Lineup);
    M.Gain(0);
    M.Live=3;
    auto& P=M.A[0];
    P.P={0,0};
    auto Previous=SetEnsureHandler([](const FEnsureHandlerArgs& Args) {
        return FCString::Strstr(Args.Message,TEXT("Missing spin take")) ||
               FCString::Strstr(Args.Message,TEXT("Missing chain transition")) ||
               FCString::Strstr(Args.Message,TEXT("Lost defender reaction")) ||
               FCString::Strstr(Args.Message,TEXT("No Lights Out finish"));
    });
    ON_SCOPE_EXIT { SetEnsureHandler(MoveTemp(Previous)); };
    constexpr float Dt=1.f/60;
    // animator9_units crashed on the first negative direction with pre-Spin rules.
    M.T.Spin.Counter.Reset();
    FCommands C;
    C.Spin=-1;
    M.Act(0,C,Dt);
    TestTrue(TEXT("Missing spin does not consume possession or lock input"),
        P.Free() && P.MoveClip.IsNone() && M.Owner==0 && M.Phase==EPlay::Carry);
    M.StartCross(0,{0,1},true);
    P.Link.Clip="MissingTransition";
    M.AdvanceChain(0,Dt);
    TestTrue(TEXT("Resume initialized destination"),P.Link.Clip.IsNone() && P.CrossAge>0);
    P.Cancel();
    auto& Q=M.A[2];
    Q.Bite.Clip="MissingReaction";
    Q.Broken=true;
    Q.Lock=1;
    const V2 Delta=M.BiteDelta(Q,Dt,{});
    TestTrue(TEXT("Release defender in place"),Q.Bite.Clip.IsNone() && !Q.Broken && !Q.Lock && Delta.IsZero());

    P.P=M.Rim(0)-V2(8,0);
    Q.P=P.P+V2(1,0);
    P.Meter=100;
    if (!TestTrue(TEXT("Valid Lights Out tell"),M.Commit(0,{}))) return false;
    M.Origin=M.Goal; // No bridge fits the launch range after a displaced tell.
    M.Travel(M.Duration);
    TestTrue(TEXT("Fall back to a timed dunk"),M.Phase==EPlay::Dunk && P.FinishClip.IsNone() && M.Duration>0);
    M.SeekFinish(0,Dt);
    M.AdvanceFinish(Dt);
    TestTrue(TEXT("No authored seek after fallback"),P.FinishClip.IsNone() && P.TargetMark==INDEX_NONE);
    M.Travel(M.Duration);
    TestTrue(TEXT("Fallback scores exactly once and exits"),M.Score[0]==2 && M.Phase==EPlay::Inbound);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLocalMatchStabilityTest,"T3.Stability.LocalMatches",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLocalMatchStabilityTest::RunTest(const FString&)
{
    // Solo, co-op, versus, three and four seats. Script only controller edges,
    // keep real clocks, collisions, turnovers, freezes and timed overtime.
    for (int Seats : {1,3,5,7,15})
    {
        FMatch M;
        M.Start(-1,119,nullptr,60); // Seat lobby owns selection for both teams.
        M.LocalTeams=true;
        for (int I=0;I<4;++I) M.Cpu[I]=(Seats&(1<<I))==0;
        for (int Tick=0;Tick<60*240 && M.Phase!=EPlay::Final;++Tick)
        {
            for (int I=0;I<4;++I)
            {
                auto& C=M.Script[I];
                C={};
                if (M.Cpu[I]) continue;
                const auto& P=M.A[I];
                const bool Ball=M.Owner==I && M.Phase==EPlay::Carry;
                const V2 In=(M.Rim(I/2)-P.P).GetSafeNormal();
                C.Move=Ball ? In : (M.Ball-P.P).GetSafeNormal();
                C.Release=P.Hold>=M.T.Perfect;
                if (Ball && P.Free())
                {
                    C.Ultimate=M.CanUltimate(I,In);
                    C.Shoot=!C.Ultimate && (V2::Distance(P.P,M.Rim(I/2))<5 || M.Clock<3);
                    if (C.Shoot && M.Id%2) C.Move=-In;
                }
                else if (I/2!=M.Team) C.Reach=Tick%90==0;
            }
            M.Step(1.f/60,{});
        }
        TestTrue(*FString::Printf(TEXT("Seats %d reach final within four minutes"),Seats),M.Phase==EPlay::Final);
    }
    return true;
}
#endif
