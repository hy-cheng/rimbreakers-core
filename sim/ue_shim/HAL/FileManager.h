#pragma once
#include "CoreMinimal.h"
#include "Misc/Paths.h"
struct FApp {
    static double GetCurrentTime() { return 0.0; }
};
struct IFileManager {
    static IFileManager& Get() { static IFileManager Inst; return Inst; }
    bool FileExists(const char* Path) const { return FPaths::FileExists(FString(Path)); }
};
struct FPlatformTime {
    static double Seconds() { return 0.0; }
};
