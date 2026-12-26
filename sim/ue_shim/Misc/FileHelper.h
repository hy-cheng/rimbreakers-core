#pragma once
#include "CoreMinimal.h"
#include <fstream>
#include <sstream>

struct FFileHelper {
    static bool LoadFileToString(FString& Out, const char* Path) {
        if (!Path) return false;
        std::ifstream F(Path, std::ios::binary);
        if (!F.good()) return false;
        std::ostringstream SS;
        SS << F.rdbuf();
        Out = FString(SS.str());
        return true;
    }
    static bool SaveStringToFile(const FString& Str, const char* Path) {
        if (!Path) return false;
        std::ofstream F(Path, std::ios::binary);
        if (!F.good()) return false;
        F << Str.Data;
        return true;
    }
};
