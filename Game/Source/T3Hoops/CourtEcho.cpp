#include "CourtEcho.h"
#include "Match.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/SkeletalMesh.h"

// The optional Trench Line plugin owns the weather and its audio assets.
void UCourtEcho::BindVenue()
{
    if(!GetWorld()->GetMapName().EndsWith(TEXT("TrenchLine"))) return;
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if(It->GetClass()->GetFName()!="TrenchWeather") continue;
        Weather=*It;
        break;
    }
}

void UCourtEcho::Present(const FMatch& M,const TArray<TObjectPtr<USkeletalMeshComponent>>& Athletes,
                         const FString* Folders)
{
    if(Weather.IsValid())
    {
        float Rate=(M.Time<=10 && M.Phase!=EPlay::Final)?1.6f:1.f;
        if(WeatherRate!=Rate)
        {
            if(auto* Hook=Weather->FindFunction("SetFrequency")) Weather->ProcessEvent(Hook,&Rate);
            WeatherRate=Rate;
        }
    }
}
