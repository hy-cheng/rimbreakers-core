#include "ShotOpenness.h"
#include "DribbleRead.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "GameDifficulty.h"

// Graded contest, wide-open bonus and rating/openness windows (design/live/BASKETBALL_FIRST.md,
// "Shot openness" and "Shot meter windows", 18 Dec). Earned-space windows: Gameplay 9 (EarnedSpace.cpp).
namespace
{
FMatch OpenCourt()
{
    FMatch M;
    // 3v3: slots 0-2 offense (camille shoots), 3-5 defense (mina and amara mark).
    const FName Names[]={"camille_laurent","freya_lindqvist","tala_dizon","mina_takahashi","amara_okafor","sina_taufa"};
    M.Start(-1,119,Names,0,false,FString(),3);
    M.Gain(0);
    M.Live=2;
    auto& H=M.A[0];
    H.P=M.Rim(0)-V2(5,0);
    H.Face=V2(1,0);
    H.ForwardRig=false;
    for (int J:{1,2,3,4,5}) { M.A[J].P=V2(-10,-6+3.*(J-1)); M.A[J].Face=V2(-1,0); M.A[J].Velocity={}; }
    return M;
}

// Put defender J Gap metres in front of the shooter, square to him.
void Mark(FMatch& M,int J,double Gap,double Lateral=0)
{
    auto& Q=M.A[J];
    Q.P=M.A[0].P+V2(Gap,Lateral);
    Q.Face=(M.A[0].P-Q.P).GetSafeNormal();
    Q.Velocity={};
    Q.Palm=Q.Arm=0;
    Q.Air=0;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShotOpennessTest,"T3.Rules.ShotOpenness",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FShotOpennessTest::RunTest(const FString&)
{
    using namespace ShotOpenness;
    auto M=OpenCourt();
    const V2 At=M.A[0].P;
    auto C=[&](int J){ return Contest(M,0,J,At,EFinish::Jumper); };
    Mark(M,3,1.7);
    const float Perimeter=C(3);
    M.Data[3].Steal=60;
    TestTrue(TEXT("Mina adds 9.6 cm to jumper reach"),FMath::IsNearlyEqual(Perimeter-C(3),.096f/1.6f,.001f));
    const V2 Paint=M.Rim(0)-V2(2,0);
    M.A[3].P=Paint+V2(1.7,0);
    M.Data[3].Block=60;
    const float Neutral=Contest(M,0,3,Paint,EFinish::Jumper);
    M.Data[3].Block=90;
    TestTrue(TEXT("Paint uses Block even on a short jumper"),
        FMath::IsNearlyEqual(Contest(M,0,3,Paint,EFinish::Jumper)-Neutral,.09f/1.6f,.001f));
    for (int J:M.Opponents(0)) M.Data[J].Block=M.Data[J].Steal=60;
    // Falloff at neutral ratings: 1 at 0.9 m, linear to 0 at 2.5 m.
    for (const auto& Row:{TPair<double,float>(.5,1.f),TPair<double,float>(.9,1.f),TPair<double,float>(1.7,.5f),
                          TPair<double,float>(2.5,0.f),TPair<double,float>(3.,0.f)})
    {
        Mark(M,3,Row.Key);
        TestTrue(FString::Printf(TEXT("Contest at %.1f m"),Row.Key),FMath::IsNearlyEqual(C(3),Row.Value,.01f));
    }
    Mark(M,3,1.3);
    M.A[3].Palm=1;
    TestTrue(TEXT("A hand up adds 0.4 m"),FMath::IsNearlyEqual(C(3),1.f,.01f));
    Mark(M,3,2.1);
    M.A[3].Palm=1;
    TestTrue(TEXT("Hand-up falloff ends at 2.9 m"),FMath::IsNearlyEqual(C(3),.5f,.01f));
    Mark(M,3,1.7);
    M.A[3].Velocity=(At-M.A[3].P).GetSafeNormal()*3.1;
    TestTrue(TEXT("Closing at 3 m/s adds 0.15"),FMath::IsNearlyEqual(C(3),.65f,.01f));
    Mark(M,3,.5);
    M.A[3].Velocity=(At-M.A[3].P).GetSafeNormal()*4.;
    TestTrue(TEXT("Capped at 1"),FMath::IsNearlyEqual(C(3),1.f,.01f));
    Mark(M,3,1.);
    M.A[3].Face=-M.A[3].Face;
    TestEqual(TEXT("Facing away does not contest"),C(3),0.f);

    // Team contest: top + 0.6 x second + 0.3 x third, capped at 1.8; penalty 22 x team.
    Mark(M,3,1.7);
    Mark(M,4,1.7,.3);
    auto R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Second defender adds 0.6 of his"),FMath::IsNearlyEqual(R.Team,.5f+.6f*C(4),.02f));
    Mark(M,3,.8);
    Mark(M,4,.8,.3);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Well doubled 1.6, about -35"),FMath::IsNearlyEqual(R.Team,1.6f,.001f) &&
        FMath::IsNearlyEqual(R.Penalty(),35.2f,.01f) && R.Band==EBand::Contested && !R.WideOpen);
    Mark(M,5,1.7,-.3);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Third defender adds 0.3 of his"),FMath::IsNearlyEqual(R.Team,FMath::Min(1.6f+.3f*C(5),1.8f),.001f) &&
        R.Team>1.6f);
    Mark(M,5,.8,-.3);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Tripled caps at 1.8, about -40"),FMath::IsNearlyEqual(R.Team,1.8f,.001f) &&
        FMath::IsNearlyEqual(R.Penalty(),39.6f,.01f));
    // Earned space lowers only the beaten defender's own contribution, exactly as before.
    Mark(M,5,20);
    auto& Bit=M.A[4].EarnedBite;
    Bit.Tier=1;
    Bit.Source=1;
    Bit.Until=M.Live+1;
    const float Scale=DribbleRead::Rules().EarnBitesScale;
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("A beaten second defender adds 0.6 of his scaled contest"),R.Earned &&
        FMath::IsNearlyEqual(R.Team,1.f+.6f*Scale,.001f) && R.Defender==3 && !R.WideOpen);
    Bit={};
    Mark(M,4,20);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Smothered alone, about -22"),FMath::IsNearlyEqual(R.Penalty(),22.f,.01f) && R.Defender==3);

    // Wide open: nobody within 3 m. A defender behind him at 2.9 m does not contest but spoils it.
    Mark(M,3,20);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Wide open"),R.WideOpen && R.Team==0 && R.Band==EBand::WideOpen && LiveBand(M,0)==EBand::WideOpen);
    Mark(M,3,-2.9);
    M.A[3].Face=V2(-1,0);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Open-ish inside 3 m"),!R.WideOpen && R.Team==0 && R.Band==EBand::OpenIsh && LiveBand(M,0)==EBand::OpenIsh);

    // The make roll: same spot and timing, wide open beats open by the bonus, smothered costs 22.
    Mark(M,3,20);
    M.Data[0].Range=50; // Keep the roll off its caps.
    auto& H=M.A[0];
    H.Finish=EFinish::Jumper;
    const float Target=M.ShotTarget(0);
    auto Wide=Read(M,0,At,EFinish::Jumper);
    const auto Green=M.Grade(0,At,EFinish::Jumper,Target,5,false,false,&Wide);
    Mark(M,3,-2.9);
    M.A[3].Face=V2(-1,0);
    auto OpenIsh=Read(M,0,At,EFinish::Jumper);
    const auto Plain=M.Grade(0,At,EFinish::Jumper,Target,5,false,false,&OpenIsh);
    TestTrue(TEXT("Wide-open bonus +5"),FMath::IsNearlyEqual(Green.Pct-Plain.Pct,WideOpenPct,.01f) ||
        Green.Pct>=M.T.MaxMake);
    const auto Windows0=ShotOpenness::Windows(M,0,OpenIsh);
    const auto Good=M.Grade(0,At,EFinish::Jumper,Target+(Windows0.GreenS+Windows0.GoodS)*.5f,5,false,false,&OpenIsh);
    const auto Red=M.Grade(0,At,EFinish::Jumper,Target+Windows0.GoodS+.02f,5,false,false,&OpenIsh);
    TestTrue(TEXT("Green +5, good 0, red -20"),Plain.Band==FShotGrade::EBand::Perfect &&
        Good.Band==FShotGrade::EBand::Good && Red.Band==FShotGrade::EBand::Late &&
        FMath::IsNearlyEqual(Plain.Pct-Good.Pct,GreenPct,.01f) && FMath::IsNearlyEqual(Good.Pct-Red.Pct,RedPct,.01f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThreePressureTest,"T3.Rules.ThreePressure",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FThreePressureTest::RunTest(const FString&)
{
    using namespace ShotOpenness;
    auto M=OpenCourt();
    M.Data[0].Range=35; // Stay below the partially open ceiling for the pressure curve.
    auto GradeAt=[&](float Distance,float Pressure)
    {
        FRead Space;
        Space.Team=Pressure;
        Space.Band=Pressure>=.5f ? EBand::Contested : EBand::OpenIsh;
        return M.Grade(0,M.Rim(0)-V2(Distance,0),EFinish::Jumper,M.ShotTarget(0),
                       Distance,false,false,&Space);
    };
    const float Arc=M.ThreeLine()+.1f;
    const auto Three=GradeAt(Arc,0);
    const auto Two=GradeAt(5,0);
    TestTrue(TEXT("Compare a three and a two"),Three.Points==3 && Two.Points==2);
    for (float Pressure:{.49f,.5f,.75f,1.f,1.4f})
    {
        const float Scale=Pressure<.5f ? 1.f : Pressure==.5f ? .50f : Pressure==.75f ? .36f : .22f;
        const float Penalty=ContestPct*Pressure;
        TestTrue(TEXT("Pressure scales only covered threes"),
            FMath::IsNearlyEqual(GradeAt(Arc,Pressure).Pct,FMath::Max(M.T.MinMake,(Three.Pct-Penalty)*Scale),.01f));
        TestTrue(TEXT("Twos retain normal contest penalty"),
            FMath::IsNearlyEqual(GradeAt(5,Pressure).Pct,Two.Pct-Penalty,.01f));
    }
    M.Data[0].Range=99;
    TestTrue(TEXT("Partially open threes stop at 65 percent"),GradeAt(Arc,0).Pct==65.f);
    FRead Look;
    Look.Band=EBand::OpenIsh;
    TestTrue(TEXT("Inside arc retains its ceiling"),MakeLimit(M,2,Look)==100.f);
    Look.Band=EBand::WideOpen;
    TestTrue(TEXT("Wide-open threes retain their ceiling"),MakeLimit(M,3,Look)==100.f);
    Look.Band=EBand::OpenIsh;
    M.Ultimate=true;
    TestTrue(TEXT("Ultimate exempt"),MakeLimit(M,3,Look)==100.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShotWindowsTest,"T3.Rules.ShotWindows",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FShotWindowsTest::RunTest(const FString&)
{
    using namespace ShotOpenness;
    auto M=OpenCourt();
    M.A[0].Planted=false;
    M.A[0].Hot=false;
    // The spec table (ms): green by rating and openness, good for all ratings.
    struct FRow { int Rating; float Open, Wide, Contested, Contained; };
    const FRow Rows[]={{90,79,99,24,12},{70,67,84,20,10},{50,55,69,17,8}};
    for (const auto& Row:Rows)
    {
        M.Data[0].Range=Row.Rating;
        auto Green=[&](float Team,bool WideOpen)
        {
            FRead R;
            R.Team=Team;
            R.WideOpen=WideOpen;
            return ShotOpenness::Windows(M,0,R,6.f).GreenS*1000;
        };
        const FString Label=FString::Printf(TEXT("R%d "),Row.Rating);
        TestTrue(Label+TEXT("open"),FMath::Abs(Green(0,false)-Row.Open)<=1);
        TestTrue(Label+TEXT("wide open"),FMath::Abs(Green(0,true)-Row.Wide)<=1);
        TestTrue(Label+TEXT("contested"),FMath::Abs(Green(1,false)-Row.Contested)<=1);
        TestTrue(Label+TEXT("containment"),FMath::Abs(Green(1.4f,false)-Row.Contained)<=1);
    }
    auto Good=[&](float Team){ FRead R; R.Team=Team; return ShotOpenness::Windows(M,0,R,6.f).GoodS*1000; };
    TestTrue(TEXT("Good 150 / 98 / 77 ms"),FMath::Abs(Good(0)-150)<=1 && FMath::Abs(Good(1)-98)<=1 &&
        FMath::Abs(Good(1.4f)-77)<=1);
    // Rating source: Finish within 3 m, Range beyond.
    M.Data[0].Finish=50;
    M.Data[0].Range=90;
    FRead Open;
    TestTrue(TEXT("Finish within 3 m"),FMath::Abs(ShotOpenness::Windows(M,0,Open,2.5f).GreenS*1000-55)<=1 &&
        FMath::Abs(ShotOpenness::Windows(M,0,Open,6.f).GreenS*1000-79)<=1);
    M.A[0].Planted=true;
    TestTrue(TEXT("Set Square x1.4"),FMath::Abs(ShotOpenness::Windows(M,0,Open,6.f).GreenS*1000-79*1.4f)<=1.5f);
    // The HUD's live getter is the release's own read and windows from the shooter's feet.
    const auto Live=LiveWindows(M,0), Same=ShotOpenness::Windows(M,0,Read(M,0,M.A[0].P,EFinish::Jumper));
    TestTrue(TEXT("Live windows"),Live.TargetS==Same.TargetS && Live.GreenS==Same.GreenS && Live.GoodS==Same.GoodS);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEasyShotsTest,"T3.Rules.EasyShots",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FEasyShotsTest::RunTest(const FString&)
{
    using namespace ShotOpenness;
    FMatch M=OpenCourt();
    // Exercise the applied getter without touching the player's settings file.
    FConfigCacheIni Config(EConfigCacheType::Temporary);
    Config.Add(GGameUserSettingsIni,FConfigFile());
    TGuardValue<FConfigCacheIni*> Settings(GConfig,&Config);
    M.Data[0].Range=50;
    M.Data[0].Finish=60;
    M.Selected=0;
    auto& P=M.A[0];
    P.Finish=EFinish::Jumper;
    P.Planted=false;
    FRead Clear, Covered;
    Covered.Team=1;
    auto Chance=[&](float Offset,const FRead& Space,EFinish Kind=EFinish::Jumper)
    {
        return M.Grade(0,P.P,Kind,M.ShotTarget(0)+Offset,2,false,false,&Space).Pct;
    };
    auto Roll=[&](bool Easy,int Selected,float Gap,EFinish Kind)
    {
        FGameDifficulty::Apply(*GConfig,GGameUserSettingsIni,Easy);
        FMatch Trial=M;
        Trial.Selected=Selected;
        Mark(Trial,3,Gap);
        Trial.A[0].Finish=Kind;
        Trial.A[0].Hold=Trial.ShotTarget(0);
        Trial.Shoot();
        return Trial.ChancePct;
    };
    FGameDifficulty::Apply(*GConfig,GGameUserSettingsIni,false);
    const auto N=LiveWindows(M,0);
    const float Base=Chance(.10f,Clear);
    const float LayCost=Chance(0,Clear,EFinish::Lay)-Chance(0,Covered,EFinish::Lay);
    TestTrue(TEXT("Normal human +15, -15 and full defense"), Chance(0,Clear)==Base+15 &&
        Chance(-.21f,Clear)==Base-15 && Chance(.21f,Clear)==Base-15 && Chance(.09f,Covered)==Base-22);
    P.Lay=.1f;
    P.LaySpan=.8f;
    const auto LayWindow=ShotOpenness::Windows(M,0,Clear);
    TestTrue(TEXT("Normal timed layup uses the human release values"),
        TimingPct(LayWindow,0)==15 && TimingPct(LayWindow,.21f)==-15);
    P.Lay=P.LaySpan=0;
    for (int Selected : {-1,1,3})
    {
        M.Selected=Selected;
        TestTrue(TEXT("CPU-only, teammate and opponent retain +5 and -20"),
            Chance(0,Clear)==Base+5 && Chance(-.21f,Clear)==Base-20 && Chance(.21f,Clear)==Base-20);
    }
    M.Selected=0;
    FGameDifficulty::Apply(*GConfig,GGameUserSettingsIni,true);
    TestTrue(TEXT("Applied Easy reaches gameplay"),FGameDifficulty::IsEasyDifficulty());
    const auto E=LiveWindows(M,0);
    TestTrue(TEXT("Easy meter half-widths and unchanged apex"), E.TargetS==N.TargetS &&
        FMath::IsNearlyEqual(E.GreenS-N.GreenS,.025f) && FMath::IsNearlyEqual(E.GoodS-N.GoodS,.030f));
    TestTrue(TEXT("Easy +18 and -10, including new band edges"), Chance(.08f,Clear)==Base+18 &&
        Chance(.18f,Clear)==Base && Chance(.181f,Clear)==Base-10 && Chance(-.181f,Clear)==Base-10);
    TestTrue(TEXT("Easy jumper and lay lose three quarters of the usual contest cost"),
        Chance(.09f,Covered)==Base-16.5f && LayCost>0 &&
        FMath::IsNearlyEqual(Chance(0,Clear,EFinish::Lay)-Chance(0,Covered,EFinish::Lay),.75f*LayCost,.001f));
    for (int Selected : {3,-1})
    for (float Gap : {.8f,5.f})
    for (auto Kind : {EFinish::Jumper,EFinish::Fade})
    {
        const float Normal=Roll(false,Selected,Gap,Kind);
        const float Easy=Roll(true,Selected,Gap,Kind);
        const bool Tough=Gap<1 || Kind==EFinish::Fade;
        TestTrue(TEXT("CPU-only and open jumpers unchanged, tough CPU shots against players lose 4.5 points"),
            FMath::IsNearlyEqual(Normal-Easy,Selected==3 && Tough ? 4.5f : 0.f,.001f));
    }
    M.LocalTeams=true;
    for (int I=0;I<6;++I) M.Cpu[I]=true;
    M.Cpu[1]=false;
    TestTrue(TEXT("CPU teammate unassisted"),Assist(M,0)==EAssist::None);
    M.Cpu[0]=false;
    TestTrue(TEXT("Local human vs CPU assisted"),Assist(M,0)==EAssist::Human);
    M.Cpu[3]=false;
    TestTrue(TEXT("Human opponents disable assistance"),Assist(M,0)==EAssist::None);
    FGameDifficulty::Apply(*GConfig,GGameUserSettingsIni,false);
    TestTrue(TEXT("Local controller gets Normal timing"),Chance(0,Clear)==Base+15 && Chance(.21f,Clear)==Base-15);
    M.Cpu[0]=true;
    TestTrue(TEXT("Local CPU slot ignores Selected"),Chance(0,Clear)==Base+5 && Chance(.21f,Clear)==Base-20);
    return true;
}
#endif
