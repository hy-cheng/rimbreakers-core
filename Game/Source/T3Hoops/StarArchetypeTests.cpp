#include "HoopsData.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStarArchetypesTest,"T3.HUD.StarArchetypes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStarArchetypesTest::RunTest(const FString&)
{
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Star roster"),Table)) return false;
    const FAthleteRow WalkOn;
    TestTrue(TEXT("Unassigned walk-on has no art"),WalkOn.StarArchetype.IsNone() && !WalkOn.StarFloor && !WalkOn.StarBadge);
    TSet<FName> Types;
    TestEqual(TEXT("Star count"),Table->GetRowMap().Num(),17);
    for (const FName Key:Table->GetRowNames())
    {
        const auto& Row=*Table->FindRow<FAthleteRow>(Key,TEXT("Star badges"));
        const FString Type=Row.StarArchetype.ToString();
        Types.Add(Row.StarArchetype);
        const bool Rim=Key=="amara_okafor" || Key=="freya_lindqvist" || Key=="defne_aksoy";
        const bool Lock=Key=="mina_takahashi" || Key=="soraia_vance" || Key=="saran_batbayar";
        TestEqual(Key.ToString()+TEXT(" rim protector"),Type==TEXT("Rim Protector"),Rim);
        TestEqual(Key.ToString()+TEXT(" lockdown"),Type==TEXT("Lockdown"),Lock);
        const FString Asset=Rim ? TEXT("RimProtector") : Lock ? TEXT("Stopper") : Type;
        auto CheckTexture=[&](const UTexture2D* Texture,const FString& Expected)
        {
            if (!TestNotNull(Expected,Texture)) return;
            TestEqual(Key.ToString(),Texture->GetName(),Expected);
            TestTrue(Expected+TEXT(" alpha and mips"),Texture->CompressionSettings==TC_EditorIcon &&
                Texture->MipGenSettings==TMGS_SimpleAverage && !Texture->CompressionNoAlpha);
        };
        CheckTexture(Row.StarBadge.Get(),TEXT("Badge_")+Asset);
        CheckTexture(Row.StarFloor.Get(),TEXT("Floor_")+Asset);
        UE_LOG(LogTemp,Display,TEXT("STAR CARD hero=%s type=%s"),*Key.ToString(),*Type);
    }
    TestEqual(TEXT("Distinct archetypes"),Types.Num(),6);
    return true;
}
#endif
