#include "DraftProfile.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioDraftProfileTest,"T3.Trio.TeamSelect",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioDraftProfileTest::RunTest(const FString&)
{
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Draft roster"),Table)) return false;
    TestEqual(TEXT("Loaded roster including bosses"),Table->GetRowMap().Num(),26);
    const FCourtGlyphs Xbox{ECourtFamily::Xbox};
    TSet<FString> Sentences;
    for (const TCHAR* Type:{TEXT("Highflyer"),TEXT("Playmaker"),TEXT("Scorer"),TEXT("Sharpshooter"),TEXT("Rim Protector"),TEXT("Lockdown")})
    {
        for (bool Guard:{false,true})
        {
            const FString Line=FDraftProfile::Sentence(FName(Type),Guard);
            TestTrue(Type,Line.EndsWith(TEXT(".")) && Line.Find(TEXT("."))==Line.Len()-1);
            Sentences.Add(Line);
        }
    }
    TestEqual(TEXT("Distinct position-specific sentences"),Sentences.Num(),12);
    TSet<FName> RosterTypes;
    for (FName Key:Table->GetRowNames())
    {
        const FString Name=Key.ToString();
        const auto* Hero=Table->FindRow<FAthleteRow>(Key,TEXT("Draft profile"));
        if (!TestNotNull(Name,Hero)) continue;
        RosterTypes.Add(Hero->StarArchetype);
        FString Body;
        TestTrue(Name,GConfig->GetString(*(TEXT("Athlete.")+Name),TEXT("Base"),Body,GGameIni));
        const FDraftProfile Card(*Hero,Body,3,Xbox);
        if (Key=="james")
        {
            TestTrue(TEXT("Only James bio"),Card.PlaystyleOnly && Card.Playstyle=="Playstyle: The GOAT." &&
                Card.Position=="FORWARD" && Card.Heading.IsEmpty() && Card.Moves.IsEmpty());
            continue;
        }
        TestTrue(Name+TEXT(" playstyle"),!Card.Playstyle.IsEmpty() && Sentences.Contains(Card.Playstyle));
        const bool IsGuard=Body.Equals(TEXT("Guard"),ESearchCase::IgnoreCase);
        const FString Position=IsGuard ? TEXT("GUARD") : TEXT("FORWARD");
        TestEqual(Name+TEXT(" heading"),Card.Heading,Position+TEXT(" \u00B7 ")+Hero->StarArchetype.ToString().ToUpper());
        TestEqual(Name+TEXT(" position-specific copy"),Card.Playstyle,FDraftProfile::Sentence(Hero->StarArchetype,IsGuard));
        TestTrue(Name+TEXT(" no skill or trait rows"),Card.LegacySkill==nullptr);
        const FString Copy=Card.Heading+Card.Playstyle+FString::Join(Card.Moves,TEXT(" "));
        TestFalse(Name+TEXT(" no retired copy"),Copy.Contains(TEXT("SKILL")) || Copy.Contains(TEXT("POWER BAR")) ||
            Copy.Contains(TEXT("RB ")) || (!Hero->SignatureName.IsEmpty() && Copy.Contains(Hero->SignatureName,ESearchCase::CaseSensitive)) ||
            (!Hero->SignatureCopy.ShortDesc.IsEmpty() && Copy.Contains(Hero->SignatureCopy.ShortDesc)));
        for (const TCHAR* Alias:{TEXT("Big"),TEXT("Center")})
        {
            const FDraftProfile Frontcourt(*Hero,Alias,3,Xbox);
            TestEqual(Name+Alias,Frontcourt.Position,FString(TEXT("FORWARD")));
            TestEqual(Name+Alias,Frontcourt.Playstyle,FDraftProfile::Sentence(Hero->StarArchetype,false));
        }
    }
    TestEqual(TEXT("Distinct roster archetypes"),RosterTypes.Num(),6);
    return true;
}
#endif
