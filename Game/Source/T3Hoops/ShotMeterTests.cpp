#include "ShotMeter.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShotMeterDisplayTest,"T3.HUD.ShotMeterBands",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FShotMeterDisplayTest::RunTest(const FString&)
{
    TestFalse(TEXT("Shipping defaults off"),ShotMeter::DebugDefault(true,false));
    TestTrue(TEXT("Play3v3 candidate defaults on"),ShotMeter::DebugDefault(true,true));
    TestTrue(TEXT("Editor defaults on"),ShotMeter::DebugDefault(false,false));
    using ShotMeter::EGlow;
    ShotMeter::FHaloSize Size;
    for (bool Behind:{false,true})
    {
        const double Initial=Behind ? 20. : 10.;
        TestEqual(TEXT("First projection per view"),Size.Read(0,Behind,Initial),Initial);
        for (double Scale:{.90,1.,1.15})
        {
            const double Fixed=Size.Read(0,Behind,Initial*Scale);
            TestEqual(TEXT("Gather and rise preserve radius"),Fixed,Initial);
            TestTrue(TEXT("Falloff within the ball diameter"),ShotMeter::Reach(Fixed)<=2*Initial*Scale);
        }
    }
    Size.Reset();
    TestEqual(TEXT("New hold takes a fresh projection"),Size.Read(0,true,18.),18.);
    TestEqual(TEXT("New shooter takes a fresh projection"),Size.Read(1,true,17.),17.);
    for (double R:{7.,15.,32.})
        TestTrue(TEXT("Halo stays within one projected ball diameter"),ShotMeter::Reach(R)>0 && ShotMeter::Reach(R)<=2*R);
    for (float Peak:{.65f,.70f})
    {
        TestEqual(TEXT("Ball edge is translucent"),ShotMeter::Opacity(0,Peak),Peak);
        TestEqual(TEXT("No rim at outer edge"),ShotMeter::Opacity(1,Peak),0.f);
        for (int I=1;I<=6;++I)
            TestTrue(TEXT("Halo fades outwards"),ShotMeter::Opacity(I/6.f,Peak)<ShotMeter::Opacity((I-1)/6.f,Peak));
    }
    for (float Target:{.48f,.69f,1.f})
    {
        ShotOpenness::FWindows W;
        W.TargetS=Target;
        W.GoodS=.15f;
        for (float Half:{.008f,.02f,.067f,.084f})
        {
            W.GreenS=Half;
            for (float Sign:{-1.f,1.f})
            {
                auto At=[&](float Delta){return ShotMeter::HoldGlow(W,Target+Sign*Delta);};
                TestTrue(TEXT("Red outside good, yellow through good, green inclusive"),
                    At(.151f)==EGlow::Red && At(.15f)==EGlow::Yellow &&
                    At(Half+.001f)==EGlow::Yellow && At(Half)==EGlow::Green && At(0)==EGlow::Green);
            }
        }
    }
    // Both R70 holds must stay red from the proof release through the graded flash.
    for (float Good:{.150f,.0765f})
    {
        ShotOpenness::FWindows W;
        W.TargetS=1.f;
        W.GreenS=Good>.1f ? .067f : .0101f;
        W.GoodS=Good;
        TestTrue(TEXT("Late hold and release agree outside the good edge tolerance"),
            ShotMeter::HoldGlow(W,W.TargetS+Good+.00005f)==EGlow::Yellow &&
            ShotMeter::HoldGlow(W,W.TargetS+Good+.0002f)==EGlow::Red &&
            ShotMeter::HoldGlow(W,W.TargetS+.19f)==ShotMeter::ReleaseGlow(FShotGrade::EBand::Late));
    }
    using EGrade=FShotGrade::EBand;
    TestTrue(TEXT("Release keeps the rolled colour"),
        ShotMeter::ReleaseGlow(EGrade::Early)==EGlow::Red && ShotMeter::ReleaseGlow(EGrade::Late)==EGlow::Red &&
        ShotMeter::ReleaseGlow(EGrade::Good)==EGlow::Yellow && ShotMeter::ReleaseGlow(EGrade::Perfect)==EGlow::Green);
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    M.ChancePct=71;
    M.Distance=7.1f;
    M.Points=3;
    FShotGrade Grade;
    Grade.Pct=65;
    Grade.Band=FShotGrade::EBand::Perfect;
    ShotOpenness::FRead Read;
    Read.Band=ShotOpenness::EBand::OpenIsh;
    Read.Release.GreenS=.079f;
    Read.Defender=3;
    Read.GapM=1.1f;
    Read.HandUp=true;
    Read.Earned=true;
    Read.EarnedSource=TEXT("pump");
    const FString Line=ShotMeter::Describe(M,0,Grade,Read);
    for (const TCHAR* Token:{TEXT("THREE 7.1 m"),TEXT("71%"),TEXT("OPEN-ISH"),TEXT("1.1 m, hand up"),
        TEXT("pump"),TEXT("PERFECT"),TEXT("GREEN"),TEXT("79 ms")})
        TestTrue(Token,Line.Contains(Token));
    TestTrue(TEXT("Defender uses card name"),Line.Contains(HeroUI::DisplayName(M.Data[3])));
    M.Scoop=true;
    M.ChancePct=83.74f;
    M.Distance=1.8f;
    Read.Band=ShotOpenness::EBand::Contested;
    Read.HandUp=false;
    Read.Earned=false;
    const FString Lay=ShotMeter::Describe(M,0,Grade,Read);
    TestTrue(TEXT("Final layup percentage matches Scout precision"),
        Lay.StartsWith(TEXT("LAYUP 1.8 m")) && Lay.Contains(TEXT("83.7%")) &&
        Lay.Contains(TEXT("CONTESTED")) && Lay.Contains(TEXT("hand down")) && !Lay.Contains(TEXT("pump")));
    M.Scoop=false;
    M.Points=2;
    Read={};
    Read.WideOpen=true;
    Read.Release.GreenS=.079f;
    const FString Jump=ShotMeter::Describe(M,0,Grade,Read);
    TestTrue(TEXT("Open jumper has no stale contester"),
        Jump.StartsWith(TEXT("JUMPER")) && Jump.Contains(TEXT("WIDE OPEN +5")) && !Jump.Contains(TEXT("hand ")));
    for (const auto Band:{FShotGrade::EBand::Early,FShotGrade::EBand::Late,FShotGrade::EBand::Good})
    {
        Grade.Band=Band;
        const auto Text=ShotMeter::Describe(M,0,Grade,Read);
        TestTrue(TEXT("Release grade and half-window"),Text.Contains(Grade.TimingLabel()) &&
            Text.Contains(TEXT("79 ms")) && Text.Contains(TEXT("RED ("))==(Band!=FShotGrade::EBand::Good));
    }
    M.Gain(0);
    auto& P=M.A[0];
    P.P=M.Rim(0)-V2(5.4,0);
    P.Hold=.72f;
    P.Finish=EFinish::Jumper;
    M.Data[0].Range=70;
    for (int J:M.Opponents(0)) M.A[J].P=V2(-6,J);
    auto& Mark=M.A[M.First(1)];
    Mark.P=P.P+V2(2.8,0);
    Mark.Face=V2(-1,0);
    const auto Open=ShotOpenness::LiveWindows(M,0);
    Mark.P=P.P+V2(.8,0);
    const auto Closed=ShotOpenness::LiveWindows(M,0);
    TestTrue(TEXT("R70 open green is 67 ms"),FMath::IsNearlyEqual(Open.GreenS,.067f,.001f));
    const float Between=(Closed.GreenS+Open.GreenS)*.5f;
    TestTrue(TEXT("R70 closeout changes glow at the same hold time"),
        ShotMeter::HoldGlow(Open,Open.TargetS+Between)==EGlow::Green &&
        ShotMeter::HoldGlow(Closed,Closed.TargetS+Between)!=EGlow::Green &&
        Closed.GoodS<Open.GoodS);
    return true;
}
#endif
