#include "HoopsStreamingData.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "DebugViewModeHelpers.h"
#include "MaterialShared.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "MaterialUtilities.h"
#include "Misc/ScopedSlowTask.h"
#include "UObject/Package.h"
#include "UObject/Linker.h"
#include "RHIGlobals.h"
#include "ShaderCompiler.h"
#include "ShaderCore.h"

// Same steps as the editor's Build > Texture Streaming for materials (FEditorBuildUtils::
// EditorBuildMaterialTextureStreamingData), with two changes for a batch editor: shaders are compiled
// before the debug pass (a fresh commandlet has no cached shader maps, so the engine path skips them),
// and the quality level is always High (the engine's per-package path passes the resource's level,
// which is Num for default-quality materials and asserts in GetUsedTexturesAndIndices).
TArray<FString> UHoopsStreamingData::BuildTextureStreamingData(const FString& Root)
{
    TArray<FString> Report;
    if (!AllowDebugViewmodes())
    {
        Report.Add(TEXT("FAIL debug view modes are unavailable. Run a rendering editor with -AllowCommandletRendering."));
        return Report;
    }
    IAssetRegistry& Registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FAssetData> Assets;
    Registry.GetAssetsByPath(FName(*Root),Assets,true);
    TSet<UMaterialInterface*> Materials;
    TArray<UMaterialInterface*> Order;
    for (const FAssetData& Asset:Assets)
        if (Asset.IsInstanceOf(UMaterialInterface::StaticClass()))
            if (UMaterialInterface* Material=Cast<UMaterialInterface>(Asset.GetAsset()))
            {
                Order.Add(Material);
                // Not UseAnyStreamingTexture(): a batch editor reports every texture as non-streamable.
                TArray<UTexture*> Textures;
                Material->GetUsedTextures(Textures);
                if (Textures.ContainsByPredicate([](const UTexture* Texture) { return Texture && Texture->IsA<UTexture2D>(); }))
                    Materials.Add(Material);
            }
    for (UMaterialInterface* Material:Materials)
        if (FMaterialResource* Resource=Material->GetMaterialResource(GMaxRHIShaderPlatform))
            Resource->FinishCompilation();
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();

    // Compile the texture-scale debug shaders one material at a time so one failure (for example a
    // translucent or non-surface material) neither hides the rest nor goes unreported.
    const EMaterialQualityLevel::Type Quality=EMaterialQualityLevel::High;
    FScopedSlowTask Task(1.f);
    TSet<UMaterialInterface*> Compiled;
    for (UMaterialInterface* Material:Materials)
    {
        TSet<UMaterialInterface*> One{Material};
        if (CompileDebugViewModeShaders(DVSM_OutputMaterialTextureScales,Quality,GMaxRHIFeatureLevel,One,&Task) && One.Num())
            Compiled.Add(Material);
    }
    Report.Add(FString::Printf(TEXT("SUMMARY materials=%d streaming=%d compiled=%d"),Order.Num(),Materials.Num(),Compiled.Num()));
    FMaterialUtilities::FExportErrorManager Errors(GMaxRHIShaderPlatform);
    for (UMaterialInterface* Material:Order)
    {
        const TArray<FMaterialTextureInfo> Before=Material->GetTextureStreamingData();
        bool bExported=false, bChanged=false;
        if (Compiled.Contains(Material))
        {
            bExported=FMaterialUtilities::ExportMaterialUVDensities(Material,Quality,GMaxRHIShaderPlatform,Errors);
            const TArray<FMaterialTextureInfo>& After=Material->GetTextureStreamingData();
            bChanged=Before.Num()!=After.Num();
            for (int32 Index=0; !bChanged && Index<After.Num(); ++Index)
                bChanged=After[Index].TextureName!=Before[Index].TextureName||After[Index].UVChannelIndex!=Before[Index].UVChannelIndex
                    ||!FMath::IsNearlyEqual(After[Index].SamplingScale,Before[Index].SamplingScale,Before[Index].SamplingScale*.01f);
            if (bChanged)
            {
                // Packages loaded during editor start-up keep their linker's file handle open, and the
                // save then cannot replace the file (error 32). Finish loading and detach the linker first.
                UPackage* Package=Material->GetPackage();
                Package->FullyLoad();
                ResetLoaders(Package);
                Material->MarkPackageDirty();
            }
        }
        FString Line=FString::Printf(TEXT("%s dirty=%d exported=%d streaming=%d compiled=%d entries=%d missing=%d"),*Material->GetPathName(),
            int(bChanged),int(bExported),int(Materials.Contains(Material)),int(Compiled.Contains(Material)),Material->GetTextureStreamingData().Num(),Material->TextureStreamingDataMissingEntries.Num());
        for (const FMaterialTextureInfo& Info:Material->GetTextureStreamingData())
            Line+=FString::Printf(TEXT(" %s:uv%d:%.3f"),*Info.TextureName.ToString(),Info.UVChannelIndex,Info.SamplingScale);
        for (const FMaterialTextureInfo& Info:Material->TextureStreamingDataMissingEntries)
            Line+=FString::Printf(TEXT(" missing:%s"),*Info.TextureName.ToString());
        Report.Add(Line);
    }
    Errors.OutputToLog();
    return Report;
}
#endif
