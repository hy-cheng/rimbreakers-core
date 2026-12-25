#pragma once
#include "Animation/AnimNotifies/AnimNotify.h"
#include "CourtMarker.generated.h"

// Sampled by the simulation-driven player, including seeks and slow motion.
UCLASS()
class UCourtMarker : public UAnimNotify
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing")
    FName Cue;
    virtual FString GetNotifyName_Implementation() const override { return Cue.ToString(); }
};
