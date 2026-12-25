#include "LatePress.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateFullCourtTest,"T3.Policy.LateClock.FullCourtPress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateFullCourtTest::RunTest(const FString&)
{
    for (int Side:{0,1})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,true,FString(),3);
        M.ConfigureQuickMatch();
        const int H=M.First(Side), D=M.First(1-Side);
        M.Gain(D);
        M.Live=165;
        M.Time=15;
        M.Score[Side]=12;
        M.Score[1-Side]=10;
        M.Restart(Side,false,true);
        const float Dt=1.f/60;
        M.InboundMotion(Dt);
        const V2 Receive=M.Formation[M.PassReceiver];
        const V2 Lane=M.Formation[M.Owner]-Receive;
        int Front=0, Back=0;
        for (int I:M.TeamPlayers(1-Side))
        {
            const V2 Offset=M.Formation[I]-Receive;
            if (Offset.Size()<1.) ((Offset|Lane)>0 ? Front : Back)++;
        }
        TestTrue(TEXT("Deny inbound lane and cover upcourt shoulder"),Front==1 && Back==1);

        M.Gain(D);
        M.Phase=EPlay::Loose;
        M.RimHit=true;
        M.Gain(H);
        M.LocalTeams=true;
        for (int I:M.Players()) M.Cpu[I]=true;
        const V2 In=M.Rim(Side).GetSafeNormal();
        const V2 At=-In*8.;
        M.A[H].P=M.Ball=At;
        M.A[H+1].P=At+In*6.+V2(0,4);
        M.A[H+2].P=At+In*6.-V2(0,4);
        for (int K=0;K<3;++K)
        {
            M.A[H+K].Mark=D+K;
            M.A[D+K].Mark=H+K;
            M.A[D+K].P=At+In*(3.+K);
            M.A[D+K].Fuel=M.T.MaxTurbo;
        }
        M.Clock=M.T.Possession;
        for (int Lead:{1,2,5,6,7,12})
        {
            M.Score[Side]=10+Lead;
            const FLatePress Plan(M);
            TestTrue(TEXT("Backcourt rebound draws nearest second defender"),Plan.Point==D && Plan.Help==D+1);
            for (int I:{D,D+1})
            {
                FCommands C;
                C.Move=In;
                Plan.Apply(M,I,C);
                TestTrue(TEXT("Close immediately against retreat without remote steals"),
                         (C.Move|In)<0 && C.Turbo && C.Palm && !C.Reach);
            }
            TestTrue(TEXT("Third defender splits outlets"),((Plan.Split-At)|In)>0 &&
                ((Plan.Split-At)|In)<6 && FMath::Abs(Plan.Split.Y)<.01);
        }
        for (int Lead:{-1,0})
        {
            M.Score[Side]=10+Lead;
            TestEqual(TEXT("No press while tied or ahead"),FLatePress(M).Help,INDEX_NONE);
        }
        M.Score[Side]=14;
        M.Time=90;
        TestEqual(TEXT("Chase four down in the last 90 seconds"),FLatePress(M).Help,D+1);
        M.Time=91;
        TestEqual(TEXT("No early press"),FLatePress(M).Help,INDEX_NONE);
        M.Score[Side]=12;
        for (float Seconds:{120.f,30.01f,0.f})
        {
            M.Time=Seconds;
            TestEqual(TEXT("No early or expired press"),FLatePress(M).Point,INDEX_NONE);
        }
        M.Time=30;
        TestEqual(TEXT("Inclusive at 30 seconds"),FLatePress(M).Help,D+1);
        TestTrue(TEXT("Urgent helper inside final 30"),FLatePress::Urgent(M));
        M.Time=31;
        M.Score[Side]=14;
        TestFalse(TEXT("Earlier comeback press keeps normal timing"),FLatePress::Urgent(M));
        M.Score[Side]=12;
        M.Time=15;
        for (int Human:{D,D+1})
        {
            M.Cpu[Human]=false;
            FCommands C;
            C.Move=In;
            const FLatePress Plan(M);
            Plan.Apply(M,Human,C);
            TestTrue(TEXT("Keep human stick and send eligible CPU"),C.Move==In && !C.Palm &&
                Plan.Help==(Human==D ? D+1 : D+2));
            M.Cpu[Human]=true;
        }
        M.Step(Dt,{});
        TestTrue(TEXT("First live tick both CPUs run upcourt to trap"),
            (M.A[D].ReadMove|In)<0 && (M.A[D+1].ReadMove|In)<0);
        M.Phase=EPlay::Pass;
        M.PassReceiver=H+1;
        M.Gain(H+1);
        const int NewPoint=M.A[H+1].Mark;
        const FLatePress Rotation(M);
        TestTrue(TEXT("Trap new catch immediately"),Rotation.Point==NewPoint && Rotation.Help>=0 &&
            Rotation.Help!=NewPoint && V2::Distance(Rotation.Hip,M.A[H+1].P)<1.);
        auto& Q=M.A[H+1];
        Q.Exposed=1;
        Q.Shield=0;
        Q.Velocity={};
        for (int I:{Rotation.Point,Rotation.Help})
        {
            if (!M.IsPlayer(I)) continue;
            auto& P=M.A[I];
            P.P=Q.P+In*.6;
            P.Face=-In;
            FCommands C;
            M.TeamReach[1-Side]=0;
            Rotation.Apply(M,I,C);
            TestTrue(TEXT("Either trapper challenges an exposed catch"),C.Reach);
            M.TeamReach[1-Side]=.2f;
            Rotation.Apply(M,I,C);
            TestFalse(TEXT("Honor team reach delay"),C.Reach);
        }
    }
    return true;
}
#endif
