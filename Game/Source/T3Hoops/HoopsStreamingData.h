#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "HoopsStreamingData.generated.h"

/** Editor tooling for texture streaming data. Python calls it through Run.ps1 import -Render. */
UCLASS()
class UHoopsStreamingData : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
#if WITH_EDITOR
    /** Rebuilds TextureStreamingData (Build > Build Texture Streaming) for every material package under Root,
     *  for example /Game/Cast6. Needs a rendering editor with -AllowCommandletRendering, because debug view
     *  mode shaders measure each texture's UV sampling scale. Returns one line per material with its entries.
     *  Changed packages are left dirty for the caller to save. */
    UFUNCTION(BlueprintCallable, Category="Hoops|Streaming")
    static TArray<FString> BuildTextureStreamingData(const FString& Root);
#endif
};
