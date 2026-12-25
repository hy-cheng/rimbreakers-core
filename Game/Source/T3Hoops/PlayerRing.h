#pragma once
#include "Match.h"

struct FPlayerRingTheme
{
    float SurfaceGain{},DiameterCm{},HeightCm{},Stroke{},LocalStroke{},DialStroke{},Alpha{},LocalAlpha{};
    float PulseHz{},PulseDepth{},ReadySeconds{},ReadyGain{},NameSeconds{},FadeSeconds{};
    float TurboRadius{},TurboStroke{},TurboAlpha{},TurboLow{};
    float EmptyStroke{},EmptyAlpha{},EmptyPulse{},EmptySeconds{};
    float SweepPeriod{},SweepAlpha{},SweepSpan{},SpendTail{};
    float ChipTop{},ChipMargin{},ScoreWidth{},ChipGap{},CornerFraction{},Aspect{},ChipPadding{},ChipBase{};
    float ChipTurbo{},HintSize{};
    float FrameWidth{},ControlWidth{},ReadyPeriod{},BarWidth{},BarHeight{},BarMargin{},SegmentGap{},Slant{};
    float BlinkSeconds{},ShardSeconds{};
    int ShardCount{};
    FColor Lime,Amber,Alert,Gold,Navy,Empty;
    float ReticleSeconds{},ReticleRadius{},ReticleStroke{};
    float PowerClearance{};
    FColor Screen[2],Floor[2];
    FColor Danger,Receiver;
    void Load(const FString& Court);
    float TurboFraction(const FMatch& M,int I) const { return FMath::Clamp(M.Turbo(I)/M.T.MaxTurbo,0.f,1.f); }
    FColor TurboInk(float Fill) const { return Fill<=0 ? Empty : Fill<TurboLow ? Amber : Lime; }
    enum class ESurface { ScreenUI, Court };
    FColor TeamPalette(int Team,ESurface Surface=ESurface::ScreenUI) const
    {
        if (Team!=0 && Team!=1) return FColor::White;
        return Surface==ESurface::Court ? Floor[Team] : Screen[Team];
    }
    static int SideSegments(int Team) { return Team ? 4 : 24; }
    static TArray<FVector2f> ReadyMark(FVector2f Center,float Scale)
    {
        TArray<FVector2f> Shape{{-10,-11},{-10,5},{-7,10},{0,12},{7,10},{10,5},{10,-11}};
        for (auto& Pt:Shape) Pt=Center+Pt*Scale;
        return Shape;
    }
};

struct FPlayerRing
{
    TWeakObjectPtr<class UWidgetComponent> Plane;
    // Only the presentation remembers edges. Gameplay owns the turbo amount.
    struct FTurboMotion
    {
        float Last=-1,EmptyAt=-100,SpentAt=-100;
        float Alpha=0,Shimmer=0;
        void Read(const FPlayerRingTheme& T,float Fill,bool Sprinting,float Now);
    } Motion;
    struct FControlFX
    {
        bool Gauge=false,Icon=false,Emblem=false,TrioControl=false;
        // The 1024px artwork includes its own ring at radii 435..474.
        static constexpr float HalfSize=118.f,DiscRadius=HalfSize*435.f/512.f;
        static constexpr float FuelRadius=119.f,FuelWidth=5.f;
        float Angle=0,Glow=0,LastTime=-1;
        void Read(bool Controlled,FName Archetype,bool Offense,bool Sprinting,const struct FCardState& Card,int TeamSize,float Now,float Period);
    } Control;
    bool Local=false,WasReady=false;
    float ReadyAt=-100;
    void Update(class UWorld* World,const FPlayerRingTheme& Theme,const FMatch& M,int I,
                const struct FCardState& Card,bool Controlled,bool Show,float Now,double Yaw);
};

// One movable court plane, never a simultaneous mark on both receivers.
struct FPassReticle
{
    TWeakObjectPtr<class UWidgetComponent> Plane;
    int Target=INDEX_NONE;
    V2 Position{},Offset{};
    float Changed=0;
    void Update(class UWorld* World,const FPlayerRingTheme& Theme,const FMatch& M,
        int Next,float Now,double Yaw);
};
