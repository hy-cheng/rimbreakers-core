// Editor -game only. Reloading the court resets the harness between takes.
// The runner writes one line per take: map|frame list|harness switches.
#pragma once
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

namespace QAShots
{
    static FString Base, Root;
    static TArray<FString> Takes;
    static TSet<int32> Wanted;
    static int32 Index=0, Last=-1;

    static void Begin()
    {
        if (Base.IsEmpty())
        {
            FString File;
            if (!FParse::Value(FCommandLine::Get(),TEXT("-QAPlan="),File)) return;
            Base=FCommandLine::Get();
            Root=FPaths::GetPath(File);
            FFileHelper::LoadFileToStringArray(Takes,*File);
        }
        TArray<FString> Fields, Frames;
        if (Takes.IsValidIndex(Index)) Takes[Index].ParseIntoArray(Fields,TEXT("|"));
        if (Fields.Num()!=3) { FPlatformMisc::RequestExitWithStatus(false,1); return; }
        Fields[1].ParseIntoArray(Frames,TEXT(","));
        Wanted.Reset();
        Last=-1;
        for (const FString& Text : Frames)
        {
            const int32 Number=FCString::Atoi(*Text);
            Wanted.Add(Number);
            Last=FMath::Max(Last,Number);
        }
        // Each take starts from the original switches, without the prior draft or camera.
        // Roster stride takes also expose evaluated sequence entries for the
        // finish census. This is confined to the offscreen editor QA plan.
        if (Fields[2].Contains(TEXT("-StrideAudit")) && Fields[2].Contains(TEXT("-RB3v3Test")) &&
            !Fields[2].Contains(TEXT("-ArmAudit")))
            Fields[2]+=TEXT(" -ArmAudit");
        FCommandLine::Set(*(Base+TEXT(" ")+Fields[2]));
    }

    static bool Record(int32 Frame)
    {
        if (Takes.IsEmpty()) return false;
        if (Wanted.Contains(Frame))
            FScreenshotRequest::RequestScreenshot(Root/FString::Printf(TEXT("%d-%05d.png"),Index,Frame),false,false);
        return true;
    }

    static bool Advance(AActor* HUD, int32 Frame, bool Finished)
    {
        if (Takes.IsEmpty() || (!Finished && Frame<=Last)) return false;
        HUD->SetActorTickEnabled(false);
        if (++Index>=Takes.Num()) FPlatformMisc::RequestExit(false);
        else
        {
            FString Map, Rest;
            Takes[Index].Split(TEXT("|"),&Map,&Rest);
            UGameplayStatics::OpenLevel(HUD,FName(*Map),true);
        }
        return true;
    }
}
