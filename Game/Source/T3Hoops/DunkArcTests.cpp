#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDunkArcTest,"T3.Rules.DunkArc",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDunkArcTest::RunTest(const FString&)
{
    for (int Side : {0,1})
    {
        FMatch Base;
        // Give each side a legal finisher so this isolates the arc limit.
        const FName Lineup[]={"val_kovacs","sina_taufa","mina_takahashi",
            "amara_okafor","nadege_pierre_louis","ishani_menon"};
        Base.Start(-1,119,Lineup,180,true,FString(),3);
        Base.ConfigureQuickMatch();
        const int I=Base.First(Side), J=I+1;
        Base.Gain(I);
        Base.ThreeRadiusM=6;
        Base.CornerThreeM=5.7f;
        const auto Rim=Base.Rim(Side);
        const V2 In=Rim.GetSafeNormal();
        for (auto& P:Base.A)
        {
            P.Cancel();
            P.P=Base.Rim(1-Side);
            P.Fuel=Base.T.MaxTurbo;
            P.Velocity={};
        }
        Base.A[I].P=Rim-In*4.8+V2(0,3);
        Base.A[J].P=Rim-In*4.2;
        Base.Ball=Base.A[I].P;
        const auto Plan=Base.SolveAlleyOop(I,{},J);
        if (!TestTrue(TEXT("Open outlet inside line"),Plan.Valid())) return false;
        TestTrue(TEXT("Both plant and catch near rim"),Base.InCatchRange(Plan.BurstEnd) && Base.InCatchRange(V2(Plan.Catch)));
        const int C=PowerDunks::TrackFor("Dunk_C",5.85);
        if (!TestTrue(TEXT("C still available"),C>=0)) return false;
        for (const V2 Spot : {Rim-In*6., Rim-In*6.01, Rim-V2(0,Base.CornerThreeM), V2(0,0), -In*2.})
        {
            auto M=Base;
            M.A[I].P=M.Ball=Spot;
            M.A[I].Velocity=In*7.;
            M.A[I].Finish=EFinish::Power;
            FCommands Drive;
            Drive.Move=In;
            Drive.Turbo=true;
            TestFalse(TEXT("No paid long take"),M.CanPowerDunk(I,Drive));
            TestFalse(TEXT("No signature exception"),M.CanDunk(I,Drive,30,0));
            M.Launch(I,false,C);
            M.Launch(I,true);
            M.Launch(I,false);
            TestTrue(TEXT("Launch gate holds possession"),M.Phase==EPlay::Carry && M.Owner==I);
            for (const int Outside : {I,J})
            {
                auto Pass=Base;
                Pass.A[Outside].P=Spot;
                Pass.Ball=Pass.A[I].P;
                TestFalse(TEXT("Forecast rejects illegal end"),Pass.SolveAlleyOop(I,{},J).Valid());
                Pass.BeginPass(I,true,{},J);
                TestTrue(TEXT("RB+A keeps outlet and costs no receiver fuel"),Pass.Phase==EPlay::Pass &&
                    Pass.PassReceiver==J && !Pass.LobFlight && Pass.A[J].Fuel==Base.A[J].Fuel);
            }
            auto Ult=Base;
            Ult.Phase=EPlay::Dunk;
            Ult.Ultimate=Ult.Made=true;
            Ult.Elapsed=0;
            Ult.Duration=1;
            Ult.Caller=I;
            Ult.Origin=Ult.A[I].P=Spot;
            Ult.Goal=Rim;
            Ult.Travel(1.f/60);
            TestTrue(TEXT("Illegal Ultimate plant cannot enter flight"),Ult.Phase!=EPlay::Dunk && !Ult.Made);
        }
        auto Cached=Base;
        auto Bad=Plan;
        Bad.BurstEnd=Rim-In*5.;
        Cached.LaunchAlleyOop(I,J,Bad);
        TestTrue(TEXT("Stale plant becomes normal pass"),Cached.Phase==EPlay::Pass && !Cached.LobFlight);
        Base.A[I].P=Rim-In*5.85;
        Base.A[I].Finish=EFinish::Power;
        Base.Launch(I,false,C);
        TestTrue(TEXT("Legal C launches"),Base.Phase==EPlay::Dunk && Base.DunkTrack());
    }
    UE_LOG(LogTemp,Display,TEXT("DUNK_ARC 3v3 ends=2 spots=5"));
    return true;
}
#endif
