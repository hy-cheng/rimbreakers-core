#pragma once
#include "CoreMinimal.h"

struct FAnimNotifyEvent {
    UObject* Notify = nullptr;
    float Time = 0.f;
    float GetTime() const { return Time; }
};

class UAnimSequence : public UObject {
public:
    TArray<FAnimNotifyEvent> Notifies;
};
