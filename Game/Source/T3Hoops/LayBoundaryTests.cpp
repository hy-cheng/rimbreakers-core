#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioLayBoundary,"T3.Trio.Layup.Boundary",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioLayBoundary::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    enum class ERoute { Approach, Baseline, Reverse, Running };
    for (int Side:{0,1})
    for (double Wing:{-1.,1.})
    for (auto Route:{ERoute::Approach,ERoute::Baseline,ERoute::Reverse,ERoute::Running})
    for (bool Make:{false,true})
    {
        FMatch M;
        M.Start(Side,119,nullptr,180,false,FString(),3);
        M.ConfigureQuickMatch();
        const int I=M.First(Side);
        M.Gain(I+1);
        M.Phase=EPlay::Pass;
        M.Gain(I);
        M.Live=3;
        M.ThreatState={};
        M.Selected=I;
        M.Cpu[I]=false;
        for (int J:M.Players()) M.A[J].P=M.Rim(1-Side)+V2(0,J-3);
        auto& P=M.A[I];
        M.Data[I].Finish=50;
        P.ForwardRig=false;
        const double Sign=Side ? -1. : 1.;
        const double Edge=M.T.Length*.5-.005;
        const bool Running=Route==ERoute::Running;
        const bool Approach=Route==ERoute::Approach;
        P.P=P.Prev=M.Ball=Running ? M.Rim(Side)-V2(Sign*5.3,Wing*.5) :
            V2(Sign*Edge,Wing*(Approach ? 3.4 : 1.8));
        P.Face=(M.Rim(Side)-P.P).GetSafeNormal();
        TestFalse(TEXT("No catch protection"),M.ProtectCatch(I));
        if (Approach)
        {
            // At speed the first motor tick still points out despite steering to the rim.
            P.Velocity=V2(Sign*5.,0);
            FCommands C;
            C.Move=P.Face;
            C.Shoot=C.Turbo=true;
            M.Act(I,C,Dt);
            TestTrue(TEXT("Queued drive brakes before whistle"),P.RimPress>0 &&
                M.Phase==EPlay::Carry && Sign*P.Velocity.X<=0);
            C.Shoot=false;
            for (int N=0;N<120 && M.Phase==EPlay::Carry && !P.Lay;++N)
            {
                C.Move=(M.Rim(Side)-P.P).GetSafeNormal();
                M.Act(I,C,Dt);
            }
        }
        else
        {
            P.Finish=EFinish::Lay;
            P.PressD=V2::Distance(P.P,M.Rim(Side));
            P.RunIn=P.Face*5.;
            P.MidDrive=Running ? EMidDrive::Running : EMidDrive::None;
            M.StartLay(I,Route==ERoute::Reverse ? "OB_Reverse" : "OB_Finger_Roll",false);
            if (!Running)
            {
                M.MoveBy(I,V2(Sign*.12,0),.12);
                TestTrue(TEXT("Gather stays inside the baseline"),Sign*P.P.X<=Edge);
            }
        }
        if (!TestTrue(TEXT("Layup gathered"),P.Lay>0)) return false;
        for (int N=0;N<240 && M.Phase==EPlay::Carry;++N)
        {
            M.AdvanceLay(I,false,Dt);
            TestTrue(TEXT("Finish stays on court"),P.P==M.Bound(P.P));
        }
        if (!TestTrue(TEXT("Clean layup release"),M.Phase==EPlay::Shot && M.Scoop)) return false;
        TestFalse(TEXT("Protection ends on release"),M.ProtectCarrier(I));
        M.Made=Make;
        for (int N=0;N<120 && M.Phase==EPlay::Shot;++N) M.Travel(Dt);
        if (Make)
            TestTrue(TEXT("Basket counts"),M.Score[Side]>0 && M.ScoredReset);
        else
        {
            TestTrue(TEXT("Live rebound"),M.Phase==EPlay::Loose && M.RimHit);
            for (int N=0;N<12 && M.Phase==EPlay::Loose;++N) M.Travel(Dt);
            TestTrue(TEXT("Carom stays live"),M.Phase!=EPlay::Inbound);
        }
        TestTrue(TEXT("No phantom loss"),!P.Turnovers && !P.SelfLosses);
    }
    return true;
}
#endif
