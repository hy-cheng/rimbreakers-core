#include "Hoops.h"
#include "Algo/Find.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "CourtReport.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FlatCast
{
    // Linear, unlit swatches. Face and exposed skin use the same paint pair.
    struct FSkin { FLinearColor Lit, Shadow; float Red; };
    static const FSkin Paints[]={
        {{3.85f,2.60f,2.11f},{2.86f,1.33f,1.23f},.99f},
        {{3.68f,2.14f,1.63f},{2.80f,.96f,.87f},.99f},
        {{3.30f,1.87f,1.14f},{2.17f,.73f,.53f},.90f},
        {{2.74f,1.39f,.76f},{1.65f,.57f,.37f},.72f},
        {{2.03f,.93f,.49f},{1.16f,.36f,.23f},.52f},
        {{1.72f,.65f,.35f},{.92f,.25f,.18f},.47f},
        {{1.03f,.35f,.20f},{.52f,.13f,.096f},.25f}
    };
    struct FPalette
    {
        FName Id;
        int Skin;
        FLinearColor Locks;
        uint32 HairRGB, EyeRGB;
        bool Pale, Streak;
    };
    static const FPalette Roster[]={
        {"val_kovacs",2,{3.95f,.115f,.14f},0x8e1f24,0xe0a21c,false,false},
        {"camille_laurent",1,{2.09f,1.90f,3.32f},0xcfc8e8,0x9da8f0,false,false},
        {"amara_okafor",6,{.163f,.087f,.092f},0x1a1210,0xa8641a,false,true},
        {"freya_lindqvist",1,{3.54f,1.97f,.29f},0xe8b94a,0x8fd8ff,true,true},
        {"soraia_vance",2,{.084f,.128f,.62f},0x1f2a5c,0xb07a2a,false,true},
        {"mina_takahashi",2,{3.36f,3.15f,2.63f},0xf2eedc,0x1fb59a,false,true},
        {"ji_yeon_park",1,{.096f,.067f,.148f},0x121018,0x7a1e4a,false,true},
        {"dani_reyes",2,{.24f,.105f,.067f},0x3b2418,0x8a4b2a,false,true},
        {"sina_taufa",6,{.181f,.082f,.116f},0x141012,0x7a2a2e,false,false},
        {"ishani_menon",5,{.142f,.077f,.195f},0x1a1416,0x6e3a5e,false,true},
        {"luana_ferraz",5,{.176f,.087f,.056f},0x2a1a12,0x6f8f3a,false,true},
        {"tala_dizon",4,{.13f,.107f,.405f},0x15132e,0xa99bc9,false,false},
        {"defne_aksoy",3,{.105f,.052f,.106f},0x1c1418,0x6e5a80,false,false},
        {"nadege_pierre_louis",7,{.165f,.083f,.067f},0x140e0c,0xc0742e,false,true},
        {"saran_batbayar",3,{.155f,.116f,.107f},0x14110f,0x6b5a2a,false,false},
        {"nour_el_sayed",4,{.095f,.072f,.148f},0x211b29,0x3e7a4e,true,false}
    };
    static FLinearColor Swatch(uint32 RGB)
    {
        return FLinearColor::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB)));
    }
    static void Dress(UMaterialInstanceDynamic* Mat,const FPalette& P,bool Away)
    {
        const FSkin& S=Paints[P.Skin-1];
        Mat->SetVectorParameterValue("Complexion",S.Lit);
        Mat->SetVectorParameterValue("SkinShadow",S.Shadow);
        Mat->SetScalarParameterValue("FaceRed",S.Red);
        Mat->SetVectorParameterValue("HairFill",P.Locks);
        Mat->SetVectorParameterValue("HairBase",Swatch(P.HairRGB));
        Mat->SetVectorParameterValue("HairShadow",P.Locks.R<.35f ? FLinearColor(.51f,.48f,.65f) : FLinearColor(.38f,.32f,.52f));
        Mat->SetScalarParameterValue("HairStreak",P.Streak);
        Mat->SetVectorParameterValue("Iris",Swatch(P.EyeRGB)*3.6f);
        Mat->SetScalarParameterValue("Away",Away);
        Mat->SetScalarParameterValue("LightKit",P.Pale);
    }
}

void ACourtHUD::LoadArtStyle()
{
    const TCHAR* Cmd=FCommandLine::Get();
    const bool ForceFlat=FParse::Param(Cmd,TEXT("FlatCel"));
    bool Flat=true, SavedFlat=false;
    if((!ForceFlat || FParse::Param(Cmd,TEXT("UseSavedStyle"))) &&
        GConfig->GetBool(TEXT("Rimbreakers"),TEXT("FlatCel"),SavedFlat,GGameUserSettingsIni))
        Flat=SavedFlat;
    if(FParse::Param(Cmd,TEXT("Standard"))) Flat=false;
    ApplyArtStyle(Flat);
}

void ACourtHUD::ApplyArtStyle(bool Flat)
{
    if(Flat==bool(FlatStroke)) return;
    auto& View=Cam->GetCameraComponent()->PostProcessSettings;
    UMaterialInterface* Master=nullptr;
    if(Flat)
    {
        Master=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Look/M_FlatCast.M_FlatCast"));
        auto* Ink=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Look/PP_FlatCast.PP_FlatCast"));
        if(!Master || !Ink) { COURT_REPORT(TEXT("FLAT missing assets")); return; }
        FlatStroke=UMaterialInstanceDynamic::Create(Ink,this);
        FlatStroke->SetScalarParameterValue("InkGain",1.f);
        View.AddBlendable(FlatStroke.Get(),1.f);
    }
    else
    {
        View.RemoveBlendable(FlatStroke.Get());
        FlatStroke=nullptr;
    }
    int SavedSlot=0;
    for(int I=0; I<Players.Num(); ++I)
    {
        auto* Body=Players[I].Get();
        auto* Locks=Hair[I].Get();
        const auto* Swatches=Algo::FindBy(FlatCast::Roster,M.Data[I].Id,&FlatCast::FPalette::Id);
        if(!Swatches) continue;
        const bool Away=M.TeamOf(I)==1;
        for(int K=0; K<Body->GetNumMaterials(); ++K)
        {
            const FString Label=Body->GetSkeletalMeshAsset()->GetMaterials()[K].MaterialSlotName.ToString();
            if(Flat)
            {
                auto* Original=Body->GetMaterial(K);
                StandardSlots.Add(Original);
                auto* Drawing=UMaterialInstanceDynamic::Create(Master,this);
                Drawing->CopyMaterialUniformParameters(Original);
                Drawing->SetScalarParameterValue("Trim",Label.EndsWith(TEXT("_Trim")) ? 1.f : 0.f);
                const bool Cloth=Label.EndsWith(TEXT("_Knit")) || Label.Contains(TEXT("_Cloth"));
                // CopyMaterialUniformParameters carries the selected atlas across style changes.
                FlatCast::Dress(Drawing,*Swatches,Away && Cloth && !IsTrio());
                Body->SetMaterial(K,Drawing);
            }
            else Body->SetMaterial(K,StandardSlots[SavedSlot++]);
            if(Locks && (Label.Contains(TEXT("Hair")) || Label.Contains(TEXT("Locks"))))
                for(int J=0;J<Locks->GetNumMaterials();++J) Locks->SetMaterial(J,Body->GetMaterial(K));
        }
        Body->SetCustomDepthStencilValue(Flat ? 43+I : 41);
        if(Locks) Locks->SetCustomDepthStencilValue(Flat ? 43+I : 41);
        COURT_REPORT(TEXT("STYLE player=%d hero=%s flat=%d away=%d slots=%d"),I,*M.Data[I].Id.ToString(),
            int32(Flat),int32(Away),Body->GetNumMaterials());
    }
    if(!Flat) StandardSlots.Reset();
}
