#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "TrioMotion.h"
#include "OffBallHands.h"
#include "PaintPair.h"
#include "RimStride.generated.h"

struct FMatch;

// Post process only. The match and its single-node marker clock stay authoritative.
UCLASS(Transient, Blueprintable)
class URimStride : public UAnimInstance
{
    GENERATED_BODY()
public:
    static void Drive(USkeletalMeshComponent* Body, const FMatch& Match, int32 Player, float Dt,
                      const FString& Folder,const FTrioMotion::FPose& Trio,const FOffBallHands::FCue* Hands=nullptr,
                      const FPaintPair::FCue* Pair=nullptr,bool CatchTarget=false);
#if WITH_DEV_AUTOMATION_TESTS
    using FDribbleTrack=const int16 (*)[12];
    static FDribbleTrack SelectedOnMesh(USkeletalMeshComponent* Body,int Side);
#endif
    static bool OpticalGrip(USkeletalMeshComponent* Body);
    static void PostBall(USkeletalMeshComponent* Body,FVector& Ball);
    static float LayGripWeight(USkeletalMeshComponent* Body);
    static void PlaybackSources(USkeletalMeshComponent* Body,TArray<UAnimSequence*>& Out);
    static FString ArmSources(USkeletalMeshComponent* Body);
    static void AuditTrio(USkeletalMeshComponent* Body);
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
    UPROPERTY() TMap<FName,TObjectPtr<class UAnimSequence>> Takes;
    UPROPERTY() TObjectPtr<class UAnimSequence> Action;
};
