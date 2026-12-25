#pragma once
#include "CircuitRun.h"

struct FCircuitChoices
{
    FString Heading,Detail;
    TArray<FString> Labels;
    TArray<TFunction<void()>> Actions;
    void Add(FString Label,TFunction<void()> Action);
    void Build(UCircuitSave& Save);
    void Between(UCircuitSave& Save);
    void Event(UCircuitSave& Save);
};
