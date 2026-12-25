#include "Hoops.h"
#include "TrioCues.h"
#include "CourtGlyphDraw.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"

// Square source windows in normalized UVs. Keep faces left of the stat column
// and include the shoulders even for the full-body action poses.
V2 WinnerUV(FName Id, V2 UV)
{
    struct FCrop { FName Key; float X, Y, Span; };
    static const FCrop Frames[]={
        {"val_kovacs",.04f,0,.76f}, {"camille_laurent",.16f,0,.79f},
        {"dani_reyes",.02f,.04f,.80f}, {"ji_yeon_park",.16f,.03f,.74f},
        {"amara_okafor",.14f,.03f,.86f}, {"mina_takahashi",.13f,0,.87f},
        {"soraia_vance",.03f,.10f,.86f}, {"freya_lindqvist",.10f,.11f,.84f},
        {"sina_taufa",.15f,.15f,.57f}, {"ishani_menon",.12f,.08f,.86f},
        {"luana_ferraz",.35f,.02f,.65f}, {"tala_dizon",.20f,.03f,.73f},
        {"defne_aksoy",.12f,0,.74f}, {"nadege_pierre_louis",.20f,.06f,.80f},
        {"saran_batbayar",.14f,0,.62f}, {"nour_el_sayed",0,0,1}
    };
    for (const auto& Frame:Frames)
        if (Frame.Key==Id) return V2(Frame.X,Frame.Y)+UV*Frame.Span;
    return UV;
}


void ACourtHUD::DrawResults()
{
    const float W=Canvas->SizeX, H=Canvas->SizeY;
    const float S=FMath::Min(W/1920,H/1080);
    const V2 Origin((W-1920*S)*.5,(H-1080*S)*.5);
    auto At=[&](V2 P){ return Origin+P*S; };
    const FLinearColor ResultGold(FColor(255,187,6)), Ice(FColor(83,218,255)), ResultWhite=FLinearColor::White;
    const FLinearColor ResultNavy(FColor(15,23,39)), Muted(FColor(166,187,211)), Edge(FColor(65,83,111));
    auto Rect=[&](float X,float Y,float Width,float Height,FLinearColor Color){
        DrawRect(Color,Origin.X+X*S,Origin.Y+Y*S,Width*S,Height*S);
    };
    auto Label=[&](FString Str,float X,float Y,float Size,FLinearColor Color,bool Shadow=false){
        auto Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(8.f,Size*S*.56f));
        Font.FontObject=GEngine->GetLargeFont();
        FCourtPromptItem Item(At({X,Y}),FText::FromString(Str),Font,Color);
        Item.bCentreX=Item.bCentreY=true;
        if (Shadow) Item.EnableShadow(FLinearColor::Black,V2(2,3)*S);
        Item.Paint(Canvas);
    };
    auto Banner=[&](float X,float Y,float Width,float Height,FLinearColor Left,FLinearColor Right){
        const float Tilt=Height*.21f;
        V2 P[]={At({X+Tilt,Y}),At({X+Width,Y}),At({X+Width-Tilt,Y+Height}),At({X,Y+Height})};
        TArray<FCanvasUVTri> Tris;
        for (int J=1;J<=2;++J)
        {
            auto& T=Tris.AddDefaulted_GetRef();
            T.V0_Pos=P[0]; T.V1_Pos=P[J]; T.V2_Pos=P[J+1];
            T.V0_Color=Left; T.V1_Color=Right; T.V2_Color=J==1?Right:Left;
        }
        Canvas->K2_DrawTriangle(nullptr,MoveTemp(Tris));
    };

    // Average offset samples of this venue's hero still. The frozen court cannot distract from the score.
    DrawRect(ResultNavy,0,0,W,H);
    if (!IsExhibition() && CourtPreviews.IsValidIndex(Venue) && CourtPreviews[Venue])
    {
        const float Cover=FMath::Max(W/1920,H/1080)*1.025f;
        int Samples=0;
        for (int I=-2;I<=2;++I)
            for (int J=-2;J<=2;++J)
                DrawTexture(CourtPreviews[Venue],W*.5f+(5*I-960)*Cover,H*.5f+(5*J-540)*Cover,
                            1920*Cover,1080*Cover,0,0,1,1,FLinearColor(1,1,1,1.f/++Samples));
    }
    DrawRect(FLinearColor(.002f,.005f,.014f,.69f),0,0,W,H);
    if (BrandLogo)
        DrawTexture(BrandLogo,Origin.X+810*S,Origin.Y+31*S,300*S,300*S*BrandLogo->GetSizeY()/BrandLogo->GetSizeX(),0,0,1,1);

    const FLinearColor Sides[]={FLinearColor(RingTheme.TeamPalette(0)),FLinearColor(RingTheme.TeamPalette(1))};
    const auto Result=FTrioCues::Summarize(M,M.BoxScore);
    {
        auto Portrait=[&](int I,V2 P,float Size,FLinearColor Tint)
        {
            DrawHeroArt(ResultFaces[I],M.Data[I],At(P),V2(Size,Size)*S,3*S,Tint);
        };
        FTrioCues::DrawSummary(M,Result,{Rect,Label,Banner,Portrait,ResultGold,ResultWhite,ResultNavy,Muted,Edge,{Sides[0],Sides[1]}});
    }
    const auto Glyphs=ActiveGlyphs();
    const bool Gamepad=Glyphs.IsPad();
    const TCHAR* Actions[]={TEXT("REMATCH"),TEXT("CHANGE TEAMS"),TEXT("MAIN MENU")};
    const FString Buttons[]={Gamepad?Glyphs.Key(TEXT("A")):TEXT("ENTER"),Glyphs.Key(TEXT("X")),Gamepad?Glyphs.Key(TEXT("B")):TEXT("ESC")};
    const FLinearColor Keys[]={FLinearColor(FColor(88,215,117)),Ice,FLinearColor(FColor(255,87,104))};
    const float Starts[]={494,784,1136}, Widths[]={264,326,290};
    for (int J=0;J<3;++J)
    {
        const float X=Starts[J], Size=Widths[J], KeySize=Gamepad?38:76;
        Rect(X,975,Size,64,J==0?ResultGold:Edge);
        Rect(X+4,979,Size-8,56,ResultNavy);
        Rect(X+17,988,KeySize,38,Keys[J]);
        Label(Buttons[J],X+17+KeySize*.5f,1007,Gamepad?30:21,ResultNavy);
        Label(Actions[J],X+(Size+KeySize+8)*.5f,1007,29,ResultWhite);
    }
#if WITH_EDITOR
    if (FrontJourney && !JourneyResultsDrawn)
    {
        JourneyResultsDrawn=true;
        UE_LOG(LogTemp,Display,TEXT("POSTGAME DRAW players=%d buttons=%d"),M.PlayerCount(),int(UE_ARRAY_COUNT(Actions)));
    }
#endif
    if (!IsExhibition() && Watching())
        Label((Gamepad?Glyphs.Key(TEXT("Y")):TEXT("Q"))+(Seats.Continue?TEXT("   AUTO-CONTINUE ON"):TEXT("   AUTO-CONTINUE OFF")),960,1062,21,Muted);
    if (!IsExhibition() && CourtNames.IsValidIndex(Venue))
        Label(CourtNames[Venue]+FString::Printf(TEXT("   /   %d s"),MatchLength>0?MatchLength:FMath::RoundToInt(M.T.Regulation)),1710,1053,20,Muted);
}

void ACourtHUD::DrawHeroArt(UTexture2D* Image, const FAthleteRow& Row, V2 Corner, V2 Size, float Stroke, FLinearColor Edge)
{
    const V2 Corners[]={{.09,0},{1,0},{.91,1},{0,1}};
    const V2 Hexagon[]={{.08,0},{.92,0},{1,.5},{.92,1},{.08,1},{0,.5}};
    const V2* Shape=(Row.Archetype=="Defense")?Hexagon:Corners;
    const int Count=(Row.Archetype=="Defense")?6:4;
    auto Point=[&](V2 UV){return Corner+UV*Size;};
    TArray<FCanvasUVTri> Tris;
    for (int J=0;J<Count;++J)
    {
        auto& T=Tris.AddDefaulted_GetRef();
        T.V0_UV={.5,.5}; T.V1_UV=Shape[J]; T.V2_UV=Shape[(J+1)%Count];
        T.V0_Pos=Point(T.V0_UV); T.V1_Pos=Point(T.V1_UV); T.V2_Pos=Point(T.V2_UV);
        T.V0_Color=FLinearColor::White;
        T.V1_Color=T.V1_UV.Y==1 ? FLinearColor(.035,.045,.08) : FLinearColor::White;
        T.V2_Color=T.V2_UV.Y==1 ? FLinearColor(.035,.045,.08) : FLinearColor::White;
    }
    auto MapUV=[&](V2 UV){
        const double Ratio=Size.Y/Size.X;
        UV.Y=UV.Y*Ratio+.12*(1-Ratio);
        return WinnerUV(Row.Id,UV);
    };
    for (auto& T:Tris)
    {
        T.V0_UV=MapUV(T.V0_UV);
        T.V1_UV=MapUV(T.V1_UV);
        T.V2_UV=MapUV(T.V2_UV);
    }
    Canvas->K2_DrawTriangle(Image,MoveTemp(Tris));
    if (Stroke<=0) return;
    for (int J=0;J<Count;++J)
    {
        V2 A=Point(Shape[J]), B=Point(Shape[(J+1)%Count]);
        DrawLine(A.X,A.Y,B.X,B.Y,Edge,Stroke);
    }
}
