#include "CircuitData.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroLabelsTest,"T3.HUD.CardNames",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FHeroLabelsTest::RunTest(const FString&)
{
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Roster"),Table)) return false;
    TSet<FString> Forbidden;
    TArray<FAthleteRow*> Rows;
    Table->GetAllRows(TEXT("Hero labels"),Rows);
    TestEqual(TEXT("All cards"),Rows.Num(),26);
    for (const auto* Hero:Rows)
    {
        const auto Label=HeroUI::DisplayName(*Hero);
        if (Hero->Id=="james") { TestEqual(TEXT("James mononym"),Label,FString("JAMES")); continue; }
        TArray<FString> Parts;
        Hero->FullName.ParseIntoArrayWS(Parts);
        if (!TestTrue(Hero->Id.ToString(),Parts.Num()>=2 && !Label.IsEmpty() && !Label.Contains(TEXT(" ")))) continue;
        Forbidden.Add(Parts.Last().ToUpper());
        if (!Parts[0].Equals(Hero->DisplayName,ESearchCase::IgnoreCase)) Forbidden.Add(Parts[0].ToUpper());
        TestEqual(TEXT("Circuit uses the same card"),Circuit::Label(Hero->Id.ToString()),Label);
    }
    auto Scan=[&](const FString& Path,const FString& Text)
    {
        // Keep hyphenated names intact and ignore internal snake_case asset keys.
        FString Word;
        for (int I=0;I<=Text.Len();++I)
        {
            const TCHAR C=I<Text.Len() ? Text[I] : TCHAR(0);
            if (FChar::IsAlnum(C) || C=='_' || C=='-') Word+=FChar::ToUpper(C);
            else if (!Word.IsEmpty())
            {
                if (Forbidden.Contains(Word)) AddError(Path+TEXT(" exposes ")+Word);
                Word.Reset();
            }
        }
    };
    for (const auto* Hero:Rows)
    {
        const auto Key=Hero->Id.ToString();
        Scan(Key,HeroUI::DisplayName(*Hero));
        Scan(Key,Hero->SkillName+TEXT(" ")+Hero->TraitDesc+TEXT(" ")+Hero->SignatureName+TEXT(" ")+Hero->UltimateName);
        for (auto Copy:{&Hero->SignatureCopy,&Hero->UltimateCopy})
            Scan(Key,Copy->ShortDesc+TEXT(" ")+Copy->UseWhen+TEXT(" ")+Copy->LongDesc);
    }
    TArray<FString> Tips;
    GConfig->GetArray(TEXT("LoadingTips"),TEXT("Tip"),Tips,GGameIni);
    for (const auto& Tip:Tips) Scan(TEXT("LoadingTips"),Tip);
    const FString Dir=FPaths::ProjectDir()/TEXT("Source/T3Hoops");
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files,*(Dir/TEXT("*.cpp")),true,false);
    int Checked=0;
    for (const auto& File:Files)
    {
        if (File.EndsWith(TEXT("Tests.cpp"))) continue;
        FString Source;
        if (!FFileHelper::LoadFileToString(Source,*(Dir/File))) continue;
        if (!Source.Contains(TEXT("ACourtHUD::")) && !Source.Contains(TEXT("UCanvas")) &&
            !Source.Contains(TEXT("SetText(")) && File!=TEXT("TrioCues.cpp") && !File.StartsWith(TEXT("Circuit"))) continue;
        ++Checked;
        Scan(File,Source);
        TestFalse(File,Source.Contains(TEXT("FullName")) || Source.Contains(TEXT("Surname")) ||
            Source.Contains(TEXT(".DisplayName")) || Source.Contains(TEXT("->DisplayName")));
    }
    TestTrue(TEXT("Widget sources available"),Checked>=10);
    return true;
}
#endif
