#include "ShotGather20.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShotGather20Test,"T3.Stride.ShotGather20",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FShotGather20Test::RunTest(const FString&)
{
    FMatch M;
    const FName Lineup[]={"val_kovacs","freya_lindqvist","camille_laurent",
                          "mina_takahashi","amara_okafor","soraia_vance"};
    M.Start(-1,119,Lineup,180,true,FString(),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    if (!TestEqual(TEXT("Six athletes"),M.PlayerCount(),6)) return false;
    auto& P=M.A[0];
    P.P=M.Rim(0)-V2(5,0);
    P.Hold=.2f;
    P.Finish=EFinish::Jumper;
    for (double Sign:{-1.,1.})
    {
        P.RunIn=V2(0,Sign*3);
        TestEqual(TEXT("Square into jumper"),ShotGather20::Weight(M,0,"OB_Pull_Up"),1.f);
        TestEqual(TEXT("Square outside arc"),ShotGather20::Weight(M,0,"OB_Three"),1.f);
        TestEqual(TEXT("Protect catch"),ShotGather20::Weight(M,0,"OB_Catch_Shoot"),0.f);
        TestEqual(TEXT("Protect fade"),ShotGather20::Weight(M,0,"OB_Fadeaway"),0.f);
    }
    P.RunIn=V2(3,0);
    TestEqual(TEXT("Straight drive"),ShotGather20::Weight(M,0,"OB_Pull_Up"),0.f);
    P.RunIn=V2(0,3);
    P.Hold=.4f;
    TestEqual(TEXT("Return to release clock"),ShotGather20::Weight(M,0,"OB_Pull_Up"),0.f);
    P.Hold=.2f;
    P.SigMove=SigMoves::EMove::Shot;
    TestEqual(TEXT("Keep kit"),ShotGather20::Weight(M,0,"OB_Three"),0.f);
    return true;
}
#endif
