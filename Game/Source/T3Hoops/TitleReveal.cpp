#include "TitleReveal.h"
#include "FileMediaSource.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SSpacer.h"

void UTitleReveal::PlayWalk()
{
    FString File;
    if (!GConfig->GetString(TEXT("Title"),TEXT("Movie"),File,GGameIni)) return;
    Source=NewObject<UFileMediaSource>(this);
    Source->SetFilePath(FPaths::ProjectContentDir()/TEXT("Movies")/File);
    Player=NewObject<UMediaPlayer>(this);
    Player->PlayOnOpen=true;
    Player->SetLooping(false);
    Walk=NewObject<UMediaTexture>(this);
    Walk->AutoClear=false;
    Walk->SetMediaPlayer(Player);
    Walk->UpdateResource();
    if (!Player->OpenSource(Source)) StopWalk();
}

void UTitleReveal::StopWalk()
{
    if (Player) Player->Close();
    Player=nullptr;
    Source=nullptr;
    Walk=nullptr;
}

float UTitleReveal::WalkTime(float Elapsed)
{
    if (!Player) return Elapsed;
    const float Position=Player->GetTime().GetTotalSeconds();
    if (Position>0 && PlaybackStart<0) PlaybackStart=Elapsed;
    // Wait for the decoder, but keep the still and controls usable on a missing codec.
    if (Elapsed>6 || Player->HasError() || (PlaybackStart<0 && Elapsed>1.5f))
    {
        StopWalk();
        return Elapsed;
    }
    LastFrame=FMath::Max(Position,LastFrame);
    if (LastFrame>=2.94f || (PlaybackStart>=0 && Player->IsClosed()))
    {
        StopWalk();
        return 3.f;
    }
    return LastFrame;
}



void UTitleReveal::Prepare()
{
    for (int I=0; I<3; ++I)
        Sheets.Add(LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Hoops/Brand/Reveal%d.Reveal%d"),I,I)));
    Prompt=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Hoops/Brand/Prompt.Prompt"));
    GConfig->GetFloat(TEXT("Title"),TEXT("LogoWidth"),WidthFraction,GGameIni);
    GConfig->GetFloat(TEXT("Title"),TEXT("LogoCenterY"),CenterY,GGameIni);
    GConfig->GetFloat(TEXT("Title"),TEXT("PromptCenterX"),PromptX,GGameIni);
    GConfig->GetFloat(TEXT("Title"),TEXT("PromptCenterY"),PromptY,GGameIni);
    SetVisibility(ESlateVisibility::HitTestInvisible);
}

TSharedRef<SWidget> UTitleReveal::RebuildWidget()
{
    return SNew(SSpacer);
}

void UTitleReveal::Seek(float Time)
{
    Sprite=FMath::Clamp(FMath::FloorToInt(Time*30.f),0,45);
    Opacity=Time<1.7f ? FMath::Clamp((Time-1.5f)/.2f,0.f,1.f) :
        .775f+.225f*FMath::Cos((Time-1.7f)*2*PI/1.6f);
    InvalidateLayoutAndVolatility();
}

int32 UTitleReveal::NativePaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,
                                FSlateWindowElementList& Elements,int32 Layer,const FWidgetStyle&,bool) const
{
    if (Sheets.Num()!=3) return Layer;
    const FVector2f Bounds(Geo.GetLocalSize());
    const float Unit=FMath::Min(Bounds.X/1920.f,Bounds.Y/1080.f);
    auto Draw=[&](UTexture2D* Texture,FVector2f Size,float X,float Y,FBox2f Region,float Alpha)
    {
        if (!Texture || Alpha<=0) return;
        FSlateBrush Brush;
        Brush.SetResourceObject(Texture);
        Brush.DrawAs=ESlateBrushDrawType::Image;
        Brush.SetUVRegion(Region);
        const FVector2f Pos(Bounds.X*X-Size.X*.5f,Y-Size.Y*.5f);
        FSlateDrawElement::MakeBox(Elements,++Layer,Geo.ToPaintGeometry(Size,FSlateLayoutTransform(Pos)),
            &Brush,ESlateDrawEffect::None,FLinearColor(1,1,1,Alpha));
    };
    const FVector2f Start((Sprite%2)*.5f,((Sprite%16)/2)*.125f);
    const float W=Unit*1920*WidthFraction*1536/1300;
    // Pivot in the designer's SVG is (960,316), 60px below the crop centre.
    Draw(Sheets[Sprite/16],{W,W/3},.5f,Bounds.Y*CenterY-W*60/1536,
         FBox2f(Start,Start+FVector2f(.5f,.125f)),1);
    Draw(Prompt,FVector2f(480,64)*Unit,PromptX,Bounds.Y*PromptY,FBox2f({0,0},{1,1}),Opacity);
    return Layer;
}
