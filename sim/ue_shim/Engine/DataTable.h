#pragma once
#include "CoreMinimal.h"

struct FTableRowBase {
    virtual ~FTableRowBase() = default;
};

class UDataTable : public UObject {
    std::unordered_map<int32, void*> Rows;
    TArray<FName> RowNames;
public:
    UScriptStruct* RowStruct = nullptr;

    template <typename T>
    void AddRow(FName Name, const T& Row) {
        T* Copy = new T(Row);
        auto It = Rows.find(Name.RawIndex());
        if (It == Rows.end()) RowNames.Add(Name);
        Rows[Name.RawIndex()] = Copy;
    }

    template <typename T>
    T* FindRow(FName Name, const char* /*Context*/ = "", bool /*Warn*/ = true) const {
        auto It = Rows.find(Name.RawIndex());
        return It != Rows.end() ? static_cast<T*>(It->second) : nullptr;
    }

    TArray<FName> GetRowNames() const { return RowNames; }
};
