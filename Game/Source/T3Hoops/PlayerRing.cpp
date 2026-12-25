#include "PlayerRing.h"
#include "CardState.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

void FPlayerRingTheme::Load(const FString& Court)
{
    const TCHAR* Section=TEXT("PlayerRing");
#define RING_VALUE(Key) GConfig->GetFloat(Section,TEXT(#Key),Key,GGameIni)
    RING_VALUE(SurfaceGain); RING_VALUE(DiameterCm); RING_VALUE(HeightCm); RING_VALUE(Stroke); RING_VALUE(LocalStroke);
    RING_VALUE(DialStroke); RING_VALUE(Alpha); RING_VALUE(LocalAlpha); RING_VALUE(PulseHz);
    RING_VALUE(PulseDepth); RING_VALUE(ReadySeconds); RING_VALUE(ReadyGain);
    RING_VALUE(NameSeconds); RING_VALUE(FadeSeconds);
    RING_VALUE(ReticleSeconds); RING_VALUE(ReticleRadius); RING_VALUE(ReticleStroke);
    RING_VALUE(TurboRadius); RING_VALUE(TurboStroke); RING_VALUE(TurboAlpha); RING_VALUE(TurboLow);
    RING_VALUE(EmptyStroke); RING_VALUE(EmptyAlpha); RING_VALUE(EmptyPulse); RING_VALUE(EmptySeconds);
    RING_VALUE(SweepPeriod); RING_VALUE(SweepAlpha); RING_VALUE(SweepSpan); RING_VALUE(SpendTail);
    RING_VALUE(ChipTop); RING_VALUE(ChipMargin); RING_VALUE(ScoreWidth); RING_VALUE(ChipGap);
    RING_VALUE(CornerFraction); RING_VALUE(Aspect); RING_VALUE(ChipPadding); RING_VALUE(ChipBase);
    RING_VALUE(ChipTurbo); RING_VALUE(HintSize);
    RING_VALUE(FrameWidth); RING_VALUE(ControlWidth); RING_VALUE(ReadyPeriod);
    RING_VALUE(PowerClearance);
    RING_VALUE(BarWidth); RING_VALUE(BarHeight); RING_VALUE(BarMargin); RING_VALUE(SegmentGap);
    RING_VALUE(Slant); RING_VALUE(BlinkSeconds); RING_VALUE(ShardSeconds);
    GConfig->GetInt(Section,TEXT("ShardCount"),ShardCount,GGameIni);
#undef RING_VALUE
    auto Read=[&](const TCHAR* Key){FString Value; GConfig->GetString(Section,Key,Value,GGameIni); return Value;};
    FString Warm,Cool;
    if (!Read(*Court).Split(TEXT(","),&Warm,&Cool)) { Warm=Read(TEXT("Orange")); Cool=Read(TEXT("Blue")); }
    Screen[0]=FColor::FromHex(Read(TEXT("ScreenHome")));
    Screen[1]=FColor::FromHex(Read(TEXT("ScreenAway")));
    Floor[0]=FColor::FromHex(Warm);
    Floor[1]=FColor::FromHex(Cool);
    Lime=FColor::FromHex(Read(TEXT("Lime")));
    Amber=FColor::FromHex(Read(TEXT("Amber")));
    Alert=FColor::FromHex(Read(TEXT("Alert")));
    Gold=FColor::FromHex(Read(TEXT("Gold")));
    Navy=FColor::FromHex(Read(TEXT("Navy")));
    Empty=FColor::FromHex(Read(TEXT("Empty")));
    Receiver=FColor::FromHex(Read(TEXT("Receiver")));
    Danger=FColor::FromHex(Read(TEXT("Danger")));
}

void FPlayerRing::FTurboMotion::Read(const FPlayerRingTheme& T,float Fill,bool Sprinting,float Now)
{
    if (Fill<=0 && Last>0) EmptyAt=Now;
    if (Fill>0 && (Sprinting || Fill<Last)) SpentAt=Now;
    if (Fill<=0) SpentAt=-100;
    Last=Fill;
    const float Phase=FMath::Clamp((Now-EmptyAt)/T.EmptySeconds,0.f,1.f);
    Alpha=Fill>0 ? T.TurboAlpha : T.EmptyAlpha+T.EmptyPulse*FMath::Square(FMath::Sin(PI*Phase));
    Shimmer=T.SweepAlpha*(1-FMath::SmoothStep(0.f,T.SpendTail,Now-SpentAt));
}

void FPlayerRing::FControlFX::Read(bool Controlled,FName Archetype,bool Offense,bool Sprinting,const struct FCardState& Card,int TeamSize,float Now,float Period)
{
    Gauge=Controlled;
    TrioControl=Controlled && TeamSize==3;
    const bool Defensive=Archetype==FName(TEXT("Rim Protector")) || Archetype==FName(TEXT("Lockdown"));
    Icon=Controlled && !Archetype.IsNone() && (!TrioControl || Offense!=Defensive);
    Emblem=Icon && TeamSize==3;
    const float Delta=LastTime>=0 ? FMath::Max(0.f,Now-LastTime) : 0.f;
    LastTime=Icon ? Now : -1.f;
    if (!Icon) Angle=0;
    else if (Sprinting) Angle=FMath::UnwindRadians(Angle+Delta*2.f*PI);
    else Angle=FMath::FInterpConstantTo(Angle,0.f,Delta,4.f*PI);
    Glow=TeamSize!=3 && Icon && Card.CanFire ? .16f-.08f*FMath::Cos(2.f*PI*Now/FMath::Max(.1f,Period)) : 0.f;
}

// A translucent, depth-tested plane on the court. Local up always points
// away from the lens, even while the end-on camera swings after a turnover.
class SAthleteDial final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SAthleteDial) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) {}
    FLinearColor FuelInk,DialInk,ControlInk;
    float Sweep=0,Span=0,Shimmer=0;
    float Turbo=0,TurboWidth=0,TurboRadius=0;
    FSlateBrush Star;
    FLinearColor StarInk,GlowInk;
    float StarAngle=0;
    FLinearColor TeamInk,BaseInk;
    float Width=0,Dial=0,Fraction=0;
    bool Controlled=false,Emblem=false,TrioControl=false;
    virtual FVector2D ComputeDesiredSize(float) const override { return {256,256}; }
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,
        FSlateWindowElementList& List,int32 Layer,const FWidgetStyle&,bool) const override
    {
        using V=FVector2f;
        auto Stroke=[&](TArray<V> Points,float Size,FLinearColor Ink){
            FSlateDrawElement::MakeLines(List,Layer,Geo.ToPaintGeometry(),MoveTemp(Points),
                ESlateDrawEffect::None,Ink,true,Size);
        };
        auto Arc=[&](V Center,float Radius,float Fill,float Size,FLinearColor Ink,bool Drain=false,float Start=0){
            if (Fill<=0) return;
            const int Steps=FMath::CeilToInt(64*Fill);
            TArray<V> Path;
            Path.Reserve(Steps+1);
            for (int J=0;J<=Steps;++J)
            {
                const float A=2*PI*(Start+(Drain ? -Fill : Fill)*J/Steps);
                Path.Add(Center+V(FMath::Sin(A),-FMath::Cos(A))*Radius);
            }
            Stroke(MoveTemp(Path),Size,Ink);
        };
        const V O(128,128);
        // The emblem texture supplies the team ring. The pass sight remains on its own plane.
        using FX=FPlayerRing::FControlFX;
        if (Star.GetResourceObject())
        {
            const float Half=Emblem ? FX::HalfSize : FMath::Min(39.f,(TurboRadius-TurboWidth*.5f-2.f)*.7071f);
            if (Half>0)
            {
                const auto Box=Geo.ToPaintGeometry(V(2*Half,2*Half),FSlateLayoutTransform(O-V(Half,Half)));
                if (!Emblem && GlowInk.A>0)
                {
                    static const FSlateRoundedBoxBrush Disc(FLinearColor::White);
                    const float R=Half;
                    FSlateDrawElement::MakeBox(List,Layer++,Geo.ToPaintGeometry(V(2*R,2*R),
                        FSlateLayoutTransform(O-V(R,R))),&Disc,ESlateDrawEffect::None,GlowInk);
                }
                FSlateDrawElement::MakeRotatedBox(List,Layer++,Box,&Star,ESlateDrawEffect::None,
                    StarAngle,TOptional<V>(),FSlateDrawElement::RelativeToElement,StarInk);
            }
        }
        if (!Emblem)
        {
            Arc(O,85,1,Width,BaseInk);
            if (!TrioControl) Arc(O,102,Fraction,Dial,DialInk);
        }
        if (!Controlled) return Layer;
        Arc(O,TurboRadius,Turbo>0 ? Turbo : 1,TurboWidth,FuelInk,true);
        if (Shimmer>0 && Turbo>0)
        {
            // Intersect the moving streak with the unspent arc, including the wrap at noon.
            for (const float End:{Sweep,Sweep+1})
            {
                const float Begin=FMath::Max(1-Turbo,End-Span);
                const float Length=FMath::Min(1.f,End)-Begin;
                if (Length>0) Arc(O,TurboRadius,Length,TurboWidth*.7f,
                    FLinearColor::White.CopyWithNewOpacity(Shimmer),false,Begin);
            }
        }
        if (!TrioControl) Arc(O,111,1,5,ControlInk);
        return Layer;
    }
};

template<class TWidget>
static void EnsurePlane(UWorld* World,const FPlayerRingTheme& Theme,TWeakObjectPtr<UWidgetComponent>& Plane,int Size=256)
{
    if (!Plane.IsValid())
    {
        auto* Host=World->SpawnActor<AActor>();
        auto* Surface=NewObject<UWidgetComponent>(Host);
        Host->SetRootComponent(Surface);
        Surface->SetWidgetSpace(EWidgetSpace::World);
        Surface->SetBlendMode(EWidgetBlendMode::Transparent);
        Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Surface->SetGenerateOverlapEvents(false);
        Surface->SetCastShadow(false);
        // World widgets pass through the court exposure. Compensate the
        // material tint, leaving the coverage alpha and lighting untouched.
        const float Gain=Theme.SurfaceGain;
        Surface->SetTintColorAndOpacity({Gain,Gain,Gain,1.f});
        Surface->SetDrawSize(FVector2D(Size,Size));
        Surface->SetSlateWidget(SNew(TWidget));
        Surface->RegisterComponent();
        Plane=Surface;
    }
}

void FPlayerRing::Update(UWorld* World,const FPlayerRingTheme& Theme,const FMatch& M,int I,
                         const FCardState& Card,bool Controlled,bool Show,float Now,double Yaw)
{
    if (!Show)
    {
        if (Plane.IsValid()) Plane->SetVisibility(false);
        Motion={};
        Control={};
        Local=WasReady=false;
        return;
    }
    EnsurePlane<SAthleteDial>(World,Theme,Plane);
    const auto& P=M.A[I];
    Plane->SetVisibility(true);
    Plane->SetWorldTransform(FTransform(FRotator(90,Yaw+180,0),FVector(P.P*100,Theme.HeightCm),
        FVector(Theme.DiameterCm/256.f)));
    auto Widget=StaticCastSharedPtr<SAthleteDial>(Plane->GetSlateWidget());
    if (!Widget) return;
    Local=Controlled;
    const bool Ready=Card.CanFire;
    if (Ready && !WasReady) ReadyAt=Now;
    WasReady=Ready;
    const float Phase=FMath::Clamp((Now-ReadyAt)/FMath::Max(.01f,Theme.ReadySeconds),0.f,1.f);
    const float Pulse=Ready && !(Local && M.TeamSize==3) ? Theme.ReadyGain*FMath::Sin(PI*Phase) : 0.f;
    Widget->TeamInk=FLinearColor::FromSRGBColor(Theme.TeamPalette(M.TeamOf(I),FPlayerRingTheme::ESurface::Court));
    const auto& Hero=M.Data[I];
    const bool Offense=M.TeamOf(I)==M.TeamOf(M.Owner);
    Control.Read(Local,Hero.StarFloor ? Hero.StarArchetype : NAME_None,Offense,P.Sprinting,Card,M.TeamSize,Now,Theme.ReadyPeriod);
    Widget->TrioControl=Control.TrioControl;
    Widget->StarAngle=Control.Angle;
    Widget->Emblem=Control.Emblem;
#if !UE_BUILD_SHIPPING
    static const bool Trace=FParse::Param(FCommandLine::Get(),TEXT("StarRingTrace"));
    if (Trace)
        UE_LOG(LogTemp,Display,TEXT("STAR RING time=%.3f actor=%d local=%d gauge=%d icon=%d sprint=%d angle=%.3f ready=%d glow=%.3f full=%d offense=%d type=%s"),
            Now,I,int(Local),int(Control.Gauge),int(Control.Icon),int(P.Sprinting),Control.Angle,int(Ready),Control.Glow,int(Card.Full),int(Offense),*Hero.StarArchetype.ToString());
#endif
    Widget->Star.DrawAs=ESlateBrushDrawType::Image;
    Widget->Star.SetResourceObject(Control.Icon ? Hero.StarFloor.Get() : nullptr);
    Widget->StarInk=Widget->TeamInk.CopyWithNewOpacity(Control.Emblem ? 1.f : .80f);
    Widget->BaseInk=Widget->TeamInk;
    if (M.IsContained(I) || M.IsLockedDown(I))
    {
        const float Wave=.5f+.5f*FMath::Sin(2*PI*Theme.PulseHz*Now);
        Widget->BaseInk=FLinearColor::FromSRGBColor(Theme.Danger)*(.85f+Wave*.65f);
        Widget->TeamInk=Widget->BaseInk;
    }
    Widget->BaseInk.A=Local ? Theme.LocalAlpha : Theme.Alpha;
    Widget->TeamInk.A=FMath::Min(1.f,Theme.LocalAlpha+Pulse);
    Widget->Turbo=Theme.TurboFraction(M,I);
    Motion.Read(Theme,Widget->Turbo,P.Sprinting,Now);
    Widget->TurboWidth=Control.TrioControl ? FControlFX::FuelWidth : (Widget->Turbo>0 ? Theme.TurboStroke : Theme.EmptyStroke);
    Widget->TurboRadius=Control.TrioControl ? FControlFX::FuelRadius : Theme.TurboRadius;
    Widget->FuelInk=FLinearColor::FromSRGBColor(Theme.TurboInk(Widget->Turbo)).CopyWithNewOpacity(Motion.Alpha);
    Widget->GlowInk=Widget->StarInk.CopyWithNewOpacity(Control.Glow);
    Widget->Sweep=FMath::Frac(Now/Theme.SweepPeriod);
    Widget->Span=Theme.SweepSpan;
    Widget->Shimmer=Motion.Shimmer;
    Widget->DialInk=Ready ? FLinearColor::FromSRGBColor(Theme.Gold).CopyWithNewOpacity(
        .64f-.14f*FMath::Cos(2*PI*Now/Theme.ReadyPeriod)) : Card.Full ? FLinearColor::FromSRGBColor(Theme.Gold) : Widget->TeamInk;
    Widget->ControlInk=FLinearColor::White.CopyWithNewOpacity(.8f);
    Widget->Controlled=Control.Gauge;
    Widget->Width=(Local ? Theme.LocalStroke : Theme.Stroke)*(1+Pulse);
    Widget->Dial=Theme.DialStroke*(1+Pulse);
    Widget->Fraction=FMath::Clamp(float(M.Charge(I,true))/FMath::Max(1,M.ChargeCost(I,true)),0.f,1.f);
    Widget->Invalidate(EInvalidateWidgetReason::Paint);
}

class SPassReticle final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SPassReticle) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) {}
    static constexpr int SightSize=384; // Leave room outside the 256-unit athlete dial.
    float Radius=0,Width=0;
    virtual FVector2D ComputeDesiredSize(float) const override { return {SightSize,SightSize}; }
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,FSlateWindowElementList& List,
        int32 Layer,const FWidgetStyle&,bool) const override
    {
        using V=FVector2f;
        auto PaintSight=[&](float Extra,float Drop,FLinearColor Color)
        {
            const V O(SightSize/2,SightSize/2+Drop);
            auto Line=[&](TArray<V> Points,FLinearColor Ink){
                FSlateDrawElement::MakeLines(List,Layer,Geo.ToPaintGeometry(),MoveTemp(Points),
                    ESlateDrawEffect::None,Ink,true,Width+Extra);
            };
            TArray<V> Circle;
            for (int I=0;I<=64;++I) Circle.Add(O+V(0,-Radius).GetRotated(360.f*I/64));
            Line(MoveTemp(Circle),Color);
            for (int J=0;J<4;++J)
            {
                const V Dir=V(0,-1).GetRotated(90.f*J);
                Line({O+Dir*(Radius-24),O+Dir*(Radius+30)},Color);
            }
            ++Layer;
        };
        PaintSight(34,0,{1,1,1,.06f});
        PaintSight(24,0,{1,1,1,.10f});
        PaintSight(15,0,{1,1,1,.16f});
        PaintSight(8,3,{0,0,0,.90f});
        PaintSight(0,0,FLinearColor::White);
        return Layer;
    }
};

void FPassReticle::Update(UWorld* World,const FPlayerRingTheme& Theme,const FMatch& M,int Next,float Now,double Yaw)
{
    if (!M.IsPlayer(Next))
    {
        Target=INDEX_NONE;
        if (Plane.IsValid()) Plane->SetVisibility(false);
        return;
    }
    EnsurePlane<SPassReticle>(World,Theme,Plane,SPassReticle::SightSize);
    const V2 Feet=M.A[Next].P;
    if (Target!=Next)
    {
        // Slide in from the previous direction without ever leaving the new receiver's feet.
        const double Travel=Theme.DiameterCm*Theme.ReticleStroke/25600.;
        Offset=Target==INDEX_NONE ? V2::ZeroVector : (Position-Feet).GetClampedToMaxSize(Travel);
        Target=Next;
        Changed=Now;
    }
    Position=Feet+Offset*(1.f-FMath::SmoothStep(0.f,Theme.ReticleSeconds,Now-Changed));
    Plane->SetVisibility(true);
    Plane->SetWorldTransform(FTransform(FRotator(90,Yaw+180,0),FVector(Position*100,Theme.HeightCm+1.0),
        FVector(Theme.DiameterCm/256.f)));
    auto Widget=StaticCastSharedPtr<SPassReticle>(Plane->GetSlateWidget());
    Widget->Radius=Theme.ReticleRadius;
    Widget->Width=Theme.ReticleStroke;
    Widget->Invalidate(EInvalidateWidgetReason::Paint);
}
