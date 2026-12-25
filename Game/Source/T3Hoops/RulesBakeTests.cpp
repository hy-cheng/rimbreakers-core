#include "RulesBake.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

namespace RulesBakeTests
{
// Walks the reflected schema, so fields added later are covered without listing them here.
struct FParity
{
    FAutomationTestBase& Test;
    const TCHAR* Table;
    int32 Stale=0;

    static FString Text(const FProperty* Property,const void* Value)
    {
        FString Out;
        Property->ExportTextItem_Direct(Out,Value,nullptr,nullptr,PPF_None);
        return Out.Len()>160 ? Out.Left(160)+TEXT("...") : Out;
    }

    void Report(const FString& Field,const FString& Baked,const FString& Source)
    {
        if (++Stale<=40)
            Test.AddError(FString::Printf(TEXT("%s field %s is stale: baked %s, authored source %s. ")
                TEXT("Re-bake DT_Rules (Run.ps1 units -Tables, which also writes DT_AbilitiesV2) and commit ")
                TEXT("Game/Content/Hoops/%s.uasset."),Table,*Field,*Baked,*Source,Table));
    }

    void Struct(const UScriptStruct* Type,const void* Baked,const void* Source,const FString& Path)
    {
        for (TFieldIterator<FProperty> It(Type);It;++It)
        {
            if (It->HasAnyPropertyFlags(CPF_Transient|CPF_SkipSerialization)) continue;
            for (int32 I=0;I<It->ArrayDim;++I)
            {
                FString Field=Path+TEXT(".")+It->GetName();
                if (It->ArrayDim>1) Field+=FString::Printf(TEXT("[%d]"),I);
                Value(*It,It->ContainerPtrToValuePtr<void>(Baked,I),It->ContainerPtrToValuePtr<void>(Source,I),Field);
            }
        }
    }

    void Value(const FProperty* Property,const void* Baked,const void* Source,const FString& Field)
    {
        if (const auto* Inner=CastField<FStructProperty>(Property))
            return Struct(Inner->Struct,Baked,Source,Field);
        if (const auto* Array=CastField<FArrayProperty>(Property))
        {
            FScriptArrayHelper B(Array,Baked),S(Array,Source);
            if (B.Num()!=S.Num())
                return Report(Field+TEXT(".Num"),FString::FromInt(B.Num()),FString::FromInt(S.Num()));
            for (int32 I=0;I<B.Num();++I)
                Value(Array->Inner,B.GetRawPtr(I),S.GetRawPtr(I),FString::Printf(TEXT("%s[%d]"),*Field,I));
            return;
        }
        if (const auto* Map=CastField<FMapProperty>(Property))
        {
            FScriptMapHelper B(Map,Baked),S(Map,Source);
            for (FScriptMapHelper::FIterator It(S);It;++It)
            {
                const FString Key=FString::Printf(TEXT("%s[%s]"),*Field,*Text(Map->KeyProp,S.GetKeyPtr(It)));
                if (const uint8* Found=B.FindValueFromHash(S.GetKeyPtr(It)))
                    Value(Map->ValueProp,Found,S.GetValuePtr(It),Key);
                else
                    Report(Key,TEXT("missing"),TEXT("present"));
            }
            for (FScriptMapHelper::FIterator It(B);It;++It)
                if (!S.FindValueFromHash(B.GetKeyPtr(It)))
                    Report(FString::Printf(TEXT("%s[%s]"),*Field,*Text(Map->KeyProp,B.GetKeyPtr(It))),
                           TEXT("present"),TEXT("missing"));
            return;
        }
        if (!Property->Identical(Baked,Source,PPF_None))
            Report(Field,Text(Property,Baked),Text(Property,Source));
    }

    void Summary()
    {
        if (Stale>40)
            Test.AddError(FString::Printf(TEXT("%s has %d stale fields in total. Re-bake DT_Rules."),Table,Stale));
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBakedTableParityTest,"T3.Rules.BakedTableParity",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBakedTableParityTest::RunTest(const FString&)
{
    using namespace RulesBakeTests;
    // Rebuild exactly what -Tables would write from this checkout's authored sources.
    FString Json;
    auto* Roster=NewObject<UDataTable>(GetTransientPackage());
    if (!TestTrue(TEXT("Read design/ABILITIES_V2.json"),
            FFileHelper::LoadFileToString(Json,*(FPaths::ProjectDir()/TEXT("../design/ABILITIES_V2.json")))))
        return false;
    for (const FString& Problem:BakeRoster(*Roster,Json))
        AddError(TEXT("ABILITIES_V2.json: ")+Problem);
    FCourtRules Source;
    if (!TestEqual(TEXT("Rebuild DT_Rules from authored sources (a missing file must be in Release.py BAKE_SOURCES)"),
            BakeCourtRules(Source,*Roster),0))
        return false;

    const auto* Rules=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_Rules.DT_Rules"));
    const auto* Baked=Rules ? Rules->FindRow<FCourtRules>("QuickMatch",TEXT("Parity")) : nullptr;
    if (!TestNotNull(TEXT("Shipped DT_Rules QuickMatch row"),Baked)) return false;
    FParity RulesParity{*this,TEXT("DT_Rules")};
    RulesParity.Struct(FCourtRules::StaticStruct(),Baked,&Source,TEXT("QuickMatch"));
    RulesParity.Summary();

    const auto* Shipped=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Shipped DT_AbilitiesV2"),Shipped)) return false;
    FParity RosterParity{*this,TEXT("DT_AbilitiesV2")};
    for (const auto& Pair:Roster->GetRowMap())
    {
        if (const uint8* Row=Shipped->GetRowMap().FindRef(Pair.Key))
            RosterParity.Struct(FAthleteRow::StaticStruct(),Row,Pair.Value,Pair.Key.ToString());
        else
            RosterParity.Report(Pair.Key.ToString(),TEXT("missing"),TEXT("present"));
    }
    for (const auto& Pair:Shipped->GetRowMap())
        if (!Roster->GetRowMap().Contains(Pair.Key))
            RosterParity.Report(Pair.Key.ToString(),TEXT("present"),TEXT("missing"));
    RosterParity.Summary();
    return true;
}
#endif
