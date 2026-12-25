#pragma once
#include "HoopsData.h"
#include "CircuitData.generated.h"

USTRUCT()
struct FCircuitRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY() TMap<FString,FString> Fields;
    UPROPERTY() FDataTableRowHandle Athlete;
    FString Get(const FString& Key) const { return Fields.FindRef(Key); }
    int Num(const FString& Key) const { return FCString::Atoi(*Get(Key)); }
    TArray<FString> List(const FString& Key) const;
    const FAthleteRow& Live() const;
};

namespace Circuit
{
    const UDataTable& Table();
    const FCircuitRow& Row(const FString& Key);
    TArray<FString> Group(const FString& Name);
    FString Label(const FString& Key);
}
