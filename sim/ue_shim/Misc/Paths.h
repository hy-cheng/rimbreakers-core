#pragma once
#include "CoreMinimal.h"
#include <fstream>

struct FPaths {
    static FString ProjectDir() { return TEXT("Game/"); }
    static FString ProjectSavedDir() { return TEXT("/tmp/"); }
    static FString ProjectConfigDir() { return TEXT("Game/Config/"); }
    static bool FileExists(const FString& Path) {
        std::ifstream F(Path.Data);
        return F.good();
    }
};
