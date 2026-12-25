#pragma once

#if WITH_EDITOR || defined(T3_VAL_PROOF)
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"
#include "CourtReport.h"
#include "Engine/GameViewportClient.h"
#include "Misc/FileHelper.h"

namespace ValCrisp
{
// Temporal AA and resolution are view-wide. Only override them in a test
// process, never on a menu or ordinary gameplay camera.
inline void Configure(const TCHAR* Cmd)
{
    if (!FParse::Param(Cmd,TEXT("autotest"))) return;
    auto Set = [](const TCHAR* Name, const TCHAR* Value) {
        if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
            CVar->Set(Value,ECVF_SetByCode);
    };
    float Value;
    if (FParse::Value(Cmd,TEXT("-ValWeight="),Value))
        Set(TEXT("r.TemporalAACurrentFrameWeight"), *FString::SanitizeFloat(FMath::Clamp(Value,.04f,.2f)));
    if (FParse::Value(Cmd,TEXT("-ValScale="),Value))
        Set(TEXT("r.ScreenPercentage"), *FString::SanitizeFloat(FMath::Clamp(Value,100.f,150.f)));
    if (FParse::Param(Cmd,TEXT("ValTSR")))
    {
        Set(TEXT("r.AntiAliasingMethod"),TEXT("4"));
        Set(TEXT("r.TSR.Velocity.WeightClampingSampleCount"),TEXT("2"));
        Set(TEXT("r.TSR.Velocity.WeightClampingPixelSpeed"),TEXT("0.75"));
        Set(TEXT("r.TSR.History.ScreenPercentage"),TEXT("100"));
    }
#if defined(T3_VAL_PROOF)
    FString Dir;
    if (FParse::Value(Cmd,TEXT("-frames="),Dir))
        UGameViewportClient::OnScreenshotCaptured().AddLambda(
            [Dir, Index=0](int32 W,int32 H,const TArray<FColor>& Pixels) mutable {
                FFileHelper::SaveArrayToFile(MakeArrayView(reinterpret_cast<const uint8*>(Pixels.GetData()),W*H*4),
                    *(Dir / FString::Printf(TEXT("f%05d.bgra"),Index++)));
            });
#endif
}

inline void Setup(UCameraComponent* Camera, USkeletalMeshComponent* Body, UPoseableMeshComponent* Hair)
{
    const TCHAR* Cmd = FCommandLine::Get();
    const bool Enabled = FParse::Param(Cmd, TEXT("ValCrisp"));
    if (!Enabled && !FParse::Param(Cmd, TEXT("ValAudit"))) return;
    Configure(Cmd);
    COURT_REPORT(TEXT("VAL body=%s lods=%d hair=%s lods=%d"),
        *GetNameSafe(Body->GetSkeletalMeshAsset()), Body->GetSkeletalMeshAsset()->GetLODNum(),
        *Hair->GetSkinnedAsset()->GetName(), Hair->GetSkinnedAsset()->GetLODNum());
    for (const TCHAR* Name : {TEXT("r.AntiAliasingMethod"), TEXT("r.TemporalAA.Quality"),
        TEXT("r.TemporalAACurrentFrameWeight"), TEXT("r.ScreenPercentage"), TEXT("r.Streaming.MipBias"),
        TEXT("r.SkeletalMeshLODBias"), TEXT("r.Tonemapper.Sharpen"), TEXT("r.MotionBlurQuality"),
        TEXT("r.TSR.Velocity.WeightClampingSampleCount"), TEXT("r.TSR.Velocity.WeightClampingPixelSpeed"),
        TEXT("r.TSR.History.ScreenPercentage")})
    {
        if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
            COURT_REPORT(TEXT("VAL %s=%s"), Name, *CVar->GetString());
    }
    if (!Enabled) return;
    const bool Smooth = FParse::Param(Cmd,TEXT("ValSmooth"));
    auto* Material = LoadObject<UMaterialInterface>(nullptr, Smooth ?
        TEXT("/Game/Look/PP_ValSmooth.PP_ValSmooth") : TEXT("/Game/Look/PP_ValCrisp.PP_ValCrisp"));
    if (!Material) return;
    float Detail = 1.f, Ink = 1.f;
    FParse::Value(Cmd, TEXT("-ValDetail="), Detail);
    FParse::Value(Cmd, TEXT("-ValInk="), Ink);
    if (Detail <= 0 && Ink <= 0) return;
    if (Smooth && Detail > 0)
    {
        auto* Pass = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Look/PP_ValDetail.PP_ValDetail"));
        if (!Pass) return;
        auto* HighPass = UMaterialInstanceDynamic::Create(Pass,Camera);
        HighPass->SetScalarParameterValue(TEXT("DetailGain"), FMath::Clamp(Detail,0.f,1.f));
        Camera->PostProcessSettings.AddBlendable(HighPass,1.f);
    }
    auto* Instance = UMaterialInstanceDynamic::Create(Material, Camera);
    Instance->SetScalarParameterValue(TEXT("DetailGain"), FMath::Clamp(Detail, 0.f, 1.f));
    Instance->SetScalarParameterValue(TEXT("InkGain"), FMath::Clamp(Ink, 0.f, 1.f));
    Camera->PostProcessSettings.AddBlendable(Instance, 1.f);
    // 41 remains on all other athletes, 42 belongs to their floor indicators.
    Body->SetCustomDepthStencilValue(43);
    Hair->SetCustomDepthStencilValue(43);
    COURT_REPORT(TEXT("VAL pass detail=%.2f ink=%.2f smooth=%d"), Detail, Ink, int32(Smooth));
}

inline void Sample(int32 Frame, APlayerController* PC, USkeletalMeshComponent* Val)
{
    static const FString Folder = [] {
        FString Path;
        FParse::Value(FCommandLine::Get(), TEXT("-ValSamples="), Path);
        return Path;
    }();
    if (Folder.IsEmpty() || Frame < 60 || Frame % 30 != 0) return;
    FVector2D Head, Foot;
    if (!PC->ProjectWorldLocationToScreen(Val->GetSocketLocation("head"), Head) ||
        !PC->ProjectWorldLocationToScreen(Val->GetSocketLocation("foot_l"), Foot)) return;
    COURT_REPORT(TEXT("VAL frame=%d head=%.0f,%.0f foot=%.0f,%.0f lod=%d"),
        Frame, Head.X, Head.Y, Foot.X, Foot.Y, Val->GetPredictedLODLevel());
    FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("%04d.png"), Frame), false, false);
}
}
#endif
