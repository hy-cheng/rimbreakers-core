#include "TopGrade.h"
#include "CourtPaint.h"

void FTopGrade::Release(const FMatch& Game,FShotGrade::EBand Timing,const ShotOpenness::FRead& Read,float Now)
{
    if (Game.TeamSize!=3) return;
    Started=Now;
    Layup=Game.Scoop;
    using ETiming=FShotGrade::EBand;
    if (Timing==ETiming::Early || Timing==ETiming::Late || Read.Contesters>=2 || Read.Team>=1.f)
        Tier=ETier::Bad;
    else if (Read.Band==ShotOpenness::EBand::Contested)
        Tier=ETier::Tough;
    else
        Tier=Timing==ETiming::Untimed ? ETier::Open : ETier::Great;
}

FString FTopGrade::Label() const
{
    const TCHAR* Word=Tier==ETier::Great ? TEXT("GREAT") : Tier==ETier::Open ? TEXT("OPEN") :
        Tier==ETier::Tough ? TEXT("TOUGH") : TEXT("BAD");
    return FString(Word)+(Layup ? TEXT(" LAYUP") : TEXT(" SHOT"));
}

void FTopGrade::Draw(UCanvas* Canvas,float Now,bool Warning) const
{
    const float Opacity=Alpha(Now);
    if (!Opacity) return;
    CourtPaint::FCompactPaint P(Canvas);
    const FColor Accent=Tier==ETier::Great ? FColor(101,255,157) : Tier==ETier::Open ? FColor(108,222,255) :
        Tier==ETier::Tough ? FColor(255,166,48) : FColor(255,66,88);
    const FColor Ink(7,12,24);
    const double Y=CenterY(Warning);
    const double Half=Layup ? 134 : 122;
    auto Blade=[&](double X,double Width,double H,double Offset,FColor Color,float Strength=1)
    {
        P.Fill({{X+10,Y-H+Offset},{X+Width+10,Y-H+Offset},{X+Width-10,Y+H+Offset},
                {X-10,Y+H+Offset}},Color,Opacity*Strength);
    };
    const double Left=960-Half;
    Blade(Left,2*Half,22,4,Ink,.65f);
    Blade(Left,2*Half,22,0,Ink);
    Blade(Left+3,2*Half-6,19,0,FColor(26,35,54));
    Blade(Left+3,12,19,0,Accent);
    Blade(Left+19,4,19,0,Accent);
    Blade(960+Half-15,5,19,0,Accent);
    Blade(960+Half-7,4,19,0,Accent);
    Blade(Left+26,2*Half-47,1,18,Tier==ETier::Great ? FColor(255,209,81) : Accent);
    P.Flush();
    const FString Word=Label();
    const V2 Center(965,Y-1);
    for (V2 Delta : {V2(-2,0),V2(2,0),V2(0,-2),V2(0,3)})
        P.Label(Word,Center+Delta,28,Ink,Opacity);
    P.Label(Word,Center,28,Accent,Opacity);
}
#if WITH_DEV_AUTOMATION_TESTS
#include "CompactHUD.h"
#include "CourtFeedback.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopGradeTest,"T3.HUD.TopGrade",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTopGradeTest::RunTest(const FString&)
{
    FMatch Game;
    Game.TeamSize=3;
    using ETiming=FShotGrade::EBand;
    using ELook=ShotOpenness::EBand;
    struct FCase { ETiming Timing; ELook Look; float Contest; int Count; const TCHAR* Word; };
    const FCase Cases[]={
        {ETiming::Perfect,ELook::WideOpen,0,0,TEXT("GREAT")},
        {ETiming::Good,ELook::OpenIsh,.2f,0,TEXT("GREAT")},
        {ETiming::Untimed,ELook::WideOpen,0,0,TEXT("OPEN")},
        {ETiming::Perfect,ELook::Contested,.65f,1,TEXT("TOUGH")},
        {ETiming::Good,ELook::Contested,1,1,TEXT("BAD")},
        {ETiming::Perfect,ELook::Contested,.8f,2,TEXT("BAD")},
        {ETiming::Early,ELook::WideOpen,0,0,TEXT("BAD")},
        {ETiming::Late,ELook::OpenIsh,.1f,0,TEXT("BAD")}
    };
    FTopGrade Banner;
    TestEqual(TEXT("Hidden before release"),Banner.Alpha(0),0.f);
    for (bool Lay : {false,true})
    for (const auto& Case:Cases)
    {
        Game.Scoop=Lay;
        ShotOpenness::FRead Read;
        Read.Band=Case.Look;
        Read.Team=Case.Contest;
        Read.Contesters=Case.Count;
        Banner.Release(Game,Case.Timing,Read,0);
        Game.Scoop=!Lay;
        const FString Expected=FString(Case.Word)+(Lay ? TEXT(" LAYUP") : TEXT(" SHOT"));
        float Previous=1;
        for (int Frame=0;Frame<120;++Frame)
        {
            if (Frame==8) Game.Team=1-Game.Team;
            const float Now=Frame/60.f, A=Banner.Alpha(Now);
            if (!TestTrue(Expected,A>0 && A<=Previous && (Now>1.85f || A==1) && Banner.Label()==Expected)) break;
            Previous=A;
        }
        TestEqual(TEXT("Expires at 2 seconds"),Banner.Alpha(2.f),0.f);
    }
    Banner.Release(Game,ETiming::Good,{},1.92f);
    TestTrue(TEXT("New release interrupts fade"),Banner.Alpha(1.92f)==1 && Banner.Label()==TEXT("GREAT SHOT"));
    for (bool Counter:{false,true})
    {
        const float Prior=Counter ? (CourtFeedback::WarningY+CourtFeedback::Height/2)*1.2f : 126.f;
        TestTrue(TEXT("Clear scorebug and counter"),FTopGrade::CenterY(Counter)-22>Prior);
        const float Floor=FTopGrade::Bottom(Counter)+8;
        const V2 Bubble=FCompactHUD::FScreenBubble::Place({960,100},{240,540},{1920,1080},Floor);
        TestTrue(TEXT("Clear speech bubble"),Bubble.Y-48>FTopGrade::Bottom(Counter));
    }
    return true;
}
#endif
