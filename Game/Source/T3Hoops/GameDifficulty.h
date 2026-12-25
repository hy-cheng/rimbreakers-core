#pragma once

#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"

// The settings screen edits a copy. Gameplay always reads the last applied value.
struct FGameDifficulty
{
    static bool IsEasyDifficulty()
    {
        return GConfig && Read(*GConfig,GGameUserSettingsIni);
    }

    static bool Read(FConfigCacheIni& Config,const FString& Ini)
    {
        bool Easy=false;
        return Config.GetBool(TEXT("Rimbreakers"),TEXT("EasyDifficulty"),Easy,Ini) && Easy;
    }

    static void Apply(FConfigCacheIni& Config,const FString& Ini,bool Easy)
    {
        Config.SetBool(TEXT("Rimbreakers"),TEXT("EasyDifficulty"),Easy,Ini);
    }

    static const TCHAR* Label(bool Easy)
    {
        return Easy ? TEXT("DIFFICULTY: EASY") : TEXT("DIFFICULTY: NORMAL");
    }
};
