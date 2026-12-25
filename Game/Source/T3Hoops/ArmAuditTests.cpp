#include "ArmAudit.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmDurationTest,"T3.Stride.ReferenceArms",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArmDurationTest::RunTest(const FString&)
{
    for (int Hz:{30,60,120})
    {
        float Duration=0;
        const float Dt=1.f/Hz;
        for (int Frame=1;Frame<=Hz;++Frame)
            TestEqual(TEXT("Report once, strictly after 150 ms"),FArmAudit::Crossed(Duration,true,Dt),
                Frame==Hz*15/100+1);
        FArmAudit::Crossed(Duration,false,Dt);
        TestEqual(TEXT("Interrupted holds reset"),Duration,0.f);
    }
    return true;
}
#endif
