#include "ContestedLayupView.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContestedLayupVisualTest,"T3.Stride.ContestedLayup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FContestedLayupVisualTest::RunTest(const FString&)
{
    using namespace ContestedLayup;
    TestTrue(TEXT("Open drive"),Pick(.499,.5,.2)==ETake::Base);
    TestTrue(TEXT("Ball side precedes height"),Pick(.5,.25,.2)==ETake::Reverse);
    TestTrue(TEXT("Higher defender"),Pick(.5,-.25,.08)==ETake::Hang);
    TestTrue(TEXT("Shoulder contact"),Pick(.5,0.,0.)==ETake::Contact);
    TestTrue(TEXT("Weak side"),Pick(.5,-.25,.07)==ETake::Scoop);
    TSet<ETake> Seen;
    for (const auto& W:ContestedLayup::Windows)
    {
        Seen.Add(W.Picked);
        for (const TCHAR* Folder:{TEXT("/Game/Hoops/Guard/"),TEXT("/Game/Hoops/Forward/")})
        {
            const FString Path=FString(Folder)+W.Name+TEXT(".")+W.Name;
            const auto* Take=LoadObject<UAnimSequence>(nullptr,*Path);
            if (!TestNotNull(*Path,Take)) continue;
            TestTrue(TEXT("Tail after release"),Take->GetPlayLength()*30>W.Release);
            TestTrue(TEXT("Root locked"),Take->bForceRootLock);
        }
        const auto Plant=Sample(W,.2f,.2f,.5f,0);
        const auto Release=Sample(W,.5f,.2f,.5f,0);
        const auto Follow=Sample(W,0,.2f,.5f,0);
        TestTrue(TEXT("Plant mapped"),FMath::IsNearlyEqual(Plant.Time*30,double(W.Launch),.0001));
        TestTrue(TEXT("Release mapped"),FMath::IsNearlyEqual(Release.Time*30,double(W.Release),.0001));
        TestTrue(TEXT("No release pop"),Release.Weight==1 && Follow.Weight==1 &&
            FMath::IsNearlyEqual(Release.Time,Follow.Time,.0001));
        TestTrue(TEXT("Return to host"),Sample(W,0,.2f,.5f,.15f).Weight==0);
    }
    TestTrue(TEXT("Four distinct contested windows"),Seen.Num()==4 && !Seen.Contains(ETake::Base));
    return true;
}
#endif
