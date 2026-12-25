#include "HomeHandles.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHomeHandlesTest,"T3.Menu.HomeHandles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHomeHandlesTest::RunTest(const FString&)
{
    FHomeHandles CastState;
    CastState.Random.Initialize(19);
    TSet<int32> Seen;
    bool Left=false;
    for (int I=0;I<400;++I)
    {
        if (I%10==0) Seen.Reset();
        const int Previous=CastState.Previous;
        bool Exit=false;
        uint8 Study=0;
        const FName Clip=CastState.Choose(Left,Exit,Study);
        TestTrue(TEXT("Shared rhythm"),HandleRhythm::Find(Clip)!=INDEX_NONE);
        TestTrue(TEXT("Fresh move"),CastState.Previous!=Previous);
        Seen.Add(CastState.Previous);
        if (I%10==9) TestEqual(TEXT("Distinct moves across the bag"),Seen.Num(),10);
        Left=Exit;
    }
    return true;
}
#endif
