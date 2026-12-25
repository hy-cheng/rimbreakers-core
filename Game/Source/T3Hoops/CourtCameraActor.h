#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "CourtCameraActor.generated.h"

// PlayerCameraManager queries an ACameraActor's component directly, bypassing
// the actor's CalcCamera. Keep this override local to the court camera.
UCLASS()
class UCourtCameraComponent : public UCameraComponent
{
    GENERATED_BODY()
public:
    float CourtNearCm=-1;
    virtual void GetCameraView(float DeltaTime,FMinimalViewInfo& OutResult) override
    {
        Super::GetCameraView(DeltaTime,OutResult);
        OutResult.PerspectiveNearClipPlane=CourtNearCm;
    }
};

UCLASS()
class ACourtCameraActor : public ACameraActor
{
    GENERATED_BODY()
public:
    ACourtCameraActor(const FObjectInitializer& Init)
        : Super(Init.SetDefaultSubobjectClass<UCourtCameraComponent>(TEXT("CameraComponent"))) {}
};
