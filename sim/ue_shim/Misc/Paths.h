#pragma once
#include "CoreMinimal.h"
#include <fstream>

// Live embeds a virtual filesystem. Native and Node read the checkout.
#ifdef RIM_EMBEDDED_DATA
#define RIM_DATA_ROOT "/data/"
#else
#define RIM_DATA_ROOT ""
#endif

struct FPaths {
    static FString ProjectDir() { return TEXT(RIM_DATA_ROOT "Game/"); }
    static FString ProjectSavedDir() { return TEXT("/tmp/"); }
    static FString ProjectConfigDir() { return TEXT(RIM_DATA_ROOT "Game/Config/"); }
    static bool FileExists(const FString& Path) {
        std::ifstream F(Path.Data);
        return F.good();
    }
};
