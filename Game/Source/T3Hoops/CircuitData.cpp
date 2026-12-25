#include "CircuitData.h"

TArray<FString> FCircuitRow::List(const FString& Key) const
{
    TArray<FString> Result;
    for (;;)
    {
        FString Item=Get(Key+"."+FString::FromInt(Result.Num()));
        if(Item.IsEmpty()) return Result;
        Result.Add(Item);
    }
}

const FAthleteRow& FCircuitRow::Live() const
{
    return *Athlete.GetRow<FAthleteRow>(TEXT("Circuit"));
}

const UDataTable& Circuit::Table()
{
    // Immutable runtime table. The generated rows travel with cooked builds.
    static UDataTable* Data=[]{
        UDataTable* Result=NewObject<UDataTable>();
        Result->RowStruct=FCircuitRow::StaticStruct();
        Result->AddToRoot();
        auto* Athletes=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
        struct FFieldPair { const TCHAR* Name; const TCHAR* Value; };
        auto Add=[&](const TCHAR* Key,std::initializer_list<FFieldPair> Values)
        {
            FCircuitRow Entry;
            for(const auto& Pair:Values) Entry.Fields.Add(Pair.Name,Pair.Value);
            if(Entry.Fields.Contains("source"))
            {
                Entry.Athlete.DataTable=Athletes;
                Entry.Athlete.RowName=FName(*Entry.Get("source"));
            }
            if (Entry.Get("group")=="athletes")
            {
                const FString Card=HeroUI::DisplayName(Entry.Live());
                Entry.Fields.Add("name",Card);
                Entry.Fields.Add("short_name",Card);
            }
            Result->AddRow(FName(Key),Entry);
        };
#include "CircuitRows.inl"
        return Result;
    }();
    return *Data;
}

const FCircuitRow& Circuit::Row(const FString& Key)
{
    return *Table().FindRow<FCircuitRow>(FName(*Key),TEXT("Circuit"));
}

TArray<FString> Circuit::Group(const FString& Name)
{
    TArray<FString> Result;
    Table().ForeachRow<FCircuitRow>(TEXT("Circuit"),[&](const FName&,const FCircuitRow& Item){
        if(Item.Get("group")==Name) Result.Add(Item.Get("id"));
    });
    Result.Sort();
    return Result;
}

FString Circuit::Label(const FString& Key)
{
    const auto& Item=Row(Key);
    if(Item.Get("field")=="Signature") return Item.Live().SignatureName;
    if(Item.Get("field")=="Skill") return Item.Live().SkillName;
    return Item.Get("name");
}
