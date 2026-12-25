#include "Match.h"
#include "LightsOut.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
FMatch FinishCourt(FName Id)
{
    FMatch M;
    const FName Names[]={Id,"freya_lindqvist","mina_takahashi","amara_okafor"};
    M.Start(-1,119,Names);
    M.Gain(0);
    M.Live=2;
    M.Human=1;
    M.Selected=2;
    M.A[0].P=M.Rim(0)-V2(3,0);
    M.A[0].Meter=100;
    M.A[2].P=M.A[0].P+V2(0,2.5);
    M.A[3].P=M.A[0].P-V2(0,3);
    M.A[2].Fuel=M.A[3].Fuel=100;
    return M;
}

// 3v3 (studio 3v3-only ruling): shooter slot 0, defenders 3 and 4 placed as FinishCourt's 2 and 3,
// teammates 1-2 and defender 5 parked far from the play.
FMatch FinishCourt3(FName Id)
{
    FMatch M;
    const FName Names[]={Id,"freya_lindqvist","camille_laurent","mina_takahashi","amara_okafor","dani_reyes"};
    M.Start(-1,119,Names,0,false,FString(),3);
    M.Gain(0);
    M.Live=2;
    M.Human=1;
    M.Selected=3;
    M.A[0].P=M.Rim(0)-V2(3,0);
    M.A[0].Meter=100;
    M.A[3].P=M.A[0].P+V2(0,2.5);
    M.A[4].P=M.A[0].P-V2(0,3);
    M.A[1].P=M.Rim(0)-V2(14,6);
    M.A[2].P=M.Rim(0)-V2(14,-6);
    M.A[5].P=M.Rim(0)-V2(16,0);
    M.A[3].Fuel=M.A[4].Fuel=100;
    return M;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoubleTakeTest,"T3.Ultimate.DoubleTakeHuman",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDoubleTakeTest::RunTest(const FString&)
{
    auto M=FinishCourt("dani_reyes");
    auto& Human=M.A[2];
    auto& U=M.Data[0].UltimateTiming;
    Human.P.Y=M.Data[0].UltimateRangeM+.01;
    M.A[3].P.Y=-Human.P.Y;
    TestFalse(TEXT("Requires one close defender"),M.CanUltimate(0,{}));
    Human.P.Y-=.01;
    TestTrue(TEXT("Close defender at trigger boundary"),M.Commit(0,{}));
    M.Travel(.74f);
    TestTrue(TEXT("Still interruptible"),M.Phase==EPlay::Tell && !Human.Air);
    M.Travel(.011f);
    M.Travel(U.FakePeak-M.Data[0].UltimateTellS-.01f);
    TestTrue(TEXT("No early jump"),!Human.Air && !M.A[3].Air);
    // Measure the radius around the moving ball carrier at the peak.
    auto Probe=M;
    Probe.SeekFinish(0,U.FakePeak);
    Human.P=Probe.A[0].P+V2(0,2.5);
    M.A[3].P=Probe.A[0].P-V2(0,3);
    auto Escape=M;
    Escape.A[2].P=Probe.A[0].P+V2(0,M.Data[0].UltimateRadiusM+.01);
    Escape.A[3].Air=.12f;
    Escape.Travel(.02f);
    TestTrue(TEXT("Peak samples distance and existing flight"),!Escape.A[2].Air && Escape.A[3].Air==.12f);
    int Events=0;
    M.OnBlockJump.AddLambda([&](int,int,float){ ++Events; });
    for (int N=0;N<3;++N) Human.Blocks.Jump(M.Live,M.Legs);
    Human.Lock=Human.Reach=.2f;
    M.Travel(.02f);
    TestTrue(TEXT("Selected human forced through fatigue and reach"),Human.NormalJump && Human.Air>0 &&
        !Human.Reach && M.BlockLoad(Human)>0 && Human.Fuel==100-M.Legs.TurboCost);
    TestTrue(TEXT("Second defender jumps too"),M.A[3].NormalJump && M.A[3].Air>0 && Events==2);
    auto Idle=M;
    FCommands Input;
    Input.Move=V2(1,0);
    Input.Reach=true;
    Input.Jump=true;
    const float Start=Human.Air;
    M.Step(1.f/60,Input);
    Idle.Step(1.f/60,{});
    TestTrue(TEXT("Input cannot move or restart block"),Human.P==Idle.A[2].P && Human.Air>Start && !Human.Reach);
    M.Travel(U.FakePeak+U.ReactionLand-M.Data[0].UltimateTellS-M.Elapsed);
    TestTrue(TEXT("Lands on the reaction clock"),!Human.Air && !Human.NormalJump && !M.A[3].Air && !M.A[3].NormalJump);
    TestEqual(TEXT("One jump per forced defender"),Events,2);
    M.Travel(M.Duration-M.Elapsed-.01f);
    TestTrue(TEXT("No early basket"),!M.Score[0] && M.Phase==EPlay::Dunk);
    Human.Air=.1f;
    Human.NormalJump=true;
    Human.P=M.Rim(0);
    M.Travel(.01f);
    TestTrue(TEXT("Guaranteed two and hoop break without a poster"),M.Score[0]==2 &&
        M.BrokenEnd==0 && M.Repair>0 && !M.PosterLocked && !M.Victims && !Human.Down);
    auto Base=FinishCourt("dani_reyes");
    int Used=0;
    for (double Range : {2.49,2.5,3.,4.5,4.55,5.12,5.13,5.85,6.,7.,7.01})
    {
        for (int Draw=0;Draw<16;++Draw)
        {
            auto Play=Base;
            Play.DunkRolls=Base.DunkRolls;
            Play.A[0].P=Play.Rim(0)-V2(Range,0);
            Play.A[2].P=Play.A[0].P+V2(1,0);
            const bool Legal=Range>=Base.Data[0].UltimateMinM && Range<=Base.Data[0].UltimateMaxM;
            if (!TestEqual(TEXT("Bridge range and shooting cap"),Play.Commit(0,{}),Legal) || !Legal) break;
            Base.DunkRolls=Play.DunkRolls;
            const int Index=Play.LastDunk[0];
            if (!TestTrue(TEXT("Only eligible bridges"),LightsOut::Eligible(Index,Range,true))) return false;
            const int Variant=Index-PowerDunks::Count;
            if (Range==5.85) Used|=1<<Variant;
            TestTrue(TEXT("Only B can absorb a short approach"),Range>4.5 || Variant==1);
            TestTrue(TEXT("C preserves the backward gather"),Range>5.12 || Variant!=2);
            Play.Travel(Play.Duration);
            TestTrue(TEXT("Tell counted once"),FMath::IsNearlyEqual(Play.Duration+Play.Data[0].UltimateTellS,LightsOut::Contact(Index,true)));
            Play.Travel(Play.Data[0].UltimateTiming.StepThrough-Play.Data[0].UltimateTellS);
            const auto& Handler=Play.A[0];
            const V2 Local=Handler.P-Handler.FinishOrigin;
            const V2 Right(Handler.FinishAxis.Y,-Handler.FinishAxis.X);
            TestTrue(TEXT("Unscaled captured step-through"),FMath::Abs((Local|Right)-.168939)<.0001 &&
                FMath::Abs((Local|Handler.FinishAxis)-.65)<.0001);
            const auto& Track=*PowerDunks::Timing(Index);
            Play.Travel(Play.Duration-Play.Elapsed-Track.Contact);
            const double Gather=V2::Distance(Handler.P,Play.Rim(0));
            TestTrue(TEXT("Bridge delivers a legal dunk origin"),Gather>=Track.NearM-.001 && Gather<=Track.FarM+.001);
            Play.Travel(Play.Duration-Play.Elapsed);
            TestTrue(TEXT("All routes score and break hoop"),Play.Score[0]==2 && Play.BrokenEnd==0);
        }
    }
    TestEqual(TEXT("Random choice reaches A, B and C in shared band"),Used,7);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimateApproachTest,"T3.Ultimate.ApproachSide",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUltimateApproachTest::RunTest(const FString&)
{
    for (const TCHAR* Id : {TEXT("ji_yeon_park"),TEXT("val_kovacs"),TEXT("dani_reyes"),
                            TEXT("sina_taufa"),TEXT("tala_dizon")})
    {
        FMatch Base;
        const FName Lineup[]={FName(Id),"freya_lindqvist","camille_laurent",
                              "mina_takahashi","amara_okafor","soraia_vance"};
        Base.Start(-1,119,Lineup,180,true,FString(),3);
        Base.ConfigureQuickMatch();
        Base.Gain(0);
        Base.Live=Base.ControlAt=Base.Takeaway=2;
        Base.A[0].Meter=Base.ChargeCost(0,true);
        if (!TestEqual(TEXT("3v3 approach fixture"),Base.PlayerCount(),6)) return false;
        const auto& D=Base.Data[0];
        const bool Pivot=D.UltimatePrimary=="PivotSpinDunk";
        // 3v3 arc cap: Ankle Tax inside the arc, where a Lights Out finish still fits (about 5.9 m).
        const double Range=D.UltimatePrimary=="ShammgodDunk" ? 5.95 : 5.85;
        for (int Angle : {-80,-40,0,40,80})
        for (bool Left : {false,true})
        {
            auto M=Base;
            auto& H=M.A[0];
            const V2 Axis=V2(1,0).GetRotated(Angle), Side(Axis.Y,-Axis.X), Hoop=M.Rim(0);
            H.P=Hoop-Axis*Range;
            H.Face=Axis;
            H.Left=H.StrongLeft=Left;
            H.Caught=0;
            M.Ball=H.P;
            M.A[1].P=Hoop-Axis*2.;
            M.A[2].P=Hoop-Axis*3.+Side;
            M.A[3].P=H.P+Axis*.9+Side*.6;
            M.A[4].P=H.P+Axis*.9-Side*.6;
            M.A[5].P=Hoop-Axis*2.-Side*2.;
            const FString Label=FString::Printf(TEXT("%s %d hand=%d"),Id,Angle,int(Left));
            if (!TestTrue(Label+TEXT(" activation"),M.Commit(0,Axis))) continue;
            if (M.LegendaryFrozen()) M.Step(M.LegendaryDurationS,{});
            M.Travel(M.Duration);
            if (!TestTrue(Label+TEXT(" launches"),M.Phase==EPlay::Dunk)) continue;
            const int Steps=FMath::RoundToInt(M.Duration*60.f);
            FString Trace;
            V2 Previous=H.P;
            for (int Tick=0;Tick<Steps;++Tick)
            {
                if (Tick) M.Travel(M.Duration*Tick/Steps-M.Elapsed);
                const V2 Gap=Hoop-H.P;
                if (Pivot)
                {
                    Trace+=FString::Printf(TEXT("%.4f,%.4f,%.4f;"),-Gap.X,-Gap.Y,double(H.FinishLift));
                    TestTrue(Label+TEXT(" continuous"),V2::Distance(Previous,H.P)<.25);
                    if (H.FinishAge>=D.UltimateTiming.SpinEnd)
                        TestTrue(Label+TEXT(" faces hoop on original line"),
                            (Gap|Axis)>.8 && FMath::Abs(Gap|Side)<.002 && (H.Face|Axis)>.999);
                }
                Previous=H.P;
            }
            const double Near=(Hoop-H.P)|Axis;
            TestTrue(Label+TEXT(" pre-contact approach side"),Near>0);
            UE_LOG(LogTemp,Display,TEXT("ULTAPP 3v3 seed=119 %s near=%.6f path=%s"),*Label,Near,*Trace);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPivotFinishTest,"T3.Ultimate.PivotSpinDunk",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPivotFinishTest::RunTest(const FString&)
{
    auto M=FinishCourt("ji_yeon_park");
    const auto& U=M.Data[0].UltimateTiming;
    for (double Distance : {2.49,2.5,3.1,4.5,6.,8.,8.01})
    {
        auto Try=M;
        Try.A[0].P=Try.Rim(0)-V2(Distance,0);
        const bool In=Distance>=2.5 && Distance<=8.;
        if (!TestEqual(TEXT("Drive band"),Try.Commit(0,{}),In) || !In) continue;
        Try.Travel(.75f);
        TestTrue(TEXT("Correction complete at clip start"),
            FMath::Abs(V2::Distance(Try.A[0].P,Try.Rim(0))-U.StartDistanceM)<.001);
        Try.Travel(U.RimContact);
        TestTrue(TEXT("No extra lead-in time"),Try.Score[0]==2 && Try.BrokenEnd==0);
    }
    int Breaks=0;
    M.UI_AnkleBreaker.AddLambda([&](int,int){ ++Breaks; });
    M.A[2].P=M.A[0].P+V2(.9,-.6);
    M.A[3].P=M.A[0].P+V2(.9,.6);
    TestTrue(TEXT("Pivot call"),M.Commit(0,{}));
    const int Mark=M.RivalOrder(0)[0];
    TestEqual(TEXT("Equal pressure follows rival order"),M.A[0].TargetMark,Mark);
    M.Travel(.75f);
    auto Outside=M;
    Outside.A[2].P+=V2(0,-4);
    Outside.A[3].Down=1;
    const float MidSpin=(U.SpinStart+U.SpinEnd)*.5f;
    Outside.Travel(MidSpin);
    TestEqual(TEXT("No reach at distance or during a fall"),int(Outside.UltimateReached),0);
    for (int SpinTick=0;SpinTick<30;++SpinTick) M.Travel(MidSpin/30);
    for (int J : {2,3})
    {
        const auto& Q=M.A[J];
        const bool Reached=Q.FinishClip=="DefReach_Miss_L" || Q.FinishClip=="DefReach_Miss_R";
        TestEqual(TEXT("Only the marked defender reaches past the ball"),Reached,J==Mark);
        TestTrue(TEXT("Both defenders stay upright"),!Q.Down && !Q.Broken && Q.Bite.Clip.IsNone());
    }
    TestEqual(TEXT("Reach never fires ANKLES"),Breaks,0);
    M.Travel(U.RimContact-M.Elapsed-.01f);
    TestTrue(TEXT("Dunk in progress"),M.Phase==EPlay::Dunk && !M.Score[0] && !M.Scoop && !M.Victims);
    M.Travel(.01f);
    TestEqual(TEXT("No ankle-breaker through contact"),Breaks,0);
    TestTrue(TEXT("Rim contact scores and breaks hoop"),M.Score[0]==2 && M.BrokenEnd==0 &&
        FMath::IsNearlyEqual(M.A[0].Landing,U.Land-U.RimContact));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFinishStopsTest,"T3.Ultimate.FinishStops",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFinishStopsTest::RunTest(const FString&)
{
    for (FName Id : {FName("dani_reyes"),FName("ji_yeon_park")})
    {
        auto M=FinishCourt(Id);
        auto& Q=M.A[2];
        Q.P=M.A[0].P+V2(.8,0);
        Q.Face=V2(-1,0);
        Q.Victim=0;
        TestTrue(TEXT("Start tell"),M.Commit(0,{}));
        M.Travel(.29f);
        TestFalse(TEXT("Early poke"),M.CanPoke(2,M.A[0].P));
        M.Travel(.01f);
        TestTrue(TEXT("Window opens"),M.CanPoke(2,M.A[0].P));
        auto Late=M;
        Late.Travel(.26f);
        TestFalse(TEXT("Window closes before release"),Late.CanPoke(2,Late.A[0].P));
        M.Steal(2);
        TestTrue(TEXT("Timed strip cancels motion"),M.Owner==2 && M.Phase==EPlay::Carry &&
            M.A[0].FinishClip.IsNone() && !M.Score[0] && !Q.Air);

        for (const TCHAR* Stop : {TEXT("amara_okafor"),TEXT("mina_takahashi"),TEXT("freya_lindqvist"),
            TEXT("nadege_pierre_louis"),TEXT("saran_batbayar"),TEXT("defne_aksoy"),TEXT("soraia_vance")})
        {
            auto Counter=FinishCourt(Id);
            const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
            Counter.Data[2]=*Table->FindRow<FAthleteRow>(FName(Stop),TEXT("Counter"));
            auto& Guard=Counter.A[2];
            Guard.Meter=100;
            Guard.Plant=Guard.Pinch=1;
            Counter.A[3].Pinch=Counter.Data[2].UltimateArmS;
            const double Side=Counter.Data[2].UltimatePrimary=="ChasePin" ? -1. : 1.;
            Guard.P=Counter.A[0].P+V2(Side,0);
            if (Counter.Data[2].UltimatePrimary=="RimCatch" || Counter.Data[2].UltimatePrimary=="GateSwat")
                Guard.P=Counter.Rim(0)-V2(2,0);
            Guard.Face=V2(-Side,0);
            Counter.A[3].P=Counter.A[0].P+V2(0,1);
            Counter.A[3].Face=V2(0,-1);
            TestTrue(TEXT("Valid pressure"),Counter.Commit(0,{}));
            Counter.Travel(.5f);
            const auto& Primary=Counter.Data[2].UltimatePrimary;
            TestEqual(Counter.Data[2].UltimateName,Counter.CanUltimate(2,{}),
                Primary!="BlackoutPin" && Primary!="LaneCutOutlet");
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFadeFinishTest,"T3.Ultimate.DoubleExposure",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFadeFinishTest::RunTest(const FString&)
{
    auto M=FinishCourt3("luana_ferraz");
    const auto& D=M.Data[0];
    const auto& U=D.UltimateTiming;
    auto& H=M.A[0];
    auto& Q=M.A[3];
    Q.P=H.P+V2(D.UltimateRangeM+.01,0);
    M.A[4].P=H.P-V2(0,D.UltimateRangeM+.01);
    TestFalse(TEXT("Fade requires pressure"),M.CanUltimate(0,{}));
    Q.P=H.P+V2(.58,0);
    // Mid-range only: the shared check and its refusal agree on the 2.5 m to max band.
    const double Inner=M.ThreeLine()-UltimateTracks::FadeInsideM;
    TestEqual(TEXT("Always a two"),D.UltimatePoints,2);
    TestTrue(TEXT("Band ends well inside the arc"),D.UltimateMinM==2.5f && D.UltimateMaxM<Inner);
    for (const double R : {D.UltimateMinM-.05,D.UltimateMinM+.01,3.,D.UltimateMaxM-.01,D.UltimateMaxM+.05})
    {
        auto Band=M;
        Band.A[0].P=Band.Rim(0)-V2(R,0);
        Band.A[3].P=Band.A[0].P+V2(.58,0);
        Band.A[4].P=Band.A[0].P-V2(0,3);
        const bool In=R>=D.UltimateMinM && R<=D.UltimateMaxM;
        const FString At=FString::Printf(TEXT(" at %.2f m"),R);
        TestEqual(TEXT("Shared check")+At,Band.CanUltimate(0,{}),In);
        TestEqual(TEXT("Refusal reason")+At,Band.UltimateBlocker(0,{}),
            In ? FString() : FString(R<D.UltimateMinM ? TEXT("too close") : TEXT("too far")));
        // The clamp keeps the release half a metre inside and at least half the authored fade.
        const V2 Release=UltimateTracks::FadeRelease(Band,0,Band.A[0].P,Band.Rim(0));
        const double Keep=UltimateTracks::FadeScale(Band,0,Band.A[0].P,V2(1,0),Band.Rim(0));
        TestTrue(TEXT("Release inside the arc")+At,V2::Distance(Release,Band.Rim(0))<=Inner+1e-3);
        if (In) TestTrue(TEXT("Fade keeps at least half its length")+At,Keep>=.5 && Keep<1);
    }
    auto Real=M;
    M.ThreeRadiusM=8; // A long arc keeps the authored fade unclamped for the timing checks below.
    TestTrue(TEXT("Fade starts in range on the real arc"),Real.Commit(0,{}));
    Real.Travel(D.UltimateTellS);
    // Measure the feet on the release frame: the authored fade keeps drifting back after the ball leaves.
    Real.Travel(U.BallRelease-D.UltimateTellS-.001f);
    const double Release=V2::Distance(Real.A[0].P,Real.Rim(0));
    TestTrue(FString::Printf(TEXT("Clamped release fades back but stays inside (%.3f m, inner %.3f, keep %.3f)"),Release,Inner,
        UltimateTracks::FadeScale(Real,0,Real.A[0].FinishOrigin,Real.A[0].FinishAxis,Real.Rim(0))),Release>3.2 && Release<=Inner+.01);
    Real.Travel(.011f);
    TestEqual(TEXT("Release value is two"),Real.Points,2);
    Real.Travel(Real.Duration-Real.Elapsed);
    TestTrue(TEXT("Guaranteed two on the real arc"),Real.Score[0]==2 && Real.BrokenEnd<0);
    TestTrue(TEXT("Fade starts in range"),M.Commit(0,{}));
    M.Travel(.5f);
    TestTrue(TEXT("Tell overlaps spin"),M.Phase==EPlay::Tell && H.FinishAge>U.Spin1Start && H.FinishAge<U.Spin1End);
    M.Travel(.25f);
    TestTrue(TEXT("Shot continues without restarting"),M.Phase==EPlay::Shot && H.FinishAge==D.UltimateTellS);
    M.Travel(D.UltimateRelayS-D.UltimateTellS);
    TestEqual(TEXT("Nearest defender reacts"),Q.FinishClip,U.Reaction);
    M.Travel(U.BallRelease-D.UltimateRelayS);
    TestTrue(TEXT("Release spacing"),FMath::Abs(V2::Distance(H.P,Q.P)-3.30)<.01);
    M.Travel(.15f);
    TestTrue(TEXT("Recovery ends before score"),Q.FinishClip.IsNone() && !M.Score[0]);
    M.Travel(M.Duration-M.Elapsed);
    TestTrue(TEXT("Guaranteed two without hoop break"),M.Score[0]==2 && M.BrokenEnd<0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSharedReachTest,"T3.Ultimate.SharedReach",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSharedReachTest::RunTest(const FString&)
{
    auto M=FinishCourt("luana_ferraz");
    const V2 Start=M.A[0].P;
    M.A[2].P=Start+V2(.58,0);
    M.A[3].P=Start+V2(-1.1,1.15);
    TestTrue(TEXT("Paired fade under pressure"),M.Commit(0,{}));
    M.Travel(M.Data[0].UltimateTellS);
    for (int N=0;N<36;++N) M.Travel(1.f/60);
    TestTrue(TEXT("The paired defender keeps the authored spin reaction"),
        M.A[2].FinishClip==M.Data[0].UltimateTiming.Reaction && !(M.UltimateReached&(1<<2)));
    TestTrue(TEXT("Amara independently reaches for the passing ball"),
        (M.UltimateReached&(1<<3)) && !M.A[3].Broken && !M.A[3].Down);
    for (int N=0;N<60;++N) M.Travel(1.f/60);
    TestTrue(TEXT("The miss ends without a second swipe"),M.A[3].FinishClip.IsNone());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimateReboundTest,"T3.Ultimate.ReboundRelease",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUltimateReboundTest::RunTest(const FString&)
{
    for (FName Id : {FName("luana_ferraz"),FName("ji_yeon_park")})
    {
        FMatch M;
        const FName Names[]={"dani_reyes","amara_okafor","mina_takahashi",Id,"freya_lindqvist","camille_laurent"};
        M.Start(-1,119,Names,0,false,FString(),3);
        M.Gain(0);
        M.Live=3;
        auto& H=M.A[3];
        const auto& D=M.Data[3];
        const auto& U=D.UltimateTiming;
        const bool Fade=D.UltimatePrimary=="DoubleSpinFade";
        H.P=Fade ? V2(-7.22,-.85) : V2(-5.75,.65);
        H.Air=.2f;
        H.NormalJump=true;
        M.Secure(3);
        TestTrue(TEXT("Rebound ends the block state"),!H.Air && !H.NormalJump);
        H.Meter=D.UltimateCost;
        M.A[0].P=H.P+V2(-.58,0);
        M.A[1].P=H.P+V2(-1,1);
        M.A[2].P=V2(12,6);
        M.A[5].P=V2(12,-6);
        H.NormalJump=true; // Also cover a stale flag from any other possession transition.
        if (!TestTrue(TEXT("Left basket activation"),M.Commit(3,{}))) continue;
        M.Travel(D.UltimateTellS);
        TestFalse(TEXT("Scorer never samples the defender jump"),H.NormalJump || H.Air>0);
        if (Fade)
        {
            M.Travel(U.BallRelease-D.UltimateTellS-.001f);
            const FVector Before(M.Ball,M.Z);
            TestTrue(TEXT("Ball stays above the retreating feet"),V2::Distance(M.Ball,H.P)<.5 &&
                V2::Distance(H.P,M.Rim(1))<=M.ThreeLine()-UltimateTracks::FadeInsideM+.01);
            M.Travel(.002f);
            TestTrue(TEXT("Continuous socket to flight across release"),FVector::Distance(Before,FVector(M.Ball,M.Z))<.05);
            TestEqual(TEXT("Two at visible release"),M.Points,2);
            M.Travel(M.Duration-M.Elapsed);
            TestEqual(TEXT("Release value survives landing"),M.Score[1],2);
        }
        else
        {
            M.Travel(U.RimContact-.001f);
            TestTrue(TEXT("Both body and socket reach rim before break"),!M.Repair && H.FinishLift>1 &&
                V2::Distance(H.P,M.Rim(1))<1 && V2::Distance(M.Ball,M.Rim(1))<.03);
            M.Travel(.002f);
            TestTrue(TEXT("Hoop breaks at authored socket contact"),M.Repair>0 && M.Score[1]==2 &&
                FMath::IsNearlyEqual(H.FinishAge,U.RimContact) &&
                FVector::Distance(FVector(M.Ball,M.Z),FVector(M.Rim(1),M.T.RimHeight))<.001);
            M.SeekFinish(3,U.RimHangEnd);
            TestTrue(TEXT("Hang stays at cylinder"),V2::Distance(H.P,M.Rim(1))<1 && H.FinishLift>1);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimatePokeTest,"T3.Ultimate.PokeVersusReach",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUltimatePokeTest::RunTest(const FString&)
{
    for (FName Id : {FName("dani_reyes"),FName("tala_dizon")})
    {
        auto Base=FinishCourt(Id);
        auto& D=Base.Data[0];
        Base.A[0].P=Base.Rim(0)-V2(D.UltimateMaxM-.25,0);
        Base.A[2].P=Base.A[0].P+V2(.8,0);
        Base.A[3].P=Base.A[0].P+V2(0,D.UltimateRadiusM+4);
        if (!TestTrue(TEXT("Pressure at activation"),Base.Commit(0,{}))) continue;
        for (float Age : {D.UltimatePokeStartS-.01f,D.UltimatePokeStartS,.433f,.533f,D.UltimatePokeEndS,D.UltimatePokeEndS+.01f})
        {
            auto Trial=Base;
            Trial.Travel(Age);
            Trial.A[2].P=Trial.A[0].P+V2(.8,0);
            Trial.A[2].Face=V2(-1,0);
            Trial.A[2].Victim=0;
            Trial.Steal(2);
            TestEqual(TEXT("Only legal tell contact steals"),Trial.Owner==2,Age>=D.UltimatePokeStartS && Age<=D.UltimatePokeEndS);
        }
        Base.Travel(D.UltimateTellS);
        const bool Fake=D.UltimatePrimary=="UpAndUnder";
        if (Fake) Base.Travel(D.UltimateTiming.FakePeak-D.UltimateTellS+.01f);
        auto& Help=Base.A[3];
        Help.P=Base.Ball+V2(0,.5);
        Help.Face=V2(0,-1);
        Base.Z=Base.T.Hand;
        Base.UltimateReaches(1.f/60);
        TestTrue(TEXT("Unpaired help plays a miss"),Help.FinishClip=="DefReach_Miss_L" || Help.FinishClip=="DefReach_Miss_R");
        TestTrue(TEXT("Cosmetic reach has no steal window"),!Help.Reach && !Base.CanPoke(3,Base.A[0].P) && Base.Owner==0);
        Base.Travel(Base.Duration-Base.Elapsed);
        TestTrue(TEXT("Cosmetic reach preserves the dunk"),Base.Score[0]==2 && Base.Repair>0);
    }
    return true;
}
#endif
