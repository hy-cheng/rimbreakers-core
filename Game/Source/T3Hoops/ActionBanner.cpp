#include "ActionBanner.h"
#include "Hoops.h"
#include "FrontAudio.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "TextureResource.h"
#include "UnrealClient.h"

namespace ActionArt
{
static TAutoConsoleVariable<float> Scale(TEXT("rb.Banner.Scale"),1.f,TEXT("Multiplier on the approved 80% layout"));
static TAutoConsoleVariable<float> Hold(TEXT("rb.Banner.Hold"),1.2f,TEXT("Seconds between entrance and exit"));
static TAutoConsoleVariable<int32> Poster(TEXT("rb.Banner.Posterized"),1,TEXT("Enable POSTERIZED!"));
static TAutoConsoleVariable<int32> Slam(TEXT("rb.Banner.Slam"),1,TEXT("Enable SLAM!"));
static TAutoConsoleVariable<int32> Three(TEXT("rb.Banner.Three"),1,TEXT("Enable THREE!"));
static TAutoConsoleVariable<int32> Rejected(TEXT("rb.Banner.Rejected"),1,TEXT("Enable REJECTED!"));
static TAutoConsoleVariable<int32> Tipped(TEXT("rb.Banner.Tipped"),1,TEXT("Enable TIPPED!"));
static TAutoConsoleVariable<int32> Stolen(TEXT("rb.Banner.Stolen"),1,TEXT("Enable STOLEN!"));
static TAutoConsoleVariable<int32> Ankles(TEXT("rb.Banner.Ankles"),1,TEXT("Enable ankle breaker callouts"));
static TAutoConsoleVariable<int32> Ultimate(TEXT("rb.Banner.Ultimate"),1,TEXT("Enable Ultimate payoff callouts"));
static TAutoConsoleVariable<int32> LaidOut(TEXT("rb.Banner.LaidOut"),1,TEXT("Enable hard screen knockdowns"));
static TAutoConsoleVariable<int32> Buzzer(TEXT("rb.Banner.BuzzerBeater"),1,TEXT("Enable shots made at the horn"));
static const TCHAR* const Names[] = {TEXT("Posterized"),TEXT("Slam"),TEXT("Three"),TEXT("Rejected"),TEXT("Ankles"),TEXT("BuzzerBeater"),TEXT("LaidOut"),TEXT("Tipped"),TEXT("Stolen"),TEXT("Tag")};
static constexpr float Enter=FActionBannerQueue::Enter, Exit=FActionBannerQueue::Exit;
}

void ACourtHUD::LoadActionBanners()
{
    GConfig->GetString(TEXT("ActionBanners"),TEXT("BuzzerTag"),BuzzerTag,GGameIni);
    FString Variant;
    GConfig->GetString(TEXT("ActionBanners"),TEXT("AnkleVariant"),Variant,GGameIni);
    for (const TCHAR* Name:FCompactHUD::FScreenBubble::Art)
        TauntArt.Add(LoadObject<UTexture2D>(nullptr,*FCompactHUD::FScreenBubble::Asset(Name)));
    for (const TCHAR* Name : ActionArt::Names)
    {
        if (BannerArt.Num()==int(EActionBanner::Ankles) && Variant==TEXT("AnkleBreaker"))
            Name=TEXT("AnkleBreaker");
        const FString Path = FString::Printf(TEXT("/Game/Hoops/Banners/%s.%s"),Name,Name);
        BannerArt.Add(LoadObject<UTexture2D>(nullptr,*Path));
    }
}

void ACourtHUD::BindActionBanners()
{
    ActionBanners={};
    GuardRead={};
    CompactHUD={};
    M.UI_InputDenied.RemoveAll(this);
    M.UI_InputDenied.AddWeakLambda(this,[this](int I,int Reason){
        if (Auto || (!FCompactHUD::ShowsPower(M) && Reason==int(EInputDeny::SkillNoPower))) return;
        Inputs.Deny(M,I,EInputDeny(Reason),Age);
        FrontAudio::Play(this,FrontAudio::ECue::Back);
    });
    M.PowerSpent.RemoveAll(this);
    if (FCompactHUD::ShowsPower(M))
        M.PowerSpent.AddWeakLambda(this,[this](int Team,int Segment){
            CompactHUD.Burst[Team]={Segment,Age};
        });
    M.OnScreenCall.RemoveAll(this);
    M.OnScreenCall.AddWeakLambda(this,[this](int32 Handler){
        if (M.TeamSize==3 && M.IsPlayer(Handler)) CompactHUD.Call.Show(Handler,Age);
    });
    M.OnContainmentStarted.RemoveAll(this);
    M.OnContainmentEnded.RemoveAll(this);
    M.OnContainmentStarted.AddWeakLambda(this,[this](int H,int D){
        GuardRead.Started(H,D,M.Id,M.Live);
    });
    M.OnContainmentEnded.AddWeakLambda(this,[this](int H,int D){
        GuardRead.Ended(H,D,M.Live);
    });
    UltimateBannerArt.Reset(M.PlayerCount());
    for (int I:M.Players())
        UltimateBannerArt.Add(LoadObject<UTexture2D>(nullptr,*FActionBanner::UltimateTexture(M.Data[I].Id)));
    M.UI_BuzzerBeater.RemoveAll(this);
    M.UI_BuzzerBeater.AddWeakLambda(this,[this](int32 Shooter,int32 Points){
        if (Points>0) ActionBanners.HornShooter=Shooter;
    });
    M.OnUltimateResolved.RemoveAll(this);
    M.OnUltimateResolved.AddWeakLambda(this,[this](int32 Athlete){
        ActionBanners.ResolvedAthlete=Athlete;
    });
    M.UI_LaidOut.RemoveAll(this);
    M.UI_LaidOut.AddWeakLambda(this,[this](int32 Screener,int32 Defender){
        if (ActionArt::LaidOut.GetValueOnGameThread())
            ActionBanners.Receive({EActionBanner::LaidOut,Screener,Defender,M.Live},M.Id);
    });
    M.UI_AnkleBreaker.RemoveAll(this);
    M.UI_AnkleBreaker.AddWeakLambda(this,[this](int32 Handler,int32 Defender){
        if (ActionArt::Ankles.GetValueOnGameThread())
            ActionBanners.Ankle(Handler,Defender,M.Id,M.Live);
    });
}

void ACourtHUD::UpdateActionBanners(const FActionBanner& Before,int Possession)
{
    if (!ActionArt::Buzzer.GetValueOnGameThread()) ActionBanners.HornShooter=INDEX_NONE;
    if (!ActionArt::Ultimate.GetValueOnGameThread() && ActionBanners.HornShooter!=INDEX_NONE)
        ActionBanners.ResolvedAthlete=INDEX_NONE;
    ActionBanners.EndStep(Before,M.Action,Possession,M.Live,M.TeamSize==3 ? Age : -1.f);
    AdvanceActionBanners();
}

void ACourtHUD::AdvanceActionBanners()
{
    ActionBanners.Advance(BannerNow(),ActionArt::Enter+FMath::Max(0.f,ActionArt::Hold.GetValueOnGameThread())+ActionArt::Exit,M.TeamSize==3 ? Age : -1.f);
}

#if WITH_EDITOR
void ACourtHUD::RecordActionBanner()
{
    // The first live call supplies a continuous 60 Hz clip. Save later calls once each.
    const auto& Call = ActionBanners.Active;
    if (Call.Kind == EActionBanner::None) return;
    const FString Label = Call.Kind==EActionBanner::Ultimate ? TEXT("Ultimate") : ActionArt::Names[int(Call.Kind)];
    if (BannerFrame < 110)
    {
        FScreenshotRequest::RequestScreenshot(Capture/FString::Printf(TEXT("Action-%03d.png"),BannerFrame++),false,false);
    }
    else if (M.Live-Call.Started >= .25f && M.Live-Call.Started < .4f && !Saved.Contains(Label))
    {
        FScreenshotRequest::RequestScreenshot(Capture/(Label+TEXT(".png")),false,false);
        Saved.Add(Label);
    }
}
#endif

float ACourtHUD::DrawActionBanner()
{
    const auto& Call = ActionBanners.Active;
    if (Call.Kind == EActionBanner::None) return 0;
    const int Index = int(Call.Kind);
    const bool Stop=M.TeamSize==3 && Call.Defensive();
    const float AgeS=Stop ? Age-ActionBanners.StopAt : BannerNow()-Call.Started;
    const bool AtHorn=Call.Kind==EActionBanner::Buzzer;
    const float HoldS=AtHorn ? FActionBannerQueue::BuzzerHold : FMath::Max(0.f,ActionArt::Hold.GetValueOnGameThread());
    const float Out=Stop ? 1-ActionBanners.StopAlpha(Age) :
        FMath::Max(0.f,(AgeS-ActionArt::Enter-HoldS)/ActionArt::Exit);
    const bool Payoff=Call.Kind==EActionBanner::Ultimate;
    UTexture2D* Art=Payoff ? UltimateBannerArt[Call.Hero].Get() : BannerArt[Index].Get();
    if (Out >= 1 || !Art || !BannerArt.Last()) return 0;
    const TAutoConsoleVariable<int32>* Enabled[] = {&ActionArt::Poster,&ActionArt::Slam,&ActionArt::Three,&ActionArt::Rejected,&ActionArt::Ankles,&ActionArt::Buzzer,&ActionArt::LaidOut,&ActionArt::Tipped,&ActionArt::Stolen,&ActionArt::Ultimate};
    static_assert(UE_ARRAY_COUNT(Enabled)==int(EActionBanner::None));
    if (!Enabled[Index]->GetValueOnGameThread()) return 0;

    // Same reference-space scaling as the rest of the Canvas HUD. Anchor to the lower edge on ultrawide.
    const float DPI = FMath::Min(Canvas->SizeX/1920.f,Canvas->SizeY/1080.f);
    const float Unit = DPI*(Call.QuickStop() ? .56f : .8f)*FMath::Clamp(ActionArt::Scale.GetValueOnGameThread(),.1f,2.f);
    const float T = FMath::Min(1.f,AgeS/ActionArt::Enter)-1;
    const float Offset = -T*T*(2.7f*T+1.7f);
    // Animate in place. Re-selecting a dock from the projected dribble every
    // frame used to teleport the call between the centre and both corners.
    if (Stop && Call.QuickStop() && !ActionBanners.StopDock)
    {
        const V2 Pixel(Project(VisualBall*100));
        ActionBanners.Dock(Pixel.X/Canvas->SizeX,Pixel.Y>Canvas->SizeY-330*DPI);
    }
    const double DockX=Stop && Call.QuickStop() ? ActionBanners.StopDock : .5;
    const V2 Center(Canvas->SizeX*DockX,Canvas->SizeY-22*DPI+Unit*(Stop ? -130.f : 320*Offset-130));
    const float Zoom=Unit*(Stop ? FComicPulse::Pop(AgeS) : 1+.22f*Out);
    auto At = [&](V2 P){ return Center+(P-V2(500,130))*Zoom; };
    auto Color = [&](const TCHAR* HexCode){
        FLinearColor C = FLinearColor::FromSRGBColor(FColor::FromHex(HexCode));
        C.A = 1-Out;
        return C;
    };
    const auto Dark = Color(TEXT("0B111C"));
    auto TeamInk = FLinearColor::FromSRGBColor(RingTheme.TeamPalette(M.TeamOf(Call.Hero)));
    TeamInk.A = 1-Out;
    const auto WhiteInk = Color(TEXT("FFFFFF"));
    const V2 Corner = At({0,0});
    DrawTexture(Art,Corner.X,Corner.Y,1000*Zoom,260*Zoom,0,0,1,1,WhiteInk);

    // K2_DrawTriangle defaults to opaque. Explicit blending preserves the glyph
    // transparency and the fade on every layer. The final atlas cell is solid white.
    auto Triangles = [&](UTexture2D* Image, const TArray<FCanvasUVTri>& Tris){
        if (Tris.IsEmpty() || !Image || !Image->GetResource()) return;
        FCanvasTriangleItem Item(Tris,Image->GetResource());
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    };
    const V2 Solid(.9375,.875);
    // A clipped triangle fan samples the existing portrait without a square backing.
    auto Disc = [&](V2 Mid, float Radius, FLinearColor Tint, UTexture2D* Face = nullptr){
        TArray<FCanvasUVTri> Fan;
        constexpr int Sides = 80;
        Fan.Reserve(Sides);
        const double Aspect = Face ? double(Face->GetSizeX())/Face->GetSizeY() : 1.;
        const V2 Span(FMath::Min(1.,1./Aspect),FMath::Min(1.,Aspect));
        const V2 UV(.5,.35+.15*Span.Y);
        V2 A(1,0);
        for (int N=1; N<=Sides; ++N)
        {
            const V2 B = V2(1,0).GetRotated(360.*N/Sides);
            auto& Tri = Fan.AddDefaulted_GetRef();
            Tri.V0_Pos=At(Mid);
            Tri.V1_Pos=At(Mid+A*Radius);
            Tri.V2_Pos=At(Mid+B*Radius);
            Tri.V0_UV=UV;
            Tri.V1_UV=UV+A.GetRotated(6)*Span*.5;
            Tri.V2_UV=UV+B.GetRotated(6)*Span*.5;
            Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Tint;
            if (!Face) Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=Solid;
            A=B;
        }
        Triangles(Face ? Face : BannerArt.Last().Get(),Fan);
    };
    Disc({113,143},111,Dark);
    Disc({105,135},111,Dark);
    Disc({105,135},105,TeamInk);
    Disc({105,135},95,WhiteInk,Portraits[Call.Hero]);

    FString Label = HeroUI::DisplayName(M.Data[Call.Hero]);
    const int Join = Label.Len();
    if (Payoff || AtHorn) Label+=TEXT(" \u00B7 ");
    else if (Call.Other >= 0)
        Label += Call.Kind==EActionBanner::LaidOut ? TEXT(" LAID OUT ") :
                 Call.Kind==EActionBanner::Ankles ? TEXT(" BROKE ") :
                 Call.Kind==EActionBanner::Poster ? TEXT(" OVER ") : TEXT(" ON ");
    const int EndJoin = Label.Len();
    if (Payoff) Label+=M.Data[Call.Hero].UltimateName.ToUpper();
    else if (AtHorn) Label+=BuzzerTag;
    else if (Call.Other >= 0) Label += HeroUI::DisplayName(M.Data[Call.Other]);

    // Barlow Semi Condensed ExtraBold, 28px with 4px tracking. See Build/Banners/Bake.py.
    static const FString Glyphs(TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ-\u00C8"));
    static constexpr int Advance[] = {21,20,19,20,18,18,19,20,11,18,20,18,22,20,20,19,19,20,18,19,20,20,26,20,20,18,14,18};
    const auto TextInk = Color(TEXT("F7F9FC")), LinkInk = Color(TEXT("8FA3BF"));
    TArray<FCanvasUVTri> Letters;
    float X = 280, DotX=0;
    auto TagPoint = [&](float U,float V){ return At({U-.21256*(V-226),V}); };
    for (int I=0; I<Label.Len(); ++I)
    {
        if (Label[I]==0x00B7) { DotX=X+5; X+=11; continue; }
        int G;
        if (!Glyphs.FindChar(Label[I],G)) { X+=10; continue; }
        const float Left = X+(Advance[G]-4)*.5f-16;
        const V2 UV((G%8)/8.,(G/8)/4.);
        auto& A = Letters.AddDefaulted_GetRef();
        A.V0_Pos=TagPoint(Left,210); A.V1_Pos=TagPoint(Left+32,210); A.V2_Pos=TagPoint(Left,242);
        A.V0_UV=UV; A.V1_UV=UV+V2(.125,0); A.V2_UV=UV+V2(0,.25);
        A.V0_Color=A.V1_Color=A.V2_Color=I>=Join && I<EndJoin ? LinkInk : TextInk;
        FCanvasUVTri B=A;
        B.V0_Pos=TagPoint(Left+32,242); B.V0_UV=UV+V2(.125,.25);
        Swap(B.V1_Pos,B.V2_Pos); Swap(B.V1_UV,B.V2_UV);
        Letters.Add(B);
        X+=Advance[G];
    }
    auto Strip = [&](float L,float R,FLinearColor Tint){
        FCanvasUVTri A{};
        A.V0_Pos=TagPoint(L,206); A.V1_Pos=TagPoint(R,206); A.V2_Pos=TagPoint(L,246);
        A.V0_Color=A.V1_Color=A.V2_Color=Tint;
        A.V0_UV=A.V1_UV=A.V2_UV=Solid;
        FCanvasUVTri B=A;
        B.V0_Pos=TagPoint(R,246); Swap(B.V1_Pos,B.V2_Pos);
        Triangles(BannerArt.Last(),{A,B});
    };
    Strip(250,258,TeamInk);
    Strip(258,X+22,Dark);
    if (DotX>0) Disc({DotX,226},3,LinkInk);
    Triangles(BannerArt.Last(),Letters);
    return (Canvas->SizeY-Corner.Y)/DPI;
}
