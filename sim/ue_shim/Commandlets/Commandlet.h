#pragma once
#include "CoreMinimal.h"
class UCommandlet : public UObject {
public:
    virtual int32 Main(const FString& Params) { (void)Params; return 0; }
};
