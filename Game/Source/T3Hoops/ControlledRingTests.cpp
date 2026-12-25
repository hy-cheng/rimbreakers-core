#include "PlayerRing.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "CardState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FControlledRingTest,"T3.HUD.ControlledRing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FControlledRingTest::RunTest(const FString&)
{
    FPlayerRing::FControlFX FX;
    FCardState Card;
    for (FName Type : {FName("Highflyer"),FName("Playmaker"),FName("Scorer"),FName("Sharpshooter"),FName("Rim Protector"),FName("Lockdown")})
    {
        for (bool Offense : {true,false})
        {
            const bool Expected=(Type==FName("Lockdown") || Type==FName("Rim Protector")) ? !Offense : Offense;
            for (int State=0;State<3;++State)
            {
                Card.Full=State>0;
                Card.CanFire=State==2;
                for (float Time : {0.f,.5f})
                {
                    FX.Read(true,Type,Offense,false,Card,3,Time,1);
                    TestTrue(Type.ToString()+TEXT(" possession selects emblem or team circle"),
                        FX.TrioControl && FX.Gauge && FX.Emblem==Expected && FX.Icon==Expected);
                    TestEqual(TEXT("No fill or flash at any charge"),FX.Glow,0.f);
                }
            }
            FX.Read(false,Type,Offense,true,Card,3,1,1);
            TestTrue(TEXT("AI keeps standard presentation"),!FX.TrioControl && !FX.Gauge && !FX.Icon && !FX.Emblem);
        }
    }
    FX.Read(true,"Scorer",true,false,Card,3,1,1);
    FX.Read(true,"Scorer",true,true,Card,3,1.25f,1);
    TestTrue(TEXT("Quarter turn"),FMath::IsNearlyEqual(FX.Angle,PI*.5f));
    FX.Read(true,"Scorer",true,false,Card,3,1.3f,1);
    TestTrue(TEXT("Release settles"),FX.Angle>0 && FX.Angle<PI*.5f);
    FX.Read(true,"Scorer",false,true,Card,3,1.4f,1);
    TestTrue(TEXT("Turnover clears spin and keeps stamina"),FX.Angle==0 && !FX.Icon && FX.Gauge);
    FX.Read(true,NAME_None,true,true,Card,3,2,1);
    TestTrue(TEXT("Walk-on keeps only gauge"),FX.Gauge && !FX.Icon && FX.Glow==0);
    const float Outside=FX.HalfSize*474.f/512.f;
    TestTrue(TEXT("Full emblem clears thinner stamina and widget edge"),Outside>105 &&
        FX.FuelWidth<Outside-FX.DiscRadius && FX.FuelRadius-FX.FuelWidth*.5f>Outside &&
        FX.FuelRadius+FX.FuelWidth*.5f<128);
    return true;
}
#endif
