#include "SkillBanner.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillBannerTest,"T3.HUD.SkillBanners",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSkillBannerTest::RunTest(const FString&)
{
    FSkillBanners UI;
    UI.Activate(1,true,1);
    TestFalse(TEXT("Ultimates keep their name pop"),UI.Slots[0][0].Visible(1));
    UI.Activate(1,false,2);
    UI.Activate(0,false,2);
    UI.Activate(3,false,2);
    TestEqual(TEXT("First stays below"),UI.Slots[0][0].Hero,1);
    TestEqual(TEXT("Second stacks above"),UI.Slots[0][1].Hero,0);
    TestEqual(TEXT("Independent rival"),UI.Slots[1][0].Hero,3);
    TestTrue(TEXT("Held through 1.55 seconds"),UI.Slots[1][0].Held(3.55f));
    TestFalse(TEXT("Offscreen by 1.69 seconds"),UI.Slots[1][0].Visible(3.69f));
    UI.Activate(1,false,4);
    TestEqual(TEXT("Expired stack resets"),UI.Slots[0][0].Hero,1);
    TestTrue(TEXT("Starts outside"),UI.Slide(0)<-625);
    TestEqual(TEXT("Overshoot"),UI.Slide(.12f),20.f);
    TestEqual(TEXT("Settles"),UI.Slide(.16f),0.f);
    TestTrue(TEXT("Exits"),UI.Slide(1.63f)<0);
    TestEqual(TEXT("Ball in corner"),UI.Lift(320,80,0,false),120.f);
    TestEqual(TEXT("Other corner"),UI.Lift(1600,80,0,false),0.f);
    TestEqual(TEXT("Upper banner protects ball"),UI.Lift(325,270,0,true),120.f);
    TestTrue(TEXT("Clears enlarged comic"),UI.Lift(325,80,320,false)+28>320);
    return true;
}
#endif
