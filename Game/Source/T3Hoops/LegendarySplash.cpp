#include "LegendarySplash.h"
#include "CourtControls.h"
#include "Hoops.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Styling/CoreStyle.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"

FString FLegendarySplash::ArtPath(FName HeroId)
{
    const FString Id=HeroId.ToString().ToLower();
    FString Asset;
    if (!GConfig->GetString(*(TEXT("Athlete.")+Id),TEXT("LegendaryArt"),Asset,GGameIni))
        Asset=TEXT("LegendarySplash_")+Id;
    return Asset.IsEmpty() ? FString() : FString::Printf(TEXT("/Game/Hoops/LegendarySplash/%s.%s"),*Asset,*Asset);
}

bool FLegendarySplash::Start(const FMatch& Game,int32 Index)
{
    if (!Game.CanLegendaryFreeze(Index)) return false;
    Athlete=Index;
    Duration=Game.LegendaryDurationS;
    Phase=0;
    return true;
}

void ACourtHUD::InitLegendarySplash()
{
    auto Texture=[](const FString& Asset){
        const FString Path=FString::Printf(TEXT("/Game/Hoops/LegendarySplash/%s.%s"),*Asset,*Asset);
        return LoadObject<UTexture2D>(nullptr,*Path);
    };
    if (!LegendBand)
    {
        LegendBand=Texture(TEXT("Slash"));
        LegendVeil=Texture(TEXT("Veil"));
        LegendMarks=Texture(TEXT("Insignia"));
        LegendArt.SetNum(UE_ARRAY_COUNT(Heroes));
        for (int I=0; I<UE_ARRAY_COUNT(Heroes); ++I)
        {
            auto& Hero=Heroes[I];
            if (!Hero.Row || (Hero.Row->UltimatePoints<=0 && Hero.Rarity!=5)) continue;
            const FString RosterId=Hero.Row->Id.ToString().ToLower();
            const FString Section=TEXT("Athlete.")+RosterId;
            const FString ArtPath=FLegendarySplash::ArtPath(Hero.Row->Id);
            if (!ArtPath.IsEmpty())
                LegendArt[I]=LoadObject<UTexture2D>(nullptr,*ArtPath,nullptr,LOAD_NoWarn | LOAD_Quiet);
            GConfig->GetFloat(*Section,TEXT("LegendaryFocus"),Hero.LegendaryFocus,GGameIni);
        }
    }
    M.OnUltimateActivated.RemoveAll(this);
    M.OnUltimateActivated.AddWeakLambda(this,[this](int32 Athlete)
    {
        Mix.UltimateSting(this,Athlete);
    });
    M.OnLegendaryUltimate.RemoveAll(this);
    M.OnLegendaryUltimate.AddUObject(this,&ACourtHUD::UI_LegendaryUltimate);
#if WITH_EDITOR
    LegendProof=M.Harness && FParse::Param(FCommandLine::Get(),TEXT("LegendarySplashProof"));
#endif
}

void ACourtHUD::UI_LegendaryUltimate(int32 Athlete)
{
    if (!LegendBand || !LegendVeil || !LegendMarks || Athlete<0 || Athlete>=M.PlayerCount()) return;
    const int Card=Picks[Athlete];
    if (LegendArt.IsValidIndex(Card)) Splash.Start(M,Athlete);
}

void ACourtHUD::TickLegendarySplash(float Dt)
{
#if WITH_EDITOR
    // Standalone HUD proof uses slot zero of the fixture. Never alter match state.
    if (LegendProof && M.Live<4 && M.Live+Dt>=4) UI_LegendaryUltimate(0);
#endif
    if (!Splash.Active() || M.Paused) return;
    Splash.Tick(Dt);
    auto& PP=Cam->GetCameraComponent()->PostProcessSettings;
    PP.bOverride_ColorSaturation=Splash.Active();
    PP.ColorSaturation=FVector4(1,1,1,1-.9f*Splash.Strength());
}

void ACourtHUD::DrawLegendarySplash()
{
    const int Card=Picks[Splash.Athlete];
    UTexture2D* Artwork=LegendArt[Card] ? LegendArt[Card].Get() : Portraits[Splash.Athlete].Get();
    const FLinearColor ArtTint=LegendArt[Card] ? FLinearColor::White :
        FMath::Lerp(FLinearColor::White,Heroes[Card].Tint,.38f);
    const bool Rival=!LocalSide(M.TeamOf(Splash.Athlete));
    const float DPI=FMath::Min(Canvas->SizeX/1920.f,Canvas->SizeY/1080.f);
    const float HalfWidth=Canvas->SizeX/(2*DPI);
    const float Slide=(HalfWidth+1160)*Splash.Slash();
    const V2 Mid(Canvas->SizeX*.5+Slide*DPI,Canvas->SizeY*.5-10*DPI);
    const auto Paper=FLinearColor::White;
    const auto SideInk=FLinearColor::FromSRGBColor(RingTheme.TeamPalette(M.TeamOf(Splash.Athlete)));
    auto At=[&](V2 P){ return Mid+(P-V2(1080,280)).GetRotated(-7)*DPI; };
    TArray<FCanvasUVTri> Batch;
    auto Flush=[&](UTexture2D* Image){
        if (Image && Image->GetResource() && !Batch.IsEmpty())
        {
            FCanvasTriangleItem Item(Batch,Image->GetResource());
            Item.BlendMode=SE_BLEND_Translucent;
            Canvas->DrawItem(Item);
        }
        Batch.Reset();
    };
    // Band-local coordinates. The two vertical ends can slide independently,
    // allowing an upright portrait inside the angled clipping rectangle.
    auto Quad=[&](V2 Top,V2 Across,V2 Down,V2 UV,V2 DU,V2 DV,FLinearColor L,FLinearColor R){
        FCanvasUVTri A{};
        A.V0_Pos=At(Top); A.V1_Pos=At(Top+Across); A.V2_Pos=At(Top+Down);
        A.V0_UV=UV; A.V1_UV=UV+DU; A.V2_UV=UV+DV;
        A.V0_Color=A.V2_Color=L; A.V1_Color=R;
        Batch.Add(A);
        FCanvasUVTri B=A;
        B.V0_Pos=At(Top+Across+Down); B.V0_UV=UV+DU+DV; B.V0_Color=R;
        Swap(B.V1_Pos,B.V2_Pos); Swap(B.V1_UV,B.V2_UV); Swap(B.V1_Color,B.V2_Color);
        Batch.Add(B);
    };
    auto Tile=[&](V2 P,V2 Size,V2 UV,V2 Span,V2 Atlas,FLinearColor Tint){
        Quad(P,{Size.X,0},{0,Size.Y},UV/Atlas,{Span.X/Atlas.X,0},{0,Span.Y/Atlas.Y},Tint,Tint);
    };
    const V2 BandSize(2160,560), MarksSize(1024,256);
    // Extend the ends to the edges on wider monitors without distorting the artwork.
    const double W=FMath::Max(2160.,2.*HalfWidth+240.);
    Tile({1080-W*.5,0},{W,560},{0,0},BandSize,BandSize,Paper);
    Flush(LegendBand);
    const float Progress=Splash.Hold();
    if (Artwork && Artwork->GetSizeY())
    {
        // CSS cover in the upright 1250 x 860 window. Keep the left
        // edge solid, including during drift and on ultrawide displays.
        const double Width=1250+FMath::Max(0.,HalfWidth-960.);
        const double CenterX=1290-Width*.5+20*(Progress-.5);
        const double Cos=FMath::Cos(FMath::DegreesToRadians(7.));
        const double Slope=FMath::Tan(FMath::DegreesToRadians(7.));
        const double Span=532/Cos;
        const double Height=FMath::Max(860.,Span+Width*Slope);
        const double Ratio=double(Artwork->GetSizeX())/Artwork->GetSizeY();
        const double ImageW=FMath::Max(Width,Height*Ratio), ImageH=ImageW/Ratio;
        const double VOffset=(Height*.5+(ImageH-Height)*Heroes[Card].LegendaryFocus)/ImageH;
        constexpr double Cuts[]={0,.58,.92};
        for (int K=0; K<2; ++K)
        {
            const double X=Width*(Cuts[K]-.5);
            const double DX=Width*(Cuts[K+1]-Cuts[K]);
            const double TopY=-266/Cos-X*Slope;
            Quad({CenterX+X/Cos+266*Slope,14},{DX/Cos,0},{-532*Slope,532},
                 {.5+X/ImageW,VOffset+TopY/ImageH},{DX/ImageW,-DX*Slope/ImageH},{0,Span/ImageH},
                 ArtTint,ArtTint.CopyWithNewOpacity(K==0 ? 1 : 0));
        }
        Flush(Artwork);
    }
    const V2 Solid(.98,.9);
    const FLinearColor Shine(FColor(255,236,170));
    const float Sweep=FMath::Lerp(-280.f,float(W)+280.f,Progress)+1080-W*.5;
    for (int K=0; K<2; ++K)
        Quad({Sweep+130*K-30,14},{130,0},{-194,532},Solid,{0,0},{0,0},
             Shine.CopyWithNewOpacity(K ? .22f : 0),Shine.CopyWithNewOpacity(K ? 0 : .22f));
    Flush(LegendMarks);
    for (double Y : {22.,534.})
        Tile({1080-W*.5,Y},{W,4},{0,Y},{2160,4},BandSize,Paper);
    Flush(LegendBand);

    // Align text to the spine of the slash. Scale only the title on impact.
    Tile({1010,104},{632,76},{0,0},{632,76},MarksSize,Paper);
    Flush(LegendMarks);
    const float Z=Splash.Zoom();
    const V2 OriginAt=At({1032,343});
    Canvas->Canvas->PushRelativeTransform(FRotationMatrix(FRotator(0,-7,0))*
        FTranslationMatrix(FVector(OriginAt,0)));
    auto Caption=[&](const FString& Text,float X,float Y,float Size,FLinearColor Tint)
    {
        auto Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(8,FMath::RoundToInt(Size*DPI)));
        Font.FontObject=GEngine->GetLargeFont();
        FCanvasTextItem Item(V2(X*DPI,Y*DPI),FText::FromString(Text),Font,Tint);
        Canvas->DrawItem(Item);
        return Item.DrawnSize.X/DPI;
    };
    const FString Title=M.Data[Splash.Athlete].UltimateName.ToUpper();
    const float TitleSize=FMath::Min(92.f,840.f/FMath::Max(1,Title.Len()))*Z;
    Caption(Title,0,-124,TitleSize,Paper);
    const float End=Caption(HeroUI::DisplayName(M.Data[Splash.Athlete]),0,0,36,Paper);
    Caption(FString(Rival ? TEXT("RIVAL  \u00B7  ") : TEXT("YOU  \u00B7  "))+FCourtBindings::Get(M.TeamSize).Ultimate.Label(ActiveGlyphs()),End+24,9,23,SideInk);
    Canvas->Canvas->PopTransform();
    for (V2 Gem : {V2(62,397),V2(1862,172),V2(82,927),V2(1852,702)})
    {
        const V2 P=Mid+(Gem-V2(960,530)-V2(56,56))*DPI;
        DrawTexture(LegendMarks,P.X,P.Y,112*DPI,112*DPI,640.f/1024,0,112.f/1024,112.f/256);
    }
    const float S=Canvas->SizeX/1920.f, Fade=Splash.Strength();
    DrawRect(FLinearColor(FColor(11,17,28)).CopyWithNewOpacity(.9f*Fade),1285*S,58*S,199*S,32*S);
    DrawRect(SideInk.CopyWithNewOpacity(Fade),1285*S,58*S,5*S,32*S);
    DrawTexture(LegendMarks,1302*S,58*S,180*S,32*S,0,128.f/256,180.f/1024,32.f/256,
                SideInk.CopyWithNewOpacity(Fade));
}
