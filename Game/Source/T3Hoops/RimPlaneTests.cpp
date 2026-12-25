#include "RimPlane.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRimPlaneTest,"T3.Stride.RimPlane",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRimPlaneTest::RunTest(const FString&)
{
    for (int End : {-1,1})
    for (int Angle : {-80,-40,0,40,80})
    for (int Hand : {-1,1})
    {
        const FVector2D Front(End,0), Rim=Front*12., In=Front.GetRotated(Angle);
        const FVector2D Side(In.Y,-In.X);
        const auto Axis=RimPlane::Approach(Rim-In*4.,Rim);
        TestTrue(TEXT("Pivot bind mirrors the lateral axis"),
            RimPlane::PivotHeading(Axis,Axis.GetRotated(85)).Equals(Axis.GetRotated(-85),.0001));
        // Sweep the complete grip arc, including the rear seam crossed by
        // Circuit Breaker. A one-degree step on a 60 cm radius is 1.05 cm.
        FVector2D Previous{};
        for (int Deg=0;Deg<=360;++Deg)
        {
            const auto Hip=-In.GetRotated(Hand*Deg)*.60;
            const auto Next=RimPlane::Solve(Axis,Front,Hip,Hip).Apply(Hip);
            if (Deg && FVector2D::Distance(Previous,Next)>.011)
            {
                AddError(TEXT("Dunk grip jumped across the rim during rotation"));
                return false;
            }
            Previous=Next;
        }
        // Include the b0001 Vanishing Act contact, paired zero reach,
        // off-axis power gathers and reverse grips on both baskets.
        for (const auto& P : {In*.86492+Side*(Hand*.147),FVector2D::ZeroVector,
                             -In*.318+Side*(Hand*.246),In*.60,-In*.833})
        {
            const auto Root=P+Side*(Hand*.05);
            const auto Correction=RimPlane::Solve(Axis,Front,P,Root);
            for (const auto& At : {Correction.Apply(P),Correction.Apply(Root)})
            {
                TestTrue(TEXT("Contact stays in front of rim and glass"),(At|Front)<0);
                TestTrue(TEXT("Contact stays on approach side"),(At|In)<0);
            }
        }
    }
    return true;
}
#endif
