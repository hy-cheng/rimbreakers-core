#include "LooseRace.h"
#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLooseRaceTest,"T3.Trio.LooseRace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLooseRaceTest::RunTest(const FString&)
{
    FMatch Base;
    Base.Start(-1,119,nullptr,180,false,FString(),3);
    Base.Gain(0);
    Base.Live=3;
    for (auto& P:Base.ActiveAthletes()) P.Lock=10;
    auto Chase=[&](FMatch& M,const TCHAR* Case)
    {
        const V2 Start=M.Ball;
        TestTrue(Case,M.Phase==EPlay::Loose && M.Spill.Moving() && M.Spill.Velocity.Size2D()<=4.201);
        const float Dt=1.f/120;
        auto Forecast=M.Spill;
        V2 End=Start;
        float Height=M.Z;
        LooseRace::Advance(M,Forecast,End,Height,5.f);
        double Peak=0;
        for (int Tick=0;Tick<600 && M.Phase==EPlay::Loose;++Tick)
        {
            const V2 Before=M.Ball;
            M.Travel(Dt);
            Peak=FMath::Max(Peak,V2::Distance(M.Ball,Before)/Dt);
        }
        const double Travel=V2::Distance(M.Ball,Start);
        UE_LOG(LogTemp,Display,TEXT("LOOSE RACE %s peak=%.3f travel=%.3f"),Case,Peak,Travel);
        TestTrue(Case,M.Phase==EPlay::Loose && M.Ball==M.Bound(M.Ball) && M.Spill.Bounced &&
            M.Spill.Velocity.IsNearlyZero() && Peak<=4.201 && Travel>=2 && Travel<=4.81 && End.Equals(M.Ball,.005));
    };
    for (V2 Axis:{V2(1,0),V2(-1,0),V2(0,1),V2(0,-1)})
    {
        FMatch M=Base;
        M.Ball=M.Bound(Axis*100.)-Axis*.6;
        M.Z=1.2f;
        // A glancing palm redirects a pass running along the line straight out.
        M.Phase=EPlay::Pass;
        M.Origin={};
        M.Goal=V2(Axis.Y,-Axis.X)*12.;
        M.Duration=.3f;
        M.SpillPass(4,{},true);
        for (int Tick=0;Tick<60 && M.Phase==EPlay::Loose;++Tick) M.Travel(1.f/120);
        TestTrue(TEXT("Outward tip crosses the line off the defender"),M.Phase==EPlay::Inbound &&
            M.Team==0 && M.Origin.Equals(M.Bound(M.Ball),.001));
    }
    {
        FMatch M=Base;
        M.Ball={};
        M.Z=1;
        M.Loose(3,false);
        Chase(M,TEXT("knock loose"));
    }
    {
        FMatch M=Base;
        M.Phase=EPlay::Shot;
        M.Ball=M.Rim(0);
        M.Z=M.T.RimHeight;
        M.ReboundSpot=M.Ball-V2(2,0);
        M.Leader=INDEX_NONE;
        M.Loose(0,true);
        Chase(M,TEXT("rim"));
    }
    {
        FMatch M=Base;
        M.Phase=EPlay::Dunk;
        M.A[3].NormalJump=true;
        FBlockContact Hit;
        Hit.Player=3;
        Hit.Point=FVector(M.Rim(0),M.T.RimHeight);
        Hit.Swing=FVector(-1,0,0);
        Hit.Resolve(M);
        TestTrue(TEXT("Pop clears hand"),M.Swat.Pop && M.Spill.Velocity.Z>0);
        Chase(M,TEXT("swat"));
    }
    {
        FMatch M=Base;
        M.Ball={0,M.T.Width*.5-.02};
        M.Z=1.2f;
        M.Phase=EPlay::Pass;
        M.Origin={};
        M.Goal={12,0};
        M.Duration=.3f;
        M.SpillPass(4,{},true);
        M.Travel(.02f);
        TestTrue(TEXT("Extreme tip still goes out off defender"),M.Phase==EPlay::Inbound && M.Team==0);
    }
    {
        FMatch M=Base;
        M.Ball=M.Rim(0)+V2(0,.6);
        M.Z=M.T.RimHeight+.45f;
        M.Loose(3,false);
        LooseRace::Launch(M,FVector(3,0,1));
        M.Travel(.16f);
        TestTrue(TEXT("Backboard reflects before the plane"),M.Spill.Velocity.X<0 &&
            M.Ball.X<M.Rim(0).X+.45);
        M.Ball=M.Rim(0)+V2(-LooseRace::RimRadius,0);
        M.Z=M.T.RimHeight+.25f;
        LooseRace::Launch(M,FVector(0,0,-2));
        M.Travel(.065f);
        TestTrue(TEXT("Rim redirects descending ball"),M.Spill.Velocity.Z>0);
    }
    {
        FMatch M=Base;
        M.Ball={};
        M.Z=2.55f;
        M.Leader=1;
        M.ReboundSpot={1,0};
        M.Loose(0,true);
        M.A[1].Lock=M.A[3].Lock=0;
        M.A[1].P=M.A[3].P={};
        M.Travel(.1f);
        TestTrue(TEXT("Grounded leader cannot claim a high rebound"),M.Phase==EPlay::Loose);
        M.A[3].Air=M.T.Jump*.5f;
        M.Travel(.01f);
        TestTrue(TEXT("Jump and contact height survive the catch"),M.Phase==EPlay::Carry && M.Owner==3 &&
            M.Z>2.5f && M.A[3].Air>0);
    }
    {
        FMatch M=Base;
        M.Ball={};
        M.Z=.45f;
        M.A[0].P=M.A[3].P={};
        M.A[0].Lock=M.A[3].Lock=0;
        M.Loose(3,false);
        M.Travel(.1f);
        TestTrue(TEXT("Last touch and owner briefly locked out"),M.Phase==EPlay::Loose);
        M.A[1].P=M.Ball;
        M.A[1].Lock=0;
        M.Travel(.01f);
        TestTrue(TEXT("A third player can scoop the loose ball"),M.Phase==EPlay::Carry && M.Owner==1);
    }
    return true;
}
#endif
