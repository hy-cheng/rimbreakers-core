#include "KineticMenu.h"
#include "TrioFront.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SSpacer.h"

namespace
{
UMaterial* KineticSource()
{
    return LoadObject<UMaterial>(nullptr,TEXT("/Game/Hoops/Banners/M_KineticMenu.M_KineticMenu"));
}
}

TSharedRef<SWidget> UKineticMenu::RebuildWidget()
{
    if (auto* Source=KineticSource())
    {
        Artwork=UMaterialInstanceDynamic::Create(Source,this);
        Background.SetResourceObject(Artwork);
        Background.DrawAs=ESlateBrushDrawType::Image;
    }
    return SNew(SSpacer);
}

int32 UKineticMenu::NativePaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,
    FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const
{
    using P=FVector2f;
    const P Size(Geo.GetLocalSize());
    if (Size.X<=0 || Size.Y<=0) return Layer;
    const float Scale=FMath::Min(Size.Y/1080.f,Size.X/1640.f);
    const P Origin(Size.X-1920*Scale,(Size.Y-1080*Scale)*.5f);
    const bool Settings=Panel==EPanel::Settings;
    const bool Pause=Panel==EPanel::Pause || Panel==EPanel::More;
    const FColor Black(4,6,13), Cyan(0,229,255), White(255,255,255);
    const auto Renderer=FSlateApplication::Get().GetRenderer();
    const int Count=Panel==EPanel::Quit || (Panel==EPanel::More && !Watch) ? 2 : 4;
    if (Artwork)
    {
        Artwork->SetScalarParameterValue(TEXT("CanvasHeight"),Size.Y/Scale);
        Artwork->SetScalarParameterValue(TEXT("IsPause"),Pause ? 1.f : 0.f);
        Artwork->SetScalarParameterValue(TEXT("RowCount"),Count);
        Artwork->SetScalarParameterValue(TEXT("SelectedRow"),Focus);
        Artwork->SetScalarParameterValue(TEXT("InputFamily"),Family==ECourtFamily::Keyboard ? 0.f :
            Family==ECourtFamily::PlayStation ? 2.f : 1.f);
        const P Start(Size.X-1024*Scale,0);
        FSlateDrawElement::MakeBox(Out,++Layer,Geo.ToPaintGeometry(P(1024*Scale,Size.Y),
            FSlateLayoutTransform(Start)),&Background,ESlateDrawEffect::NoPixelSnapping);
    }
    // Rasterize at display density before fitting. Rotate the baseline with orthogonal
    // axes so the italic face keeps its native strokes even on a high-DPI viewport.
    const auto Measure=Renderer->GetFontMeasureService();
    auto Letter=[&](const FString& Value,float X,float Y,float Width,float Height,float Slope,
                    FColor Color,int Outline=0,FColor Edge=FColor::Black,bool Italic=true)
    {
        const float Points=FMath::Max(20.f,Height*Scale*1.35f);
        auto Font=FCoreStyle::GetDefaultFontStyle(Italic ? "BlackItalic" : "Bold",Points);
        const P Extent(Measure->Measure(Value,Font));
        const float SX=Width/Extent.X, SY=Height/(Extent.Y*.61f);
        Font.OutlineSettings.OutlineSize=FMath::RoundToInt(Outline*Points/110.f);
        Font.OutlineSettings.OutlineColor=FLinearColor::FromSRGBColor(Edge);
        const P Pos=Origin+P(X+Slope*Height*.82f,Y-Height*.82f)*Scale;
        const FSlateRenderTransform Transform(FMatrix2x2f(SX*Scale,Slope*SX*Scale,-Slope*SY*Scale,SY*Scale));
        FSlateDrawElement::MakeText(Out,++Layer,Geo.ToPaintGeometry(Extent,FSlateLayoutTransform(Pos),
            Transform,P::ZeroVector),Value,Font,ESlateDrawEffect::NoPixelSnapping,FLinearColor::FromSRGBColor(Color));
    };
    const float TY=Pause ? 315 : 207, TX=Pause ? 1300 : 1092;
    const float TW=Pause ? 465 : 731, TH=Pause ? 110 : 122;
    const TCHAR* Title=Pause ? TEXT("PAUSED") : Settings ? TEXT("SETTINGS") : FTrioFront::HomeTitle;
    Letter(Title,TX+5,TY+22,TW,TH,-.078f,Black,16,Black);
    Letter(Title,TX+3,TY+14,TW,TH,-.078f,Cyan,12,Cyan);
    Letter(Title,TX,TY,TW,TH,-.078f,White,10,Black);

    const TCHAR* Game[]={TEXT("RESUME"),TEXT("CONTROLS"),TEXT("RESTART"),TEXT("MAIN MENU")};
    const TCHAR* Extra[]={TEXT("CHANGE TEAMS"),Behind ? TEXT("CAMERA: BEHIND") : TEXT("CAMERA: BROADCAST"),
        TEXT("NEW MATCHUP"),ContinueWatch ? TEXT("AUTO-CONTINUE ON") : TEXT("AUTO-CONTINUE OFF")};
    const TCHAR* Quit[]={TEXT("CANCEL"),TEXT("QUIT GAME")};
    const auto Rows=Panel==EPanel::Home ? FTrioFront::HomeLabels : Panel==EPanel::Quit ? Quit : Panel==EPanel::More ? Extra : Game;
    for (int I=0;I<Count;++I)
    {
        const float X=1100-I*30, Y=(Pause ? 518 : 437)+I*112;
        const bool Active=I==Focus;
        const FString Value=Settings ? SettingsRows[SettingsFirst+I] : FString(Rows[I]);
        const float Width=FMath::Min(432.f,Value.Len()*(Active ? 38.f : 31.f));
        const float TextHeight=Settings && Value.Len()>10 ? (Active ? 36.f : 31.f) : (Active ? 56.f : 45.f);
        Letter(Value,X+105,Y,Width,TextHeight,-.016f,Active ? Black : White);
    }
    const float FY=Pause ? 977 : 939;
    const bool Keys=Family==ECourtFamily::Keyboard, Sony=Family==ECourtFamily::PlayStation;
    for (int I=0;I<2;++I)
    {
        const float X=1280+I*210;
        if (Keys)
            Letter(I ? TEXT("ESC") : TEXT("ENTER"),X-(I ? 22 : 35),FY,I ? 44 : 70,20,0,Black,0,Black,false);
        else if (!Sony)
            Letter(I ? TEXT("B") : TEXT("A"),X-9,FY,18,23,0,I ? FColor(255,74,73) : FColor(70,220,117),0,Black,false);
        Letter(I ? TEXT("Back") : TEXT("Select"),X+(Keys ? 57 : 36),FY,I ? 65 : 82,23,0,White,0,Black,false);
    }
    if (Settings)
    {
        const FString Hint=FString::Printf(TEXT("%d / %d      Left / Right to change      Apply to save"),
            SettingsFirst+Focus+1,SettingCount);
        Letter(Hint,1190,FY+55,470,18,0,FColor(191,206,224),0,Black,false);
    }
    if (Panel==EPanel::Home || Panel==EPanel::Pause)
    {
        const FString Key=Sony ? TEXT("Square") : TEXT("X");
        const FString Hint=Pause ? (Exhibition ? (Keys ? TEXT("C   Camera") : Sony ? TEXT("Triangle   Camera") : TEXT("Y   Camera")) : Key+TEXT("   Options")) :
            Focus!=0 ? Key+TEXT("   Settings") : Key+TEXT("   Settings       ")+(Sony ? TEXT("Triangle") : Keys ? TEXT("Q") : TEXT("Y"))+TEXT("   Exhibition");
        const float Width=Hint.Len()*9.f;
        Letter(Hint,1425-Width*.5f,FY+55,Width,16,0,FColor(175,193,213),0,Black,false);
    }
    return Layer;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKineticArtTest,"T3.Trio.Front.KineticArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FKineticArtTest::RunTest(const FString&)
{
    auto* Source=KineticSource();
    if (!TestNotNull(TEXT("Kinetic menu artwork"),Source)) return false;
    TestTrue(TEXT("Translucent Slate material"),Source->MaterialDomain==MD_UI && Source->GetBlendMode()==BLEND_Translucent);
    for (const TCHAR* Name : {TEXT("CanvasHeight"),TEXT("IsPause"),TEXT("RowCount"),TEXT("SelectedRow"),TEXT("InputFamily")})
    {
        float Default=0;
        TestTrue(Name,Source->GetScalarParameterValue(FMaterialParameterInfo(FName(Name)),Default));
    }
    return true;
}
#endif
