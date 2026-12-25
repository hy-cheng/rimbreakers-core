#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHornScoring,"T3.Rules.HornScoring",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FHornScoring::RunTest(const FString&)
{
    constexpr float TickS=1.f/60;
    FMatch Base;
    const FName Lineup[]={"val_kovacs","camille_laurent","amara_okafor","mina_takahashi"};
    Base.Start(-1,119,Lineup);
    Base.Gain(0);
    Base.Score[1]=1;
    Base.Live=3;
    Base.Time=TickS/2;
    Base.A[0].P=Base.Rim(0)-V2(8,3);
    Base.A[1].P=Base.Rim(0)-V2(3.25,0);
    Base.A[2].P=Base.Rim(0)-V2(1,4);
    Base.A[3].P=Base.Rim(0)-V2(1,-4);
    for (auto& P:Base.ActiveAthletes()) { P.Cancel(); P.Fuel=Base.T.MaxTurbo; }
    auto Check=[&](FMatch& M,int Shooter,int Expected,const TCHAR* Label)
    {
        int Calls=0;
        M.UI_BuzzerBeater.AddLambda([&](int32 I,int32 Value)
        {
            ++Calls;
            TestEqual(TEXT("Actual scorer"),I,Shooter);
            TestEqual(TEXT("Points"),Value,Expected);
        });
        auto Prediction=M;
        Prediction.Step(TickS,{});
        for (int F=0;F<300 && M.Phase!=EPlay::Final;++F) M.Step(TickS,{});
        TestTrue(Label,M.Phase==EPlay::Final && M.Score[0]==Expected);
        M.Step(TickS,{});
        M.Basket();
        TestEqual(TEXT("Final score sealed"),M.Score[0],Expected);
        TestEqual(TEXT("One event per make, none for misses"),Calls,Expected?1:0);
        M.UI_BuzzerBeater.Clear();
    };
    for (bool Made:{false,true})
    {
        auto M=Base;
        M.A[0].Hold=M.ShotTarget(0);
        M.Shoot();
        M.Made=Made;
        Check(M,0,Made?3:0,TEXT("Released jumper"));
    }
    for (bool Paid:{true,false})
    {
        auto M=Base;
        auto& H=M.A[0];
        H.P=M.Rim(0)-V2(2,0);
        H.PressD=2;
        H.Hold=M.T.ReadTime;
        H.Committed=Paid;
        H.Finish=EFinish::Power;
        Check(M,0,Paid?2:0,TEXT("Only committed power gathers survive"));
    }
    for (bool Caught:{false,true})
    {
        auto M=Base;
        M.A[1].Velocity={};
        M.BeginPass(0,true);
        if (!TestTrue(TEXT("Lob triggered"),M.Alley.Valid())) return false;
        M.Alley.Chance=M.Alley.ScreenedChance=Caught?100.f:0.f;
        Check(M,1,Caught?2:0,TEXT("Lob still requires a catch and rim contact"));
    }
    {
        auto M=Base;
        M.A[0].Meter=M.Data[0].UltimateCost;
        M.A[0].P=M.Rim(0)-V2(8,0);
        if (!TestTrue(TEXT("Val triggered before zero"),M.Commit(0,V2(1,0)))) return false;
        Check(M,0,2,TEXT("Ultimate dunk tell plays through"));
    }
    {
        auto M=Base;
        M.A[0].Hold=M.ShotTarget(0);
        M.A[0].Committed=true;
        M.A[0].Finish=EFinish::Jumper;
        Check(M,0,0,TEXT("Held jumper expires"));
    }
    {
        auto M=Base;
        M.Time=0;
        M.Points=2;
        M.Basket();
        TestFalse(TEXT("No late Ultimate"),M.Commit(0,{}));
        Check(M,0,0,TEXT("No new score at zero"));
    }
    for (bool Released:{false,true})
    {
        auto M=Base;
        M.Owner=M.Caller=1;
        M.ReleaseUltimate();
        M.Elapsed=M.Duration-M.Data[1].UltimateFlightS+M.Data[1].UltimateApexReleaseS+(Released?.01f:-.01f);
        Check(M,1,Released?3:0,TEXT("ApexThree uses physical release"));
    }
    return true;
}
#endif
