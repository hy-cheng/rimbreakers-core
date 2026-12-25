#include "LightsOut.h"
#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Animation/AnimSequence.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLightsOutTest,"T3.Ultimate.LightsOut",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FLightsOutTest::RunTest(const FString&)
{
    FMatch Base;
    const FName Lineup[]={"tala_dizon","freya_lindqvist","mina_takahashi","camille_laurent"};
    Base.Start(-1,119,Lineup);
    Base.Gain(0);
    Base.Live=1;
    Base.Human=1;
    Base.Selected=2;
    Base.A[0].Meter=100;
    Base.A[0].Stationary=0;
    for (double Range : {5.99,10.01})
    {
        Base.A[0].P=Base.Rim(0)-V2(Range,0);
        TestFalse(TEXT("Outside the band"),Base.CanUltimate(0,{}));
    }
    Base.A[0].P=Base.Rim(0)-V2(8,0);
    Base.A[2].P=Base.A[0].P-V2(1,0);
    Base.A[3].P=Base.A[0].P+V2(0,1);
    TestFalse(TEXT("No front defender"),Base.CanUltimate(0,{}));
    Base.A[3].P=Base.A[0].P+V2(.5,7);
    TestTrue(TEXT("A wide defender just ahead counts"),Base.CanUltimate(0,{}));
    Base.A[3].P=Base.A[0].P+V2(.5,8);
    TestFalse(TEXT("A defender beyond eight metres is outside"),Base.CanUltimate(0,{}));
    int Used=0;
    for (int Cm=600;Cm<=1000;Cm+=10)
    {
        auto M=Base;
        const double Range=Cm*.01;
        auto& P=M.A[0];
        P.P=M.Rim(0)-V2(Range,0);
        M.A[2].P=P.P+V2(1,0);
        M.A[3].P=P.P-V2(.5,0); // Closer, but behind Tala.
        M.DunkRolls=Base.DunkRolls;
        int Breaks=0;
        M.UI_AnkleBreaker.AddLambda([&](int I,int J) { if (I==0 && J==2) ++Breaks; });
        if (!TestTrue(TEXT("Moving trigger across entire band"),M.Commit(0,{}))) return false;
        M.Travel(.74f);
        TestTrue(TEXT("No anticipation during tell"),M.Phase==EPlay::Tell && M.A[2].Bite.Clip.IsNone());
        M.Travel(.01f);
        Base.DunkRolls=M.DunkRolls;
        const int Index=M.LastDunk[0];
        if (!TestTrue(TEXT("Eligible power finish"),LightsOut::Eligible(Index,Range))) return false;
        Used|=1<<(Index-PowerDunks::Count);
        const auto& D=M.Data[0];
        const V2 Start=M.A[2].P, Right(P.FinishAxis.Y,-P.FinishAxis.X);
        M.Travel(D.UltimateRelayS-.01f);
        TestTrue(TEXT("Balanced follow before bite"),!M.A[2].FinishClip.IsNone() && !M.A[2].Broken && M.A[2].Bite.Clip.IsNone());
        M.Travel(D.UltimateRelayS-M.Elapsed);
        TestTrue(TEXT("Anticipation at profile marker"),M.A[2].Bite.Clip=="DefBite_AnkleBreaker_L" && !Breaks);
        TestTrue(TEXT("Follow shuffles 24 cm to Tala's right"),V2::Distance(M.A[2].P,Start+Right*.24)<.001);
        M.Travel(D.UltimateHitS-D.UltimateRelayS);
        TestTrue(TEXT("Forced plant locks the defender"),M.A[2].Broken && M.A[2].Lock>0);
        TestEqual(TEXT("Wrong plant at F35"),Breaks,1);
        if (Cm==800)
        {
            auto Human=M,Idle=M;
            FCommands Input;
            Input.Move=V2(0,1);
            Input.Jump=Input.Reach=true;
            Human.Step(1.f/60,Input);
            Idle.Step(1.f/60,{});
            TestTrue(TEXT("Selected human cannot cancel the ankle-breaker"),
                Human.Selected==2 && Human.A[2].Broken && !Human.A[2].Air && !Human.A[2].Reach &&
                Human.A[2].P==Idle.A[2].P && Human.A[2].Bite.Clip==D.UltimateTiming.Reaction);
        }
        M.Travel(43.f/30-D.UltimateHitS);
        const V2 Step=P.P-P.FinishOrigin;
        TestTrue(TEXT("Unscaled F43 root"),FMath::Abs((Step|Right)-1.589956)<.0001 &&
            FMath::Abs((Step|P.FinishAxis)-.608035)<.0001);
        auto Skip=M;
        Skip.Travel(Skip.Duration-Skip.Elapsed-.01f);
        TestTrue(TEXT("Skipping across recovery clears the lock"),Skip.A[2].Bite.Clip.IsNone() && !Skip.A[2].Broken);
        M.Travel(LightsOut::RecoveryStart()-M.Elapsed-.01f);
        TestTrue(TEXT("Locked until RecoverStart"),M.A[2].Broken && M.A[2].Lock>0);
        M.Travel(LightsOut::RecoveryStart()-M.Elapsed);
        TestTrue(TEXT("RecoverStart releases lock while pose continues"),!M.A[2].Broken && !M.A[2].Lock &&
            M.A[2].Bite.Clip==D.UltimateTiming.Reaction);
        M.Travel(LightsOut::RecoveryEnd()-M.Elapsed);
        TestTrue(TEXT("RecoverEnd clears reaction"),M.A[2].Bite.Clip.IsNone() && M.A[2].FinishClip.IsNone());
        const FName AirSwitch(TEXT("UL_Tala_AirSwitch"));
        if (M.Elapsed<M.Duration-.5f)
        {
            auto Early=M;
            Early.Travel(Early.Duration-.5f-Early.Elapsed);
            TestTrue(TEXT("Dunk track before the air switch window"),Early.A[0].FinishClip!=AirSwitch);
        }
        M.Travel(M.Duration-M.Elapsed-.01f);
        TestTrue(TEXT("No early score"),!M.Score[0] && M.Phase==EPlay::Dunk && !M.Victims);
        TestTrue(TEXT("Air switch owns the last 14 frames before release"),P.FinishClip==AirSwitch &&
            FMath::IsNearlyEqual(LightsOut::LocalTime(Index,P.FinishAge),14.f/30-.01f,.002f));
        M.Travel(.01f);
        TestTrue(TEXT("Release hands back to the dunk track"),P.FinishClip!=AirSwitch);
        TestTrue(TEXT("One break, slam and hoop repair"),Breaks==1 && M.Score[0]==2 && M.BrokenEnd==0);
    }
    TestEqual(TEXT("All three variants reachable"),Used,7);
    for (const TCHAR* Bind : {TEXT("Guard"),TEXT("Forward")})
        TestNotNull(TEXT("Air switch imported on both binds"),LoadObject<UAnimSequence>(nullptr,
            *FString::Printf(TEXT("/Game/Hoops/%s/TimingV2/UL_Tala_AirSwitch.UL_Tala_AirSwitch"),Bind)));
    return true;
}
#endif
