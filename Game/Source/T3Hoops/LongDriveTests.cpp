#include "OffenseView.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLongDriveTraceTest,"T3.Stride.LongDrive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLongDriveTraceTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    auto& P=M.A[0];
    for (const TCHAR* Rig : {TEXT("Guard"),TEXT("Forward")})
    {
        for (const TCHAR* Take : {TEXT("OB_Rim_Euro"),TEXT("OB_Rim_Running"),
                                  TEXT("OB_Rim_Bite"),TEXT("OB_Rim_Extension")})
        {
            const FString Path=FString::Printf(TEXT("/Game/Hoops/%s/%s.%s"),Rig,Take,Take);
            auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
            if (!TestNotNull(*Path,Seq)) continue;
            TestTrue(*Path,Seq->GetPlayLength()>.5f);
            if (OffenseView::DriveTrace(FName(Take)))
            {
                const int Launch=OffenseView::LayLaunchFrame(FName(Take));
                const int Release=OffenseView::LayReleaseFrame(FName(Take));
                TestTrue(*Path,Launch>0 && Launch<Release && Release<Seq->GetPlayLength()*30);
            }
        }
    }
    for (bool Left : {false,true})
    {
        P.LayLeft=Left;
        for (auto Route : {EMidDrive::Euro,EMidDrive::Contact,EMidDrive::Running})
        {
            P.MidDrive=Route;
            P.LayTake=P.MoveClip=FMatch::DriveProfile(Route);
            const FName Expected=Route==EMidDrive::Euro ? FName("OB_Rim_Euro") : FName("OB_Rim_Running");
            TestEqual(TEXT("Traced host"),OffenseView::DriveHost(P),Expected);
            P.MidDrive=EMidDrive::None;
            TestEqual(TEXT("Ordinary host"),OffenseView::DriveHost(P),P.LayTake);
        }
    }
    return true;
}
#endif
