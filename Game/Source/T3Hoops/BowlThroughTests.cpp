#include "Match.h"
#include "fixture.h"

CORE_TEST(FBowlDriveTest, "T3.Defense.BowlThrough")
bool FBowlDriveTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    FMatch M;
    auto Reset=[&](int I,int D,V2 Dir,float Speed)
    {
        M.Start(-1,119,nullptr,0,false);
        M.Gain(I);
        M.Live=2;
        for (int K:M.Players()) M.A[K].P={-4.,4.};
        auto& P=M.A[I];
        auto& Q=M.A[D];
        P.P={};
        P.Face=Dir;
        P.Velocity=Dir*Speed;
        Q.P=Dir*(M.T.Gap+.001);
        Q.Face=-Dir;
        Q.Plant=Q.Stance=M.T.PlantTime;
        M.Data[D].ReplacesMove="Plant:Charge";
        M.Data[I].Power=M.Data[D].Power=70;
    };
    constexpr int Size = 3;
    {
        int Wins=0;
        for (int Side:{0,1}) for (int Lane=-2;Lane<=2;Lane++)
        {
            const int I=Side*Size+Size-1,D=(1-Side)*Size+Size-1;
            V2 Dir(Side ? -1. : 1.,0);
            Reset(I,D,Dir,7);
            auto& P=M.A[I];
            auto& Q=M.A[D];
            P.P.Y=Q.P.Y=Lane;
            M.Data[I].Power=85;
            P.Sprinting=true;
            M.Sweep(I,P.Velocity*Dt,Dt);
            TestTrue(TEXT("A square guard stops a straight power sprint"),!Q.Stun &&
                Q.GuardState.SealLeft>0 && M.AngleDrive(I,Dir*7).Size()<1.5 &&
                M.AngleDrive(I,M.AngleDirection(I)).Size()>.8);
            Reset(I,D,Dir,7);
            P.P.Y=Q.P.Y=Lane;
            M.Data[I].Power=85;
            P.Sprinting=true;
            // Power can still run through a late, unplanted challenge.
            Q.Plant=Q.Stance=0;
            M.Sweep(I,P.Velocity*Dt,Dt,true);
            TestTrue(TEXT("Launch probe changes neither athlete"),!Q.Stun && !P.Bowl.SlowLeft && !P.P.X);
            FCommands Drive;
            Drive.Turbo=true;
            Drive.Move=Dir;
            M.Act(I,Drive,Dt);
            const float Kept=P.Bowl.Keep;
            const float Span=Q.Stun;
            TestTrue(TEXT("Bounded carry speed and duration"),Kept>=.60f && Kept<=.85f && P.Bowl.SlowLeft==.30f);
            for (int K=0;K<18;++K)
            {
                M.Act(D,{},Dt);
                M.Act(I,Drive,Dt);
            }
            Wins+=M.Owner==I && !P.Turnovers && !P.Lock && !P.Stun && !P.Exposed && Span>=.35f &&
                Span<=.90f && (P.P|Dir)>(Q.P|Dir) && FMath::Abs(Q.P.Y-Lane)>=M.T.Gap;
        }
        UE_LOG(LogTemp,Display,TEXT("BOWL THROUGH size=%d wins=%d/10"),Size,Wins);
        TestEqual(FString::Printf(TEXT("%dv%d mirrored full-speed bowl-throughs"),Size,Size),Wins,10);
    }
    auto Hit=[&](float Speed,int Power,bool Turbo)
    {
        Reset(0,3,{1,0},Speed);
        M.Data[0].Power=Power;
        M.A[3].Plant=M.A[3].Stance=0;
        M.A[0].Sprinting=Turbo;
        M.Sweep(0,M.A[0].Velocity*Dt,Dt);
        return M.A[3].Stun;
    };
    TestEqual(TEXT("Turbo cannot bowl equal power"),Hit(7,70,true),0.f);
    TestTrue(TEXT("No turnover on square contact"),M.Owner==0 && M.A[0].Turnovers==0 && M.A[3].Bowl.Resolved);
    auto& D=M.A[3];
    D.Bowl.Recovering=false;
    M.Data[0].Handle=M.Data[3].Steal=75;
    const float Base=M.DriveChance(0,3);
    M.Data[3].Steal+=10;
    TestTrue(TEXT("Guard resists the shoulder"),M.DriveChance(0,3)<Base);
    M.Data[3].Steal-=10;
    M.Data[3].Pace+=10;
    TestTrue(TEXT("Lateral pace resists the shoulder"),M.DriveChance(0,3)<Base);
    M.Data[3].Pace-=10;
    M.A[0].CrossAge=.1f;
    TestTrue(TEXT("A fresh move earns an edge"),M.DriveChance(0,3)>Base);
    M.A[0].CrossAge=0;
    D.Bowl.Recovering=true;
    TestTrue(TEXT("Recovering loses ground"),M.DriveChance(0,3)>Base);
    D.GuardState.Handler=0;
    D.Bowl.Locked=true;
    D.Broken=false;
    D.Lock=0;
    D.Bite={};
    TestTrue(TEXT("Lockdown closes the shoulder"),M.DriveChance(0,3)<=.02f);
    const float Plain=Hit(4,80,false);
    TestTrue(TEXT("Faster impact"),Hit(6,80,false)>Plain);
    TestTrue(TEXT("Power differential"),Hit(4,90,false)>Plain && Hit(4,50,false)<Plain);
    TestTrue(TEXT("Turbo force"),FMath::IsNearlyEqual(Hit(4,80,true),Plain*1.25f));
    Reset(0,3,{1,0},1);
    TestTrue(TEXT("Slow set contact starts contained"),M.IsContained(0));
    M.Data[0].Power=99;
    M.Data[3].Power=20;
    M.A[0].Sprinting=true;
    M.Sweep(0,{Dt,0},Dt);
    TestTrue(TEXT("Slow strong driver cannot bowl"),!M.A[3].Stun && M.Owner==0);
    return true;
}
