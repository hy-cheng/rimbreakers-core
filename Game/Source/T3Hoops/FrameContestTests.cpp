#include "ShotOpenness.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrameContestTest,"T3.Block.VerticalCredit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrameContestTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.A[0].ForwardRig=true;
    const int J=M.First(1);
    auto& Q=M.A[J];
    Q.P=V2::ZeroVector;
    Q.Face=V2(1,0);
    Q.Velocity=V2::ZeroVector;
    const float Raw=ShotOpenness::VerticalShortfall(M,0,J,EFinish::Jumper);
    TestTrue(TEXT("High release exercises full credit"),Raw>.14f);
    auto Read=[&](bool Forward,EFinish Finish,double Gap)
    {
        Q.ForwardRig=Forward;
        return ShotOpenness::Contest(M,0,J,V2(Gap,0),Finish);
    };
    auto Expected=[](float Z)
    {
        return (ShotOpenness::ZeroM-FMath::Sqrt(1.44f+Z*Z))/(ShotOpenness::ZeroM-ShotOpenness::FullM);
    };
    TestTrue(TEXT("Guard uses raw height"),FMath::IsNearlyEqual(Read(false,EFinish::Jumper,1.2),Expected(Raw),1.e-5f));
    TestTrue(TEXT("Forward gets 14 cm once"),FMath::IsNearlyEqual(Read(true,EFinish::Jumper,1.2),Expected(Raw-.14f),1.e-5f));
    TestTrue(TEXT("Level contest floors at zero"),FMath::IsNearlyEqual(Read(true,EFinish::Lay,1.2),Expected(0),1.e-5f));
    TestEqual(TEXT("No horizontal extension"),Read(true,EFinish::Lay,ShotOpenness::ZeroM),0.f);
    return true;
}
#endif
