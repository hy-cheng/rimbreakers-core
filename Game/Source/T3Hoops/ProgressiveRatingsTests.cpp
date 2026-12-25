#include "Match.h"
#include "ShotOpenness.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSevenRatingsTest,"T3.Trio.ProgressiveRatings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSevenRatingsTest::RunTest(const FString&)
{
    const FName Six[]={"ji_yeon_park","val_kovacs","sina_taufa","mina_takahashi","amara_okafor","freya_lindqvist"};
    FMatch M;
    M.Start(-1,119,Six,180,false,FString(),3);
    M.Gain(0);
    auto& H=M.Data[0];
    auto& D=M.Data[3];
    auto& Big=M.Data[4];
    TestTrue(TEXT("Lockdown wins the lane, protector wins the rim"),
        M.PickReach(0,3)>M.PickReach(0,4) && M.OrdinaryReach(4)>M.OrdinaryReach(3) &&
        D.ContestBonus(false)>Big.ContestBonus(false) && D.ContestBonus(true)<Big.ContestBonus(true));
    M.A[3].ForwardRig=false;
    D.Block=80;
    D.Power=70;
    D.Steal=30;
    const float Pick=M.PickReach(0,3);
    D.Steal=90;
    TestTrue(TEXT("Steal changes interception but not block radius"),
        M.PickReach(0,3)>Pick && FMath::IsNearlyEqual(M.OrdinaryReach(3),1.49f,1.e-5f));
    M.A[3].ForwardRig=true;
    TestTrue(TEXT("Forward bonus remains additive"),FMath::IsNearlyEqual(M.OrdinaryReach(3),1.64f,1.e-5f));
    H.Handle=60;
    H.ReplacesMove="Chest:Pass";
    const V2 End(4,0);
    const float Speed=M.DeliverySpeed(0,End);
    const float Reach=M.PickReach(0,3);
    const float Powered=M.DeliverySpeed(0,End,false,true);
    for (int Rating:{20,30,60,75,90,100})
    {
        H.Handle=Rating;
        TestTrue(TEXT("Progressive ordinary speed and lane protection"),
            FMath::IsNearlyEqual(M.DeliverySpeed(0,End),Speed*FMath::Clamp(1.f+.003f*(Rating-60),.90f,1.12f),.0001f) &&
            FMath::IsNearlyEqual(M.PickReach(0,3),Reach-.002f*(Rating-60),.0001f) &&
            M.DeliverySpeed(0,End,false,true)==Powered);
    }
    H.Finish=80;
    H.Power=80;
    D.Power=60;
    TestTrue(TEXT("Virtual poster edge clears margin without spending fuel"),
        H.PosterEdge(D)==8.f && M.PosterFuel(50+H.PosterEdge(D),50) && !M.PosterFuel(50,50));
    D.Power=25;
    TestEqual(TEXT("Poster upper bound"),H.PosterEdge(D),12.f);
    H.Power=25; H.Finish=30; D.Power=95;
    TestEqual(TEXT("Poster lower bound"),H.PosterEdge(D),-12.f);
    M.Passives=false;
    const V2 At=M.Rim(0)-V2(2,0);
    auto Lay=[&](int Finish,float Pressure,bool Wide=false)
    {
        H.Finish=Finish;
        ShotOpenness::FRead Read;
        Read.WideOpen=Wide;
        Read.Team=Pressure;
        return M.Grade(0,At,EFinish::Lay,0,2,false,Pressure>=.5f,&Read).Pct;
    };
    const float Low=Lay(36,0,true), Mid=Lay(60,0,true), High=Lay(90,0,true);
    const float Single=Lay(90,1)-Lay(36,1), Traffic=Lay(90,1.5f)-Lay(36,1.5f);
    UE_LOG(LogTemp,Display,TEXT("LAY FINISH wide36=%.2f wide60=%.2f wide90=%.2f singleGap=%.2f trafficGap=%.2f"),
        Low,Mid,High,Single,Traffic);
    TestTrue(TEXT("Reliable wide-open layups before timing"),Low>=85 && FMath::IsNearlyEqual(Low,86.52f,.001f) &&
        FMath::IsNearlyEqual(Mid,94.2f,.001f) && High==98);
    TestTrue(TEXT("Light contest only charges its graded share"),
        FMath::IsNearlyEqual(Lay(36,.2f),81.52f-4.4f*1.108f,.001f));
    TestTrue(TEXT("Finish separates contested attempts"),Single>25 && Traffic>29 && Traffic<31 &&
        FMath::IsNearlyEqual(Lay(90,1),98.8f-22.f*.73f,.001f));
    // A normal release adds no timing bonus. Feed the live shot and forecast
    // identical geometry, including a light closeout and two defenders.
    for (int Count:{0,1,2})
    {
        FMatch Live=M;
        Live.Data[0].Finish=36;
        auto& P=Live.A[0];
        Live.Ball=P.P=At;
        P.Lay=P.LaySpan=.4f;
        P.PressD=2;
        P.Finish=EFinish::Lay;
        for (int J:Live.Opponents(0))
        {
            auto& Q=Live.A[J];
            Q.P=J<3+Count ? At+V2(Count==1 ? 2.1 : .7,J==4 ? .3 : 0.) : At-V2(6,0);
            Q.Face=(At-Q.P).GetSafeNormal();
        }
        const auto Read=ShotOpenness::Read(Live,0,At,EFinish::Lay);
        const auto W=ShotOpenness::Windows(Live,0,Read,2);
        P.LayButton=W.TargetS+(W.GreenS+W.GoodS)*.5f;
        const float Expected=Live.Grade(0,At,EFinish::Lay,0,2,false,Count>0,&Read).Pct;
        Live.Shoot();
        TestTrue(TEXT("Live neutral timing matches graded forecast"),Live.Scoop &&
            FMath::IsNearlyEqual(Live.ChancePct,Expected,.001f));
    }
    return true;
}
#endif
