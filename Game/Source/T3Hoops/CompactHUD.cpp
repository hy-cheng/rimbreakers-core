#include "CompactHUD.h"
#include "CourtGlyphs.h"
#include "CourtControls.h"
#include "TrioCues.h"
#include "CourtPaint.h"
#include "CourtGlyphDraw.h"
#include "Engine/TextureRenderTarget2D.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/Images/SImage.h"
#include "UObject/StrongObjectPtr.h"

using namespace CourtPaint;

FChipLayout::FChipLayout(const FPlayerRingTheme& T,int Count)
{
    Pitch=((1920-T.ScoreWidth)/2-T.ChipGap-T.ChipMargin)/Count;
    Scale=Pitch/(T.ChipBase*T.Aspect+2*T.ChipPadding+4);
    Height=T.ChipBase*Scale;
    Width=T.Aspect*Height;
    Left=T.ChipMargin+(Pitch-Width)/2;
    Top=T.ChipTop+T.ChipPadding*Scale;
    BarTop=Top+Height+11*Scale;
    HintTop=BarTop+T.ChipTurbo+3*Scale;
    HintHeight=T.HintSize*Scale;
}

V2 FChipLayout::Corner(int Team,int Index) const
{
    const float X=Left+Pitch*Index;
    return {Team ? 1920-X-Width : X,Top};
}

float FCompactHUD::FControlMarker::Scale(int Driver,float Now)
{
    if (Device!=Driver) { Device=Driver; Changed=Now; }
    return Device<0 ? 0.f : .72f+.28f*FMath::SmoothStep(0.f,.15f,Now-Changed);
}

V2 FCompactHUD::FControlMarker::Anchor(V2 Head,V2 Extent,float Top,const FPlayerRingTheme& Theme,V2& Direction)
{
    // Include the rotated arrow footprint, POWER label and shatter clearance.
    const double Pad=38;
    // The taller corner chips do not occupy the open court below the scoreboard.
    const double Corner=(Extent.X-Theme.ScoreWidth)*.5+Pad;
    const bool UnderChips=Head.X<Corner || Head.X>Extent.X-Corner;
    const double Low=UnderChips ? Top+Pad+Theme.PowerClearance : 126.+Pad;
    const double High=Extent.Y-Theme.BarMargin-Theme.BarHeight-Theme.PowerClearance-Pad;
    V2 Clamped(FMath::Clamp(Head.X,Pad,Extent.X-Pad),FMath::Clamp(Head.Y-42.,Low,High));
    // If the crown is already inside the HUD, point from beside it, never over the torso.
    if (Clamped.Y>Head.Y-32 && Head.X>=0 && Head.X<=Extent.X && Head.Y>=0)
    {
        const double Side=Head.X<Extent.X*.5 ? 1. : -1.;
        Clamped.X+=Side*96;
        if (UnderChips && Clamped.X>=Corner && Clamped.X<=Extent.X-Corner)
            Clamped.Y=FMath::Max(126.+Pad,Head.Y-42.);
    }
    Direction=Head.Equals(Clamped) ? V2(0,1) : (Head-Clamped).GetSafeNormal();
    return Clamped;
}

void FCompactHUD::FControlMarker::ClearContact(V2& At,V2& Aim,V2 Head,V2 Extent,V2 Ball,V2 Palm)
{
    // Reserve the hand and ball together, including the first part of the deflection.
    double Left=At.X,Right=At.X;
    for (const V2 Point:{Ball,Palm})
    {
        if (FMath::Abs(Point.Y-At.Y)>76 || FMath::Abs(Point.X-At.X)>148) continue;
        Left=FMath::Min(Left,Point.X-78);
        Right=FMath::Max(Right,Point.X+78);
    }
    if (Left==At.X || Right==At.X) return;
    const bool GoLeft=Right>Extent.X-38 || (Left>=38 && Head.X<Extent.X*.5);
    At.X=GoLeft ? Left : Right;
    Aim=(Head-At).GetSafeNormal();
}

void FCompactHUD::Arrow(UCanvas* Canvas,const FPlayerRingTheme& T,int Team,V2 Center,V2 Direction,
    const FString& Label,float Scale) const
{
    FCompactPaint P(Canvas);
    const V2 Right(Direction.Y,-Direction.X);
    auto Layer=[&](float Pad,float Drop,FColor Ink){
        auto Pt=[&](double X,double Y){return Center+V2(0,Drop)+(Right*X+Direction*Y)*Scale;};
        const float W=19+Pad,H=20+Pad;
        P.Fill({Pt(-W,-H),Pt(W,-H),Pt(W,4+Pad),Pt(-W,4+Pad)},Ink);
        P.Fill({Pt(-26-Pad*1.5,2-Pad),Pt(26+Pad*1.5,2-Pad),Pt(0,22+Pad)},Ink);
    };
    Layer(3,4,T.Navy);
    Layer(2,0,T.Navy);
    Layer(0,0,T.TeamPalette(Team));
    P.Flush();
    const V2 Caption=Center-Direction*(7*Scale);
    for (const V2 Offset:{V2(-1.5,0),V2(1.5,0),V2(0,-1.5),V2(0,1.5)})
        P.Label(Label,Caption+Offset*Scale,21*Scale,T.Navy);
    P.Label(Label,Caption,21*Scale,FColor::White);
}

static FString AbilityHint(const FString& Key,const FAbilityCopy& Copy)
{
    return Copy.UseWhen.IsEmpty() ? Key : Key+TEXT(" \u00b7 ")+Copy.UseWhen;
}

// Wrap at the nearest word boundary and fit each line to its own chip.
static void DrawAbilityHint(FCompactPaint& P,const FString& Text,V2 Center,float Width,float Height,
    FColor Color,float Alpha,bool Wrap)
{
    auto Font=FCoreStyle::GetDefaultFontStyle("Bold",Height*P.S*.72f);
    Font.FontObject=GEngine->GetLargeFont();
    auto Line=[&](const FString& Words,double Offset)
    {
        FCourtPromptItem Item((Center+V2(0,Offset))*P.S,FText::FromString(Words),Font,
            FLinearColor(Color).CopyWithNewOpacity(Alpha));
        Item.bCentreX=Item.bCentreY=true;
        Item.Scale.X=FMath::Min(1.,Width*P.S/FMath::Max(1.,double(Item.GetTextSize(1).X)));
        Item.Paint(P.Canvas);
    };
    int Split=INDEX_NONE;
    if (Wrap)
        for (int J=1;J<Text.Len()-1;++J)
            if (Text[J]==' ' && (Split<0 || FMath::Abs(2*J-Text.Len())<FMath::Abs(2*Split-Text.Len()))) Split=J;
    if (Split<0) Line(Text,0);
    else
    {
        Line(Text.Left(Split),-Height*.55);
        Line(Text.Mid(Split+1),Height*.55);
    }
}

static FString UltimateKey(int Count,const FCourtGlyphs& Device)
{
    const FString Key=FCourtBindings::Get(Count).Ultimate.Label(Device);
    return Device.IsPad() ? Key : TEXT("[")+Key+TEXT("]");
}

static FString UltimatePrompt(const FMatch& M,int I,const FCourtGlyphs& Device)
{
    return M.AutoUltimate(I) ? FString(TEXT("AUTO")) : UltimateKey(M.TeamSize,Device);
}

static float UltimateHintAlpha(const FCardState& Card,bool HumanTeam,bool Local,float FrameAlpha)
{
    if (!HumanTeam || !Card.Full) return 0.f;
    if (!Card.CanFire) return .55f;
    return Local ? FrameAlpha : .6f;
}

// Slate evaluates MD_UI once per visible frame. All hot portraits sample the
// same small transparent target on the existing HUD canvas, including offscreen captures.
struct FThirdRailImage
{
    const V2 Resolution{384,352};
    TStrongObjectPtr<UMaterialInstanceDynamic> Material;
    TStrongObjectPtr<UTextureRenderTarget2D> Target;
    FSlateBrush Brush;
    TSharedPtr<SImage> Image;
    FWidgetRenderer* Renderer=nullptr;
    float Last=-1;

    FThirdRailImage()
    {
        auto* Source=LoadObject<UMaterial>(nullptr,TEXT("/Game/Hoops/Banners/M_ThirdRail.M_ThirdRail"));
        if (!Source || !FApp::CanEverRender()) return;
        Material.Reset(UMaterialInstanceDynamic::Create(Source,GetTransientPackage()));
        Target.Reset(FWidgetRenderer::CreateTargetFor(Resolution,TF_Bilinear,false));
        Brush.SetResourceObject(Material.Get());
        Image=SNew(SImage).Image(&Brush);
        Renderer=new FWidgetRenderer(false,true);
    }
    ~FThirdRailImage() { if (Renderer) BeginCleanup(Renderer); }

    void Paint(FCompactPaint& P,V2 A,V2 Size,float Radius,float Age,float Alpha)
    {
        if (!Renderer || !Target.IsValid()) return;
        if (Last!=Age)
        {
            Material->SetScalarParameterValue(TEXT("Clock"),Age);
            Material->SetScalarParameterValue(TEXT("AspectRatio"),Size.X/Size.Y);
            Material->SetScalarParameterValue(TEXT("CornerRatio"),Radius/Size.Y);
            Renderer->DrawWidget(Target.Get(),Image.ToSharedRef(),Resolution,0.f);
            Last=Age;
        }
        const V2 Pad=V2(.2,.5)*Size.Y;
        FCanvasTileItem Tile((A-Pad)*P.S,Target->GetResource(),(Size+V2(.4,.5)*Size.Y)*P.S,
            FLinearColor(Alpha,Alpha,Alpha,Alpha));
        Tile.BlendMode=SE_BLEND_AlphaComposite;
        P.Canvas->DrawItem(Tile);
    }
};

void FCompactHUD::Chip(UCanvas* Canvas,const FPlayerRingTheme& T,const FMatch& M,
    int I,UTexture2D* Art,bool Local,bool Target,bool HumanTeam,const struct FCourtGlyphs& Glyphs,float Age,float Denied)
{
    FCompactPaint P(Canvas);
    const int Team=M.TeamOf(I);
    const FChipLayout L(T,M.TeamSize);
    const V2 A=L.Corner(Team,I-M.First(Team)), Size(L.Width,L.Height);
    const float K=L.Scale,R=T.CornerFraction*L.Height;
    const FColor TeamInk=T.TeamPalette(Team);
    const auto& Card=Cards[I];
    const bool Ready=Card.CanFire,Locked=M.IsLockedDown(I) || M.IsContained(I);
    const float Charge=FMath::Clamp(float(M.Charge(I,true))/FMath::Max(1,M.ChargeCost(I,true)),0.f,1.f);
    auto Frame=[&](double Offset){return RoundPath(A-V2(Offset,Offset)*K,Size+V2(2,2)*Offset*K,R+Offset*K);};
    const auto Path=Frame(0);
    for (int J=4;J>0;--J)
        P.Fill(RoundPath(A+V2(-J,4-J)*K,Size+V2(2*J,2*J)*K,R+J*K),T.Navy,.17f);
    const float HeatAlpha=Heat[I].Update(M.TeamSize==3 && M.A[I].Hot,Age);
    if (HeatAlpha>0)
    {
        P.Flush();
        if (!Fire) Fire=MakeShared<FThirdRailImage>();
        Fire->Paint(P,A,Size,R,Age,HeatAlpha);
    }
    P.Fill(Path,T.Navy);
    P.Flush();
    if (Art && Art->GetResource())
    {
        auto UV=[&](V2 Pt){
            V2 Q=(Pt-A)/Size;
            Q.Y=(Q.Y-.12)/T.Aspect+.12;
            return WinnerUV(M.Data[I].Id,Q);
        };
        const V2 Mid=A+Size*.5;
        for (int J=1;J<Path.Num();++J)
        {
            P.Tri(Mid,Path[J-1],Path[J],FLinearColor::White);
            auto& Face=P.Batch.Last();
            Face.V0_UV=UV(Mid); Face.V1_UV=UV(Path[J-1]); Face.V2_UV=UV(Path[J]);
        }
        P.Flush(Art);
    }
    if (Locked) P.Fill(Path,T.Alert,.39f);
    if (Denied>0) { P.Fill(Path,T.Alert,.5f*Denied); P.Line(Frame(12),T.Alert,5*K,Denied); }
    const auto Dial=Frame(3.5);
    const float Pulse=Ready ? .5f-.5f*FMath::Cos(2*PI*Age/T.ReadyPeriod) : 0.f;
    const float FrameAlpha=.72f+.28f*Pulse;
    if (Local || Ready || Target)
        for (int J=4;J>0;--J)
            P.Line(Dial,Local ? FColor::White : T.Gold,(7+J*3)*K,Local ? .095f : .03f+.075f*Pulse);
    P.Line(Dial,T.Navy,5*K,.9f);
    P.Line(Dial,TeamInk,T.FrameWidth*K,.38f);
    P.Line(Dial,Card.Full ? T.Gold : TeamInk,T.FrameWidth*K,Ready ? FrameAlpha : 1,Charge);
    if (Locked || Target) P.Line(Frame(6.5),Locked ? T.Alert : T.Receiver,2*K);
    if (Local) P.Line(Frame(8),FColor::White,T.ControlWidth*K);
    if (ShowsPower(M))
    {
        const V2 Pip=A+V2(L.Width-3*K,3*K);
        auto Dot=RoundPath(Pip-V2(6,6)*K,V2(12,12)*K,6*K);
        P.Fill(Dot,M.CanSpendPower(I) && M.A[I].Free() && !M.Paused && M.LivePlay() ? T.Lime : T.Navy);
        P.Line(Dot,T.Navy,1.6f*K);
    }
    if (Ready)
    {
        const V2 U=A+V2(2,3)*K;
        FPath Mark;
        for (auto Pt:T.ReadyMark(FVector2f(U),.65f*K)) Mark.Add(V2(Pt));
        P.Line(Mark,T.Navy,7*K);
        P.Line(Mark,T.Gold,3.5f*K);
    }
    if (M.IsLockedDown(I))
    {
        const float Beat=.5f+.5f*FMath::Sin(2*PI*T.PulseHz*Age);
        const V2 Center=A+V2(L.Width*.5,L.Height*.84);
        const V2 Band(L.Width+4*K,L.Height*.24);
        const auto Ribbon=RoundPath(Center-Band*.5,Band,4*K);
        P.Fill(Ribbon,T.Navy);
        P.Fill(Ribbon,T.Alert,.62f+.25f*Beat);
        P.Line(Ribbon,T.Navy,2*K);
        P.Flush();
        P.Label(TEXT("LOCKDOWN"),Center,L.Width*.145f,FColor::White);
    }
    const V2 Bar(A.X,L.BarTop);
    const float Fuel=T.TurboFraction(M,I);
    // CourtPaint already scales 1080p pixels. Only the width follows the portrait layout.
    const float BarHeight=T.ChipTurbo;
    const auto Track=RoundPath(Bar,V2(L.Width,BarHeight),BarHeight/2);
    P.Fill(Track,T.Navy);
    if (Fuel<=0) P.Line(Track,T.TurboInk(Fuel),1.4f);
    else P.Fill(RoundPath(Bar,V2(L.Width*Fuel,BarHeight),BarHeight/2),T.TurboInk(Fuel));
    const float HintAlpha=UltimateHintAlpha(Card,HumanTeam,Local,FrameAlpha);
    if (HintAlpha>0)
    {
        const float H=L.HintSpace(Ready);
        const V2 Center(A.X+L.Width*.5,L.HintTop+H*.5);
        const FString Key=UltimatePrompt(M,I,Glyphs);
        const float W=Ready ? H*(Key==TEXT("AUTO") ? 3 : 2) : L.Width;
        const auto Badge=RoundPath(Center-V2(W,H)*.5,V2(W,H),H*.28);
        P.Fill(Badge,T.Navy);
        if (Ready) P.Fill(Badge,T.Gold,HintAlpha);
        else P.Line(Badge,T.Gold,K,HintAlpha);
        P.Flush();
        if (Ready) P.Label(Key,Center,H*.82,T.Navy,HintAlpha);
        else
        {
            const FString Hint=Card.Blocker==TEXT("after the inbound") ?
                Key+TEXT(" \u00b7 ")+Card.Blocker : AbilityHint(Key,M.Data[I].UltimateCopy);
            DrawAbilityHint(P,Hint,Center,W-10,H*.4f,T.Gold,HintAlpha,true);
        }
    }
    P.Flush();
}

// Spectator and CPU meters have no local input owner.
static bool PowerHintReady(const FMatch& M,int Team,int Athlete)
{
    if (M.IsPlayer(Athlete)) return M.CanSpendPower(Athlete);
    for (int I:M.TeamPlayers(Team))
        if (M.CanSpendPower(I)) return true;
    return false;
}

void FCompactHUD::Power(UCanvas* Canvas,const FPlayerRingTheme& T,const FMatch& M,
    int Team,int Athlete,const FCourtGlyphs& Glyphs,float Age,float Denied) const
{
    const int Count=M.ChargeRules().PowerSegments;
    if (!M.EarnedSpecials() || Count<=0) return;
    FCompactPaint P(Canvas);
    const int Full=M.PowerSegmentsFull(Team);
    const float Units=float(M.TeamPower(Team))/FMath::Max(1,M.ChargeRules().Signature.Cost);
    const float Span=(T.BarWidth-(Count-1)*T.SegmentGap)/Count;
    const float Y=Canvas->SizeY/P.S-T.BarMargin-T.BarHeight;
    const auto Color=T.TeamPalette(Team);
    auto At=[&](double U,double V){return V2(Team ? 1920-T.BarMargin-U : T.BarMargin+U,Y+V);};
    const float Elapsed=Age-Burst[Team].Start;
    for (int I=0;I<Count;++I)
    {
        const float X=I*(Span+T.SegmentGap);
        auto Shape=[&](float Portion,float Drop=0.f){
            const float End=X+Span*Portion;
            return FPath{At(X+T.Slant,Drop),At(End+T.Slant,Drop),At(End,T.BarHeight+Drop),
                         At(X,T.BarHeight+Drop),At(X+T.Slant,Drop)};
        };
        const bool Spent=I==Burst[Team].Segment && Elapsed>=0 && Elapsed<T.BlinkSeconds+T.ShardSeconds;
        const bool Blink=Spent && Elapsed<T.BlinkSeconds;
        const float Fill=Blink ? 1.f : FMath::Clamp(Units-I,0.f,1.f);
        const auto Plate=Shape(1);
        P.Fill(Shape(1,4),T.Navy,.5f);
        if (I<Full)
            for (int J=1;J<=3;++J) P.Line(Plate,Color,4+J*3,.09f);
        P.Fill(Plate,T.Navy,.9f);
        if (Fill>0)
        {
            const bool White=Blink && (int(4*Elapsed/T.BlinkSeconds)%2)==0;
            P.Fill(Shape(Fill),White ? FColor::White : Color,Fill<1 ? .68f : 1.f);
        }
        P.Line(Plate,I<Full ? FColor::White : Color,1.5f,I<Full ? .85f : .55f);
        if (Denied>0) { P.Fill(Plate,T.Alert,.64f*Denied); P.Line(Plate,T.Alert,3,Denied); }
        if (Spent && !Blink)
        {
            const float U=(Elapsed-T.BlinkSeconds)/T.ShardSeconds;
            for (int J=0;J<T.ShardCount;++J)
            {
                const double Wide=Span/T.ShardCount;
                const V2 Pos=At(X+(J+.5)*Wide+(J%2 ? 1 : -1)*18*U,
                    T.BarHeight*.5-(42+13*(J%4))*U+80*U*U);
                auto Point=[&](double A,double B){return Pos+V2(A*Wide,B*T.BarHeight).GetRotated((J%2 ? 1 : -1)*(130+J*23)*U);};
                P.Fill({Point(-.7,-.48),Point(.75,-.28),Point(.25,.53)},Color,1-U);
                P.Line({Point(-.7,-.48),Point(.75,-.28)},FColor::White,1.7f,1-U);
            }
        }
    }
    const bool Available=PowerHintReady(M,Team,Athlete);
    const float Hint=Available ? 1.f : .4f;
    const bool Explain=!Available && M.IsPlayer(Athlete);
    const float Width=Explain ? T.BarWidth-112 : 42;
    const V2 Center=At(111+Width*.5,-15);
    const auto Key=RoundPath(Center-V2(Width*.5,10),{Width,20},10);
    P.Fill(Key,Explain ? T.Navy : Available ? Color : FColor::White,Explain ? .9f : Hint);
    P.Line(Key,T.Navy,2);
    P.Fill({At(16,-25),At(8,-13),At(14,-13),At(11,-5),At(22,-18),At(16,-18)},Color);
    P.Flush();
    P.Label(TEXT("POWER"),At(65,-15),20,FColor::White);
    if (Explain)
        DrawAbilityHint(P,AbilityHint(Glyphs.Power(),M.Data[Athlete].SignatureCopy),Center,Width-10,16,
            FColor::White,.65f,false);
    else P.Label(Glyphs.Power(),Center,15,Available ? FColor::White : T.Navy,Hint);
}

V2 FCompactHUD::FScreenBubble::Place(V2 Head,V2 Ball,V2 Screen,float Top,int Preferred)
{
    const double Y=FMath::Clamp(Head.Y-25,Top+44.,Screen.Y-76.);
    // Keep the bubble next to the crown, clear of the control arrow and ball glow.
    const double FirstSide=Preferred ? Preferred : Head.X<Screen.X*.5 ? 1. : -1.;
    for (double Sign:{FirstSide,-FirstSide})
    {
        const V2 At(Head.X+Sign*119,Y);
        if (At.X>=88 && At.X<=Screen.X-88 &&
            (FMath::Abs(At.X-Ball.X)>155 || FMath::Abs(Y-Ball.Y)>116)) return At;
    }
    return {FMath::Clamp(Head.X,88.,Screen.X-88.),
        FMath::Clamp(Ball.Y<Screen.Y*.5 ? Ball.Y+135 : Ball.Y-135,Top+44.,Screen.Y-76.)};
}

void FCompactHUD::FScreenBubble::Draw(UCanvas* Canvas,V2 Head,V2 Ball,V2 Screen,float Top,float Now,UTexture2D* Emoji)
{
    const float Alpha=Opacity(Now);
    if (!Alpha || Screen.Y<Top+270) return;
    Head.X=FMath::Clamp(Head.X,0.,Screen.X);
    Head.Y=FMath::Clamp(Head.Y,0.,Screen.Y);
    const V2 At=Place(Head,Ball,Screen,Top,Side);
    Side=Head.X<At.X ? 1 : -1;
    const double Z=FComicPulse::Pop(Now-Start)*(.83+.17*Alpha);
    const double TailSide=Head.X<At.X ? -1. : 1.;
    const bool Taunt=Icon!=INDEX_NONE;
    const V2 Shape=Taunt ? V2(37,34) : V2(66,22);
    FCompactPaint P(Canvas);
    auto Layer=[&](double Pad,double Drop,FColor Ink)
    {
        const V2 Mid=At+V2(0,Drop);
        const V2 Half=(Shape+V2(Pad,Pad))*Z;
        P.Fill(RoundPath(Mid-Half,Half*2,18*Z),Ink,Alpha);
        P.Tri(Mid+V2(TailSide*(Shape.X*.48-Pad),Shape.Y*.6)*Z,
            Mid+V2(TailSide*(Shape.X+(Taunt ? 12 : -4)+Pad),Shape.Y+12+Pad)*Z,
            Mid+V2(TailSide*(Shape.X*.82+Pad),Shape.Y*.5)*Z,FLinearColor(Ink).CopyWithNewOpacity(Alpha));
    };
    const FColor Ink(11,17,28);
    Layer(3.5,4,Ink);
    Layer(3.5,0,Ink);
    Layer(0,0,FColor(255,246,214));
    P.Flush();
    if (Taunt && Emoji && Emoji->GetResource())
    {
        const V2 Size=V2(61,61)*Z*P.S;
        FCanvasTileItem Item(At*P.S-Size*.5,Emoji->GetResource(),Size,FLinearColor(1,1,1,Alpha));
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    }
    else P.Label(Taunt ? TEXT("!!") : TEXT("SCREEN!"),At,24*Z,Ink,Alpha);
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDunkBubbleTest,"T3.HUD.DunkBubble",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDunkBubbleTest::RunTest(const FString&)
{
    FCompactHUD::FScreenBubble Bubble;
    for (const TCHAR* Name:Bubble.Art)
        TestNotNull(Name,LoadObject<UTexture2D>(nullptr,*Bubble.Asset(Name)));
    // Ordinary, open power and alley-oop makes never start a bubble. Then
    // exercise all eight poster icons, including the wrap to the first one.
    for (int N=-3;N<=8;++N)
    {
        FMatch Game;
        Game.Start(0,119,nullptr,180,false,FString(),3);
        Game.Gain(0);
        Game.Phase=EPlay::Dunk;
        Game.Points=2;
        Game.A[0].Finish=N==-2 ? EFinish::Power : EFinish::Auto;
        Game.OopFinish=N==-1;
        Game.PosterLocked=N>0;
        const FCompactHUD::FTauntRead Before(Game);
        if (N>=0)
        {
            Game.PosterLocked=true;
            Game.PosterDefender=Game.First(1);
            Game.Action.Poster(0,Game.PosterDefender,Game.Live);
        }
        const int Previous=Bubble.Icon;
        Bubble.Finish(Before,Game,2);
        TestEqual(TEXT("No taunt before a make"),Bubble.Icon,Previous);
        Game.Basket();
        Bubble.Finish(Before,Game,3);
        TestEqual(TEXT("Dunk credited"),Game.BoxScore[0].Dunks,1);
        if (N<0)
        {
            TestTrue(TEXT("Non-posters stay silent"),Bubble.Icon==INDEX_NONE && Bubble.Opacity(3)==0);
            continue;
        }
        TestTrue(TEXT("Poster rotates through eight icons without a repeat"),
            Bubble.Handler==0 && Bubble.Icon==N%8 && Bubble.Icon!=Previous);
        for (int Frame=0;Frame<=120;++Frame)
        {
            const float Alpha=Bubble.Opacity(3+Frame/60.f);
            TestTrue(TEXT("Latched through inbound"),Frame<=111 ? FMath::IsNearlyEqual(Alpha,1.f) :
                Frame<120 ? Alpha>0 && Alpha<1 : Alpha==0);
        }
    }
    Bubble.Show(0,3.1f);
    TestTrue(TEXT("A new screen call replaces the icon"),Bubble.Icon==INDEX_NONE && Bubble.Start==3.1f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockBubbleTest,"T3.HUD.BlockBubble",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBlockBubbleTest::RunTest(const FString&)
{
    FMatch Game;
    const FName Names[]={"val_kovacs","dani_reyes","camille_laurent","amara_okafor","mina_takahashi","freya_lindqvist"};
    Game.Start(0,119,Names,180,false,FString(),3);
    FCompactHUD::FScreenBubble Bubble;
    for (bool Paid:{false,true})
    {
        Game.Gain(0);
        const int Blocker=Paid ? 3 : 5;
        const FCompactHUD::FTauntRead Before(Game);
        if (Paid) Game.ResolveStop(Blocker);
        else Game.Event(TEXT("BLOCK!"),Blocker);
        const int Previous=Bubble.Icon;
        Bubble.Finish(Before,Game,10);
        TestTrue(TEXT("Blocker's new icon"),Bubble.Handler==Blocker && Bubble.Icon>=0 &&
            Bubble.Icon<int(UE_ARRAY_COUNT(Bubble.Art)) && Bubble.Icon!=Previous);
        const FCompactHUD::FTauntRead After(Game);
        Game.Gain(1);
        for (int Frame=0;Frame<=120;++Frame)
        {
            const float Now=10+Frame/60.f;
            Bubble.Finish(After,Game,Now);
            const float A=Bubble.Opacity(Now);
            TestTrue(TEXT("Block stays latched for two seconds"),Bubble.Start==10 && Bubble.Handler==Blocker &&
                (Frame<=111 ? FMath::IsNearlyEqual(A,1.f) : Frame<120 ? A>0 && A<1 : A==0));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenBubbleTest,"T3.HUD.ScreenBubble",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenBubbleTest::RunTest(const FString&)
{
    FCompactHUD::FScreenBubble Bubble;
    FMatch Game;
    Game.Start(0,119,nullptr,180,false,FString(),3);
    TestFalse(TEXT("No team POWER widget"),FCompactHUD::ShowsPower(Game));
    Game.OnScreenCall.AddLambda([&](int I){Bubble.Show(I,1);});
    TestFalse(TEXT("No bubble before a call"),Bubble.Opacity(0)>0);
    Game.Gain(0);
    Game.LocalTeams=true;
    Game.Selected=0;
    for (int I:Game.Players()) Game.Cpu[I]=false;
    Game.Script[0].CallScreen=true;
    Game.Step(1.f/60,{});
    TestTrue(TEXT("Single caller then clean fade"),Bubble.Handler==0 && Bubble.Opacity(1.2f)==1 &&
        Bubble.Opacity(2.8f)==1 && Bubble.Opacity(2.9f)>0 && Bubble.Opacity(2.9f)<1 && Bubble.Opacity(3.f)==0);
    Bubble.Show(2,2);
    TestTrue(TEXT("New call moves the single bubble"),Bubble.Handler==2 && Bubble.Opacity(2.3f)==1);
    for (V2 Head:{V2(10,20),V2(1890,1050),V2(800,580)})
    {
        const V2 Ball=Head+V2(119,-25);
        const V2 At=Bubble.Place(Head,Ball,{1920,1080},250);
        TestTrue(TEXT("No overlap with HUD or shot glow"),At.X>=88 && At.X<=1832 &&
            At.Y>=294 && At.Y<=1004 && V2::Distance(Ball,At)>115);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCompactCourtTest,"T3.HUD.Compact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCompactCourtTest::RunTest(const FString&)
{
    auto* Rail=LoadObject<UMaterial>(nullptr,TEXT("/Game/Hoops/Banners/M_ThirdRail.M_ThirdRail"));
    TestTrue(TEXT("Third Rail uses a translucent UI material"),Rail && Rail->MaterialDomain==MD_UI &&
        Rail->GetBlendMode()==BLEND_Translucent);
    FCompactHUD::FHeat HeatState;
    HeatState.Update(false,0);
    const float Rising=HeatState.Update(true,.08f);
    TestTrue(TEXT("Ignition fades in"),Rising>0 && Rising<1 && HeatState.Update(true,.2f)==1);
    const float Cooling=HeatState.Update(false,.3f);
    TestTrue(TEXT("Cooling fades out"),Cooling>0 && Cooling<1 && HeatState.Update(false,.5f)==0);
    FCompactHUD::FControlMarker Marker;
    TestTrue(TEXT("Control follows a swap immediately and settles once"),Marker.Scale(1,0)>0 &&
        Marker.Scale(1,.16f)==1 && Marker.Scale(2,.17f)<1 && Marker.Scale(-1,.18f)==0);
    FPlayerRingTheme T;
    T.Load(TEXT("Court_Exhibition"));
    V2 Dir;
    for (const V2 Point:{V2(-30,-60),V2(400,20),V2(120,1150),V2(1880,1200)})
    {
        const V2 At=Marker.Anchor(Point,{1920,1080},180,T,Dir);
        TestTrue(TEXT("Pointer clears chips and POWER while tracking the head"),
            At.Y-38>=180+T.PowerClearance && At.Y+38<=1080-T.BarMargin-T.BarHeight-T.PowerClearance &&
            Dir.Equals((Point-At).GetSafeNormal()));
    }
    // Close walk reproduction: the projected crown is above the bottom of a chip.
    for (const V2 Crown:{V2(772,218),V2(1130,244),V2(960,428),V2(288,610)})
    {
        const V2 At=Marker.Anchor(Crown,{1920,1080},350,T,Dir);
        TestTrue(TEXT("Visible crown clears the arrow tip at both camera distances"),
            At.X==Crown.X && At.Y+32<Crown.Y && Dir.Equals(V2(0,1)));
    }
    const V2 Tucked=Marker.Anchor({255,252},{1920,1080},350,T,Dir);
    TestTrue(TEXT("Chip clamp moves the marker off the body"),FMath::Abs(Tucked.X-255)>75 && Dir.Y<0);
    const V2 Bound=Marker.Anchor({-180,600},{1920,1080},180,T,Dir);
    TestTrue(TEXT("Off-screen control stays visible and points out"),Bound.X>=38 && Dir.X<-.9);
    for (double X:{45.,960.,1875.})
    {
        V2 At(X,350),Aim(0,1);
        const V2 Head(X,383);
        Marker.ClearContact(At,Aim,Head,{1920,1080},{X,350},{X+15,358});
        TestTrue(TEXT("Impact leaves palm and ball clear without losing the player"),
            At.X>=38 && At.X<=1882 && FMath::Abs(At.X-X)>=78 && FMath::Abs(At.X-X-15)>=78 &&
            Aim.Equals((Head-At).GetSafeNormal()));
    }
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    FChipLayout L(T,M.TeamSize);
    TestTrue(TEXT("Ultimate hint clears turbo and stays inside the reserved chip area"),
        L.HintTop>L.BarTop+T.ChipTurbo && L.Bottom()>L.HintTop+L.HintSpace(false));
    for (int I:M.Players())
    {
        const auto& Row=M.Data[I];
        const FCourtGlyphs Keys{ECourtFamily::Xbox};
        TestEqual(TEXT("Ultimate hint uses authored situation"),AbilityHint(UltimateKey(M.TeamSize,Keys),Row.UltimateCopy),
            FString(TEXT("LB \u00b7 "))+Row.UltimateCopy.UseWhen);
    }
    // The same offensive Auto row switches from CPU to a local seat.
    M.LocalTeams=true;
    M.Data[0].Trigger=TEXT("Auto");
    M.Data[0].UltimatePoints=3;
    const FCourtGlyphs Pad{ECourtFamily::Xbox};
    M.Cpu[0]=true;
    TestEqual(TEXT("CPU retains row mode"),UltimatePrompt(M,0,Pad),FString(TEXT("AUTO")));
    M.Cpu[0]=false;
    TestEqual(TEXT("Human scorer needs a press"),UltimatePrompt(M,0,Pad),FString(TEXT("LB")));
    M.Data[0].UltimatePoints=0;
    TestEqual(TEXT("Human defensive answer remains automatic"),UltimatePrompt(M,0,Pad),FString(TEXT("AUTO")));
    FCardState Card;
    TestFalse(TEXT("No LB before charge"),UltimateHintAlpha(Card,true,true,1)>0);
    Card.Full=true;
    TestTrue(TEXT("Charged but blocked stays dim and steady"),
        UltimateHintAlpha(Card,true,true,.72f)==.55f && UltimateHintAlpha(Card,true,true,1)==.55f &&
        !UltimateHintAlpha(Card,false,true,1));
    Card.CanFire=true;
    TestTrue(TEXT("Only legal local prompts pulse"),
        UltimateHintAlpha(Card,true,true,.72f)==.72f && UltimateHintAlpha(Card,true,true,1)==1 &&
        UltimateHintAlpha(Card,true,false,1)==.6f && !UltimateHintAlpha(Card,false,false,1));
    TestTrue(TEXT("Ultimate follows the active device"),
        UltimateKey(M.TeamSize,FCourtGlyphs{ECourtFamily::Xbox})==TEXT("LB") &&
        UltimateKey(M.TeamSize,FCourtGlyphs{ECourtFamily::PlayStation})==TEXT("L1") &&
        UltimateKey(M.TeamSize,FCourtGlyphs{ECourtFamily::Keyboard})==TEXT("[R]"));
    TestTrue(TEXT("Turbo track stays readable at 1080p"),T.ChipTurbo>=6 && T.ChipTurbo<=8);
    TestTrue(TEXT("Mirrored chips leave the scoreboard clear"),
        L.Width>0 && L.Width<L.Pitch && L.Corner(0,M.TeamSize-1).X+L.Width<=(1920-T.ScoreWidth)/2-T.ChipGap &&
        FMath::IsNearlyEqual(L.Corner(0,0).X+L.Width+L.Corner(1,0).X,1920.,.01));
    return true;
}
#endif
