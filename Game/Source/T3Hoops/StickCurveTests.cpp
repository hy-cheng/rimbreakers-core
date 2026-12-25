#include "StickCurve.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStickCurveTest,"T3.Controls.StickCurve",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The analog move stick: 20% to 100% deflection maps to 0% to 100% speed, radially, with a gentle curve.
bool FStickCurveTest::RunTest(const FString&)
{
    const FStickCurve& Data=FStickCurve::Get();
    TestEqual(TEXT("Shipped dead zone"),Data.DeadZone,.2f,1e-4f);
    TestEqual(TEXT("Shipped exponent"),Data.Exponent,1.3f,1e-4f);

    FStickCurve C;
    C.DeadZone=.2f;
    C.Exponent=1.3f;
    TestEqual(TEXT("Inside the dead zone stands"),C.Speed(.1f),0.f);
    TestEqual(TEXT("Edge of the dead zone stands (no jump to 20%)"),C.Speed(.2f),0.f);
    TestEqual(TEXT("Full deflection is full speed"),C.Speed(1.f),1.f,1e-5f);
    TestEqual(TEXT("Past full is clamped"),C.Speed(1.3f),1.f,1e-5f);
    TestEqual(TEXT("Half of the live range"),C.Speed(.6f),FMath::Pow(.5f,1.3f),1e-5f);
    TestTrue(TEXT("Just past the dead zone is a crawl"),C.Speed(.21f)>0.f && C.Speed(.21f)<.01f);
    TestTrue(TEXT("A light push walks (under a quarter speed at 40%)"),C.Speed(.4f)<.25f && C.Speed(.4f)>.1f);
    float Last=0;
    bool Rising=true;
    for (int N=21;N<=100;++N)
    {
        const float S=C.Speed(N/100.f);
        Rising&=S>Last;
        Last=S;
    }
    TestTrue(TEXT("Speed rises with every step of deflection"),Rising);

    // Radial: the same deflection gives the same speed in every direction, and keeps its direction.
    for (int Deg=0;Deg<360;Deg+=15)
    {
        const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(float(Deg))),FMath::Sin(FMath::DegreesToRadians(float(Deg))));
        const FVector2D Out=C.Shape(Dir*.7f);
        if (!FMath::IsNearlyEqual(float(Out.Size()),C.Speed(.7f),1e-5f) || (Out.GetSafeNormal()-Dir).Size()>1e-5)
        {
            AddError(FString::Printf(TEXT("Not radial at %d degrees"),Deg));
            break;
        }
    }
    TestTrue(TEXT("Zero stick is zero"),C.Shape(FVector2D::ZeroVector).IsZero());

    FStickCurve Linear;
    Linear.DeadZone=.2f;
    Linear.Exponent=1.f;
    TestEqual(TEXT("Exponent 1 is a straight rescale"),Linear.Speed(.6f),.5f,1e-5f);
    return true;
}
#endif
