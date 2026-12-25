#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPostUpTest,"T3.Rules.PostUp",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPostUpTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    float Slow=0;
    for (int Trial=0;Trial<9;++Trial)
    {
        FMatch M;
        M.Start(-1,119);
        M.Gain(0);
        M.Live=2;
        auto& P=M.A[0];
        const auto& R=M.PostRules;
        const V2 In=M.Rim(0).GetSafeNormal();
        P.P=M.Rim(0)-In*(Trial==2 ? R.HookM-.2 : Trial==7 ? R.RangeM+1 : R.RangeM-.5);
        P.Face=-In;
        M.A[1].P={0,3};
        M.A[2].P=P.P+In*(Trial==8 ? .85 : 1.25);
        M.A[2].Face=-In;
        M.A[3].P={0,-4};
        M.Data[0].Power=Trial==0 ? 30 : 90;
        M.Data[2].Power=60;
        FCommands C;
        C.Post=C.Jump=true;
        const V2 Start=P.P;
        M.Act(0,C,Dt);
        if (Trial==7)
        {
            TestFalse(TEXT("Outside paint"),P.Post.Active);
            continue;
        }
        TestTrue(TEXT("Back down instead of jumping"),P.Post.Active && !P.Air && ((P.P-Start)|In)>0);
        C.Jump=false;
        if (!Trial) Slow=(P.P-Start).Size();
        if (Trial==1) TestTrue(TEXT("Power advantage"),(P.P-Start).Size()>Slow);
        if (Trial==2 || Trial==3)
        {
            C.Shoot=true;
            M.Act(0,C,Dt);
            if (Trial==2)
            {
                TestTrue(TEXT("Basic hook"),P.Post.Hook && !P.Hook);
                for(int K=0;K<60 && P.Post.Active;++K) M.Act(0,{},Dt);
                TestTrue(TEXT("Hook launched"),M.Phase==EPlay::Shot && M.Scoop && !M.Economy.Direct);
            }
            else TestTrue(TEXT("Turnaround"),P.Hold && P.Finish==EFinish::Fade);
        }
        if (Trial==4 || Trial==5)
        {
            C.Move=Trial==4 ? In : In.GetRotated(90);
            M.Act(0,C,Dt);
            TestTrue(TEXT("Stick exit"),Trial==4 ? P.Post.Drop : P.CrossAge>0 && (P.Stride|In)>0);
        }
        if (Trial==6)
        {
            C.Pass=true;
            M.Act(0,C,Dt);
            for (int K=0;K<6 && P.Throw.Left;++K) M.Act(0,{},Dt);
            TestTrue(TEXT("Kick out"),!P.Post.Active && M.Phase==EPlay::Pass && M.PassReceiver==1);
        }
        if (Trial==8)
        {
            for (int K=0;K<40 && !M.A[2].Stun;++K) M.Act(0,C,Dt);
            TestTrue(TEXT("Weak contact keeps ball"),M.Owner==0 && M.Phase==EPlay::Carry &&
                M.A[2].Stun>0 && M.A[2].Stun<=M.BowlRules.WeakStumbleS);
        }
    }
    return true;
}
#endif
