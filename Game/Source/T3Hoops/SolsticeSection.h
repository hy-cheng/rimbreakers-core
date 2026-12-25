#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SolsticeSection.generated.h"

// One static batch per repeated module, authored in ImportRound4.py.
UCLASS()
class ASolsticeSection : public AActor
{
    GENERATED_BODY()
public:
    ASolsticeSection();
};
