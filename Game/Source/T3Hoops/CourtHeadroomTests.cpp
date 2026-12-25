#include "CourtHeadroom.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtHeadroomTest,"T3.Camera.AirHeadroom",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCourtHeadroomTest::RunTest(const FString&)
{
    for (double Pitch : {28.,31.})
    for (double Aspect : {16./9.,21./9.,4./3.})
    for (bool Countdown : {false,true})
    for (FVector Apex : {FVector(0,0,5.5), FVector(-5,-2,7.75), FVector(4,2,8.1)})
    {
        FCourtHeadroom H;
        const double Range = 7.85/FMath::Tan(FMath::DegreesToRadians(Pitch));
        FCourtProjection View(FVector(0,Range,9),Pitch,54,Aspect);
        View.Countdown = Countdown ? 1 : 0;
        TestTrue(TEXT("Ground baseline"),View.Position(H).Equals(View.Eye));
        const double Target = View.Required(Apex+FVector(0,0,.23),H);
        for (int Frame=0; Frame<25; ++Frame)
        {
            const double Old = H.Lift;
            H.Advance(Target,1./60.);
            TestTrue(TEXT("Damped approach"),H.Lift>=Old && H.Lift<=Target);
        }
        const double Top = View.ScreenY(Apex,H);
        TestTrue(TEXT("Predicted apex clears HUD"),Top>=View.Margin(Apex,H));
        if (Countdown && Apex.X == 0)
            TestTrue(TEXT("Clears full countdown tag"),Top>370./1920.*Aspect);
        for (int Frame=0; Frame<120; ++Frame)
        {
            const double Old = H.Lift;
            H.Advance(0,1./60.);
            TestTrue(TEXT("No undershoot"),H.Lift>=0 && H.Lift<=Old);
        }
        TestTrue(TEXT("Returns to baseline"),View.Position(H).Equals(View.Eye,.001));
    }
    return true;
}
#endif
