#include "Hoops.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"

namespace FinalClock
{
constexpr float Shatter=.36f;

int Tenths(float Left)
{
    return FMath::Clamp(FMath::FloorToInt(Left*10+.0001f),Left>0 ? 1 : 0,100);
}

int Digit(float Left)
{
    // Give the opening 10 a readable drop, then match the plate (0:07.4 = 7).
    return Left>9.65f ? 10 : FMath::Max(1,Tenths(Left)/10);
}

float Pop(float Elapsed)
{
    const float U=FMath::Clamp(1-Elapsed/.15f,0.f,1.f);
    return 1+.4f*U*U;
}
}

void ACourtHUD::InitCountdown()
{
    CountdownAtlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Hoops/Countdown/Countdown.Countdown"));
    Mix.OnFinalTen.AddUObject(this,&ACourtHUD::StartCountdown);
    Mix.OnRegulationSecond.AddUObject(this,&ACourtHUD::CountdownSecond);
}

void ACourtHUD::StartCountdown()
{
    CountdownTick=10;
    HornAt=FinalAt=-100;
}

void ACourtHUD::CountdownSecond(int32 Second)
{
    CountdownTick=Second;
    if (Second==0) HornAt=Age;
}

bool ACourtHUD::DrawCountdown()
{
    const bool Final=HoldingScore();
    const float HornAge=Age-HornAt;
    const bool Breaking=CountdownTick==0 && HornAge<FinalClock::Shatter;
    if (!CountdownAtlas || !CountdownAtlas->GetResource() ||
        (!Final && !Breaking && (CountdownTick<0 || M.Time>10 || M.Phase==EPlay::Final))) return false;

    const float BaseDPI=Canvas->SizeX/1920.f; // Match the existing scoreboard scale.
    float DPI=BaseDPI;
    V2 Origin(Canvas->SizeX*.5,0);
    auto At=[&](V2 P){ return Origin+P*DPI; };
    const FLinearColor NavyInk(FColor(20,29,46)), RedInk(FColor(255,51,85)), Chalk(FColor(247,249,252));
    auto Rect=[&](float X,float Y,float W,float H,FLinearColor Tint){
        const V2 P=At({X,Y});
        DrawRect(Tint,P.X,P.Y,W*DPI,H*DPI);
    };
    auto Tile=[&](V2 Mid,V2 Size,V2 UV,V2 Span,FLinearColor Tint){
        const V2 P=At(Mid-Size*.5);
        DrawTexture(CountdownAtlas,P.X,P.Y,Size.X*DPI,Size.Y*DPI,
            UV.X/1024,UV.Y/1024,Span.X/1024,Span.Y/1024,Tint);
    };
    auto Tag=[&](bool Score,float Y){
        Rect(-114,Y,228,26,NavyInk);
        Rect(-114,Y,6,26,RedInk);
        Tile({3,Y+13},{256,40},{0,Score ? 900. : 860.},{256,40},Chalk);
    };
    auto Glyph=[&](int N,float X,float Y,float Size,FLinearColor Tint){
        Tile({X,Y},V2(64,96)*Size,{N*64.,768},{64,96},Tint);
    };

    TArray<FCanvasUVTri> Tris;
    const V2 Solid(.98,.98);
    auto Triangle=[&](V2 A,V2 B,V2 C,FLinearColor Tint){
        auto& Tri=Tris.AddDefaulted_GetRef();
        Tri.V0_Pos=At(A); Tri.V1_Pos=At(B); Tri.V2_Pos=At(C);
        Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=Solid;
        Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Tint;
    };
    auto Flush=[&](){
        FCanvasTriangleItem Item(Tris,CountdownAtlas->GetResource());
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    };
    if (Breaking)
    {
        // Split the actual last glyph into triangular pieces. Deterministic velocities
        // keep rendering independent of the match RNG and the frame rate.
        const float U=HornAge/FinalClock::Shatter;
        FRandomStream Random(702);
        auto Shard=[&](V2 A,V2 B,V2 C){
            const V2 Mid=(A+B+C)/3;
            const V2 Drift(Mid.X*2+Random.FRandRange(-110.f,110.f),Mid.Y*.85+Random.FRandRange(-130.f,40.f));
            const float Spin=Random.FRandRange(-140.f,140.f)*U;
            auto P=[&](V2 Point){ return V2(0,231+120*U*U)+Mid+Drift*U+(Point-Mid).GetRotated(Spin); };
            Triangle(P(A),P(B),P(C),FLinearColor(1,1,1,1-U*U));
            auto& Tri=Tris.Last();
            Tri.V0_UV=(A+V2(128,128))/1024;
            Tri.V1_UV=(B+V2(128,128))/1024;
            Tri.V2_UV=(C+V2(128,128))/1024;
        };
        for (int Y=-96;Y<96;Y+=32)
            for (int X=-48;X<48;X+=24)
            {
                const V2 A(X,Y),B(X+24,Y),C(X,Y+32),D(X+24,Y+32);
                Shard(A,B,C); Shard(D,C,B);
            }
        Flush();
    }
    else if (Final)
    {
        // Wait for a live buzzer-beater to settle before reading the final scores.
        Rect(-153,154,306,105,NavyInk);
        Rect(-11,204,22,7,Chalk);
        for (int SideIndex=0;SideIndex<2;++SideIndex)
        {
            Rect(SideIndex ? 0 : -153,154,153,5,FLinearColor(RingTheme.TeamPalette(SideIndex)));
            const FString Value=FString::FromInt(M.Score[SideIndex]);
            for (int I=0;I<Value.Len();++I)
                Glyph(Value[I]-'0',(SideIndex ? 77.f : -77.f)+38*(I-(Value.Len()-1)*.5f),209,1.2f,Chalk);
        }
        Tag(true,266);
    }
    else if (M.Time>0)
    {
        const float Enter=FMath::Clamp(1-(10-M.Time)/.2f,0.f,1.f);
        const bool Compact=CourtView.IsBehindPlay() || M.Phase==EPlay::Tell ||
            (TopGrade.Alpha(Age)>0 && !Splash.Active());
        if (Compact)
        {
            DPI*=CourtFeedback::ClockScale;
            Origin=V2(CourtFeedback::ClockX,CourtFeedback::ClockY)*(Canvas->SizeX/1600.f);
        }
        const V2 Mid(0,Compact ? 0 : 231-350*Enter*Enter);
        FLinearColor Disc=NavyInk;
        Disc.A=.8f;
        Tris.Reserve(450);
        // Clip the last arc segment at fractional seconds, without rounding to ticks.
        auto Arc=[&](double Start,double End,FLinearColor InkColor){
            V2 A=V2(0,-1).GetRotated(Start*360);
            const int Count=FMath::CeilToInt((End-Start)*144);
            for (int I=1;I<=Count;++I)
            {
                const V2 B=V2(0,-1).GetRotated(360*FMath::Lerp(Start,End,double(I)/Count));
                Triangle(Mid,Mid+A*89,Mid+B*89,Disc);
                Triangle(Mid+A*89,Mid+A*105,Mid+B*105,InkColor);
                Triangle(Mid+B*105,Mid+B*89,Mid+A*89,InkColor);
                A=B;
            }
        };
        const double Fraction=M.Time/10.;
        Arc(0,Fraction,RedInk);
        Arc(Fraction,1,FLinearColor(FColor(51,65,94)));
        Flush();
        const int Cell=FinalClock::Digit(M.Time)-1;
        const float Zoom=FinalClock::Pop(CountdownTick-M.Time);
        Tile(Mid,V2(256,256)*Zoom,{256.*(Cell%4),256.*(Cell/4)},{256,256},FLinearColor::White);
        Tag(false,Mid.Y+113);
        DPI=BaseDPI;
        Origin=V2(Canvas->SizeX*.5,0);
    }
    // Paint the plate last so the drop and pulse never obscure the clock.
    const int Tenth=FinalClock::Tenths(M.Time);
    Origin.X+=40*BaseDPI;
    Rect(-118,38,236,84,RedInk);
    Rect(-115,41,230,78,NavyInk);
    Glyph(0,-57,80,1,RedInk);
    Glyph(10,-31,80,1,RedInk);
    Glyph(Tenth/100,-6,80,1,RedInk);
    Glyph(Tenth/10%10,27,80,1,RedInk);
    Glyph(11,49,99,.55f,RedInk);
    Glyph(Tenth%10,65,87,.55f,RedInk);
    return true;
}

#if WITH_EDITOR
#include "AudioDevice.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// -CountdownProof with -DeterministicAudio. Capture the submix directly and
// save raw BGRA frames to avoid a synchronous PNG encode on every render.
void ACourtHUD::RecordCountdown()
{
    if (CountdownFrame<0) return;
    // The 5.9 non-realtime renderer latches the startup delta (1/30) at
    // device initialization, before -fps=60 takes effect. Mix once per pair
    // of fixed harness frames, starting at tipoff so the song stays in sync.
    static IConsoleVariable* RenderTick=IConsoleManager::Get().FindConsoleVariable(TEXT("au.nrt.RenderEveryTick"));
    if (RenderTick) RenderTick->Set(int32(GFrameCounter%2),ECVF_SetByCode);
    static const bool FullMatch = FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof"));
    if (!FullMatch && M.Time>12) return;
    auto* Device=GetWorld()->GetAudioDeviceRaw();
    if (!Device) return;
    const bool SpeedProof=FParse::Param(FCommandLine::Get(),TEXT("SpeedProof"));
    const FString Dir=FParse::Param(FCommandLine::Get(),TEXT("TripleThreatProof")) ?
        FPaths::ProjectSavedDir()/TEXT("TripleThreatProof")/FString::FromInt(M.Audit.Seed) :
        FPaths::ProjectSavedDir()/(M.TeamSize==3 && FullMatch ? TEXT("ExhibitionProof") :
        CourtView.IsBehindPlay() && FullMatch ? TEXT("BehindPlayProof") :
        SpeedProof ? TEXT("SpeedProof") :
        FullMatch ? TEXT("FullMatchProof") : TEXT("CountdownProof"));
    if (!CountdownFrame)
    {
        IFileManager::Get().MakeDirectory(*Dir,true);
        Device->StartRecording(nullptr,FullMatch ? M.Time+10.f : 16.f);
        CountdownCapture=UGameViewportClient::OnScreenshotCaptured().AddLambda(
            [Dir,Index=0](int32 W,int32 H,const TArray<FColor>& Pixels) mutable {
                if (!Index) UE_LOG(LogTemp,Display,TEXT("COUNTDOWN frame %dx%d"),W,H);
                const FString Path=Dir/FString::Printf(TEXT("frame%04d.bgra"),Index++);
                FFileHelper::SaveArrayToFile(TArrayView64<const uint8>(
                    reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*sizeof(FColor)),*Path);
            });
    }
    if (M.Phase==EPlay::Final && !HoldingScore() && Age-FinalAt>=2.25f)
    {
        UGameViewportClient::OnScreenshotCaptured().Remove(CountdownCapture);
        float Channels=0,Rate=0;
        const auto& Samples=Device->StopRecording(nullptr,Channels,Rate);
        UE_LOG(LogTemp,Display,TEXT("COUNTDOWN frames=%d samples=%d channels=%.0f rate=%.0f"),
            CountdownFrame,Samples.Num(),Channels,Rate);
        FFileHelper::SaveArrayToFile(TArrayView64<const uint8>(
            reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(float)),*(Dir/TEXT("mix.f32")));
        if (RenderTick) RenderTick->Set(1,ECVF_SetByCode);
        CountdownFrame=-1;
        return;
    }
    FScreenshotRequest::RequestScreenshot(false);
    ++CountdownFrame;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFinalCountdownTest,"T3.HUD.FinalCountdown",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFinalCountdownTest::RunTest(const FString&)
{
    TestEqual(TEXT("Drop"),FinalClock::Digit(10),10);
    TestEqual(TEXT("Clock at reference frame"),FinalClock::Tenths(7.4f),74);
    TestEqual(TEXT("Reference digit"),FinalClock::Digit(7.4f),7);
    TestEqual(TEXT("Last red digit"),FinalClock::Digit(.03f),1);
    TestEqual(TEXT("Horn"),FinalClock::Tenths(0),0);
    TestEqual(TEXT("Pulse"),FinalClock::Pop(0),1.4f);
    TestEqual(TEXT("Settled"),FinalClock::Pop(.15f),1.f);
    return true;
}
#endif
