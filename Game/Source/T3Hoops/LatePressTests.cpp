#include "LatePress.h"

#include "fixture.h"

CORE_TEST(FLateFullCourtTest, "T3.Policy.LateClock.FullCourtPress")
bool FLateFullCourtTest::RunTest(const FString&)
{
    for (int Side:{0,1})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,true);
        M.ConfigureQuickMatch();
        const int H=M.First(Side), D=M.First(1-Side);
        M.Data[D].Pace=90;
        M.Data[D+1].Pace=75;
        M.Data[D+2].Pace=50;
        M.Gain(D);
        M.Live=165;
        M.Time=15;
        M.Score[Side]=12;
        M.Score[1-Side]=10;
        M.Restart(Side,false,true);
        const float Dt=1.f/60;
        M.InboundMotion(Dt);
        const int Deny=M.InboundRead.OutletGuard==D ? D+1 : D;
        TestTrue(TEXT("Urgent front pair deny the outlet and inbounder"),
            M.InboundRead.PressSpare==D+2 && M.InboundRead.OutletGuard!=D+2 &&
            V2::Distance(M.Formation[Deny],M.Formation[M.Owner])>1.4 &&
            V2::Distance(M.Formation[Deny],M.Formation[M.Owner])<2.5);

        const int FirstOutlet=M.PassReceiver;
        M.SelectOutlet();
        TestTrue(TEXT("Changing the inbound target keeps the same safety"),
            M.PassReceiver!=FirstOutlet && M.InboundRead.PressSpare==D+2 &&
            M.InboundRead.OutletGuard==Deny);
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
            TestTrue(TEXT("Third defender stays between both outlets and the rim"),
                ((Plan.Split-M.A[H+1].P)|In)>0 && FMath::Abs(Plan.Split.Y)<.01);
        }
        // Put both outlets behind the ball, with the slowest player first
        // matched to the handler, then nearest help, then already deepest.
        M.A[H+1].P=At-In+V2(0,2);
        M.A[H+2].P=At-In-V2(0,2);
        for (int Slow:M.Opponents(H))
        {
            const int Pace=M.Data[Slow].Pace;
            M.Data[Slow].Pace=35;
            const FLatePress Plan(M);
            FCommands C;
            Plan.Apply(M,Slow,C);
            TestTrue(TEXT("Faster pair press even when the slow player has the ball matchup"),
                M.IsPlayer(Plan.Point) && M.IsPlayer(Plan.Help) && Plan.Point!=Plan.Help &&
                Plan.Point!=Slow && Plan.Help!=Slow && Plan.Back==Slow);
            TestTrue(TEXT("Trailing outlets cannot pull the last defender up to the trap"),
                (C.Move|In)>0 && !C.Palm && !C.Stance && !C.Reach);
            const V2 Start=M.A[Slow].P;
            M.A[Slow].P=Plan.Split;
            Plan.Apply(M,Slow,C);
            TestTrue(TEXT("Square up with hands high on arrival"),C.Palm && !C.Turbo && C.Move.IsNearlyZero());
            M.A[Slow].P=Start;
            M.Data[Slow].Pace=Pace;
        }
        // A hand-up command used to leave the safety backpedalling even
        // with a full sprint request. Exercise the actual motor on a drive.
        {
            FMatch Run=M;
            Run.FirstStepEnabled=true;
            Run.Cpu[H]=false;
            Run.Script[H].Move=(In+V2(0,.7)).GetSafeNormal();
            Run.Script[H].Turbo=true;
            Run.Data[D].Pace=47;
            auto& Big=Run.A[D];
            Big.P=Big.Prev=At+In;
            Big.Face=-In;
            Big.Velocity={};
            bool Turned=false;
            for (int T=0;T<30 && Run.Phase==EPlay::Carry && Run.Owner==H;++T)
            {
                Run.Step(Dt,{});
                Turned|=Big.Sprinting && (Big.Face|In)>0 && (Big.Velocity|In)>0;
            }
            TestTrue(TEXT("The safety turns and runs to cover a Turbo drive"),Turned);
        }
        M.A[H+1].P=At+In*6.+V2(0,4);
        M.A[H+2].P=At+In*6.-V2(0,4);
        M.A[D].Down=.5f;
        M.A[D+1].Stun=.3f;
        TestEqual(TEXT("The last available defender stays with the ball"),FLatePress(M).Point,D+2);
        M.A[D].Down=M.A[D+1].Stun=0;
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
        TestTrue(TEXT("First live tick sends two to the ball and the slow defender back"),
            (M.A[D].ReadMove|In)<0 && (M.A[D+1].ReadMove|In)<0 && (M.A[D+2].ReadMove|In)>0);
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
