#include "roster/roster.h"
#include "Match.h"
#include "LightsOut.h"
#include "fixture.h"

namespace
{
FMatch FinishCourt(FName Id)
{
    FMatch M;
    const FName Names[]={Id,"freya_lindqvist","camille_laurent","mina_takahashi","amara_okafor","dani_reyes"};
    M.Start(-1,119,Names,0,false,FString(),3);
    RimRoster::Deal(M);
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

CORE_TEST(FUltimateApproachTest, "T3.Ultimate.ApproachSide")
bool FUltimateApproachTest::RunTest(const FString&)
{
    for (const TCHAR* Id : {TEXT("ji_yeon_park"),TEXT("val_kovacs"),TEXT("dani_reyes"),
                            TEXT("sina_taufa"),TEXT("tala_dizon")})
    {
        FMatch Base;
        const FName Lineup[]={FName(Id),"freya_lindqvist","camille_laurent",
                              "mina_takahashi","amara_okafor","soraia_vance"};
        Base.Start(-1,119,Lineup,180,true,FString(),3);
        RimRoster::Deal(Base);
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

CORE_TEST(FFadeFinishTest, "T3.Ultimate.DoubleExposure")
bool FFadeFinishTest::RunTest(const FString&)
{
    auto M=FinishCourt("luana_ferraz");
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

CORE_TEST(FUltimateReboundTest, "T3.Ultimate.ReboundRelease")
bool FUltimateReboundTest::RunTest(const FString&)
{
    for (FName Id : {FName("luana_ferraz"),FName("ji_yeon_park")})
    {
        FMatch M;
        const FName Names[]={"dani_reyes","amara_okafor","mina_takahashi",Id,"freya_lindqvist","camille_laurent"};
        M.Start(-1,119,Names,0,false,FString(),3);
        RimRoster::Deal(M);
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
