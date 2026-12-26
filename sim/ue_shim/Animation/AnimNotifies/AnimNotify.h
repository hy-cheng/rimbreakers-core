#pragma once
#include "CoreMinimal.h"
class UAnimNotify : public UObject {
public:
    virtual FString GetNotifyName_Implementation() const { return FString(); }
};
