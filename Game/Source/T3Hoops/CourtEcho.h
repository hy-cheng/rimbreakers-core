#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CourtEcho.generated.h"

class USkeletalMeshComponent;
struct FMatch;

// Cosmetic doubles never participate in possession, contact or the camera.
UCLASS()
class UCourtEcho : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> Doubles;
    TWeakObjectPtr<AActor> Weather;
    float WeatherRate=-1;
    void BindVenue();
    void Present(const FMatch& M, const TArray<TObjectPtr<USkeletalMeshComponent>>& Athletes,
                 const FString* Folders);
};
