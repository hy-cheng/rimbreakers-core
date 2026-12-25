#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDefensiveTouchTest,"T3.Defense.PhysicalContact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDefensiveTouchTest::RunTest(const FString&)
{
    for (int Size:{2,3})
    {
        FMatch M;
        M.Start(-1,119,nullptr,0,false,FString(),Size);
        M.Gain(0);
        M.Live=1; // Act ignores inputs before the live clock starts.
        const int D=Size;
        auto& Q=M.A[D];
        auto& T=Q.Bowl.Touch;
        auto& R=M.BowlRules;
        Q.Mark=0;
        M.A[0].P={};
        M.A[0].Face={1,0};
        M.A[0].Mark=D;
        Q.P={1.15,0};
        Q.Face={-1,0};
        Q.Fuel=70;
        R.CheckChance=1;
        auto Tick=[&](float Dt){DefensiveContact::Tick(M,Dt);};
        Tick(.19f);
        TestFalse(TEXT("Dwell before reach"),T.Checking());
        Tick(.02f);
        TestTrue(TEXT("Check starts without cost"),T.Checking() && T.CheckLeft>=.6f &&
            T.CheckLeft<=1.4f && Q.Fuel==70 && !Q.Lock && !T.HipSocket.IsNone());
        Q.P.X=1.4;
        Tick(.14f);
        TestTrue(TEXT("Retain within release range"),T.Checking() && T.Weight==1);
        Q.P.X=1.46;
        Tick(.01f);
        TestTrue(TEXT("Break away and cool"),!T.Checking() && T.Rest>=.8f && T.Rest<=1.8f);
        Q.P.X=.95;
        Tick(.5f);
        TestFalse(TEXT("Cooldown"),T.Checking());
        Tick(3);
        Tick(.31f);
        Q.Palm=.2f;
        Tick(.01f);
        TestFalse(TEXT("Raised hand breaks check"),T.Checking());
        Q.Palm=0;
        Q.Stance=M.T.PlantTime;
        M.A[0].Fuel=50;
        auto Straight=M;
        FCommands Drive;
        Drive.Move={1,0};
        Drive.Turbo=true;
        Straight.Act(0,Drive,1.f/60);
        TestTrue(TEXT("Contained turbo drive jams before movement without a flick"),
            Straight.A[0].Bowl.Touch.JoltLeft>0 && Straight.A[D].Bowl.Touch.Jams==1);
        Straight.A[D].Lock=0;
        DefensiveContact::Tick(Straight,R.JamRestS+.01f);
        DefensiveContact::DriveStart(Straight,0,Drive.Move);
        TestEqual(TEXT("Held drive cannot retrigger after cooldown"),Straight.A[D].Bowl.Touch.Jams,1u);
        auto Open=M;
        Open.A[D].Stance=0;
        Open.Data[D].Steal=Open.Data[D].Power=95;
        Open.Data[0].Power=40;
        Open.A[D].Fuel=30; // Less turbo than the driver, but the screen comparison wins.
        TestTrue(TEXT("Uncontained screen edge"),!Open.IsContained(0) && Open.ScreenEdge(0,D)<=R.EscapeEdge);
        for (int Case=0;Case<3;++Case)
        {
            auto Miss=Open;
            if (Case==0) Miss.A[D].P={1.21,0};
            if (Case==1) Miss.A[D].P={.2,.9};
            if (Case==2) Miss.A[D].Broken=true;
            Miss.Act(0,Drive,1.f/60);
            TestEqual(TEXT("Distant, off-axis or beaten guard cannot jam"),Miss.A[D].Bowl.Touch.Jams,0u);
            Miss.A[D].P={.95,0};
            Miss.A[D].Broken=false;
            DefensiveContact::DriveStart(Miss,0,Drive.Move);
            TestEqual(TEXT("No delayed contact on a held sprint"),Miss.A[D].Bowl.Touch.Jams,0u);
        }
        auto Strong=Open;
        Strong.Data[D].Steal=Strong.Data[D].Power=40;
        Strong.Data[0].Power=99;
        Strong.A[D].Fuel=90;
        Strong.A[0].CrossAge=UE_SMALL_NUMBER;
        Strong.A[0].Stride=Drive.Move;
        Strong.StartDefenseMove(0,true);
        TestTrue(TEXT("Strong uncontained dribble beats higher turbo"),Strong.A[D].Bowl.Touch.Jams==1 &&
            !Strong.A[0].Bowl.Touch.JoltLeft && Strong.A[D].Fuel==90);
        Open.Act(0,Drive,1.f/60);
        TestTrue(TEXT("Uncontained turbo start uses screen edge"),Open.A[0].Bowl.Touch.JoltLeft>0 &&
            Open.A[D].Bowl.Touch.Jams==1 && Open.A[D].Fuel==30-R.JamCost);
        const auto& Stop=Open.A[D].Bowl;
        TestTrue(TEXT("Winning jam resolves this drive once"),Stop.Driver==0 &&
            Stop.DriveId==Open.Id && Stop.Resolved && !Stop.Shoulder);
        auto Lose=M;
        Lose.A[D].Fuel=40;
        Lose.StartDefenseMove(0,true);
        TestTrue(TEXT("Lost read is cosmetic"),!Lose.A[0].Bowl.Touch.JoltLeft &&
            Lose.A[D].Bowl.Touch.Other==0 && Lose.A[D].Fuel==40);
        M.StartDefenseMove(0,true);
        TestTrue(TEXT("Attached pairs jam with jolt"),T.Other==0 && M.A[0].Bowl.Touch.JoltLeft>0 &&
            T.Age==M.A[0].Bowl.Touch.Age && Q.Fuel==64 && Q.Lock==R.JamRecoveryS);
        Q.Lock=0;
        Tick(.4f);
        TestFalse(TEXT("Matchup cooldown"),DefensiveContact::BlowBy(M,0,D,true));
        Q.Mark=1;
        M.A[1].Mark=D;
        M.A[1].P={};
        M.A[1].Route=ERoute::Backdoor;
        M.Data[D].Steal=M.Data[D].Power=95;
        M.Data[1].Power=45;
        TestTrue(TEXT("Screen escape edge"),M.ScreenEdge(1,D)<=R.EscapeEdge);
        DefensiveContact::Cut(M,1,{-4,0});
        DefensiveContact::Cut(M,1,{.5,0});
        Q.Broken=true;
        DefensiveContact::Cut(M,1,{4,0});
        Q.Broken=false;
        TestTrue(TEXT("No jam retreating, walking or beaten"),T.Other<0);
        auto Heavy=M;
        Heavy.Data[1].Power=99;
        Heavy.Data[D].Power=Heavy.Data[D].Steal=45;
        DefensiveContact::Cut(Heavy,1,{4,0});
        TestTrue(TEXT("Power wins without slow"),Heavy.A[D].Bowl.Touch.Other==1 &&
            !Heavy.A[1].Bowl.Touch.JoltLeft && Heavy.A[D].Fuel==64);
        DefensiveContact::Cut(M,1,{4,0});
        const auto Step=DefensiveContact::Travel(M,1,{1,0});
        const double Angle=FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Step.Y,Step.X)));
        TestTrue(TEXT("Different matchup gets speed loss and deflection"),
            FMath::IsNearlyEqual(Step.Size(),.6,.001) && Angle>=15 && Angle<=25 && Q.Fuel==58);
        Tick(.31f);
        TestTrue(TEXT("Full speed returns"),DefensiveContact::Travel(M,1,{1,0})==V2(1,0));
    }
#if WITH_EDITOR
    FMatch Drill;
    Drill.Start(-1,119,nullptr,180,true,FString(),3);
    Drill.Harness=true;
    Drill.BowlRules.ContactDrill=true;
    bool Check=false, Cut=false, Ball=false;
    for (int F=0;F<420;++F)
    {
        Drill.Step(1.f/60,{});
        for (int I:Drill.Players())
        {
            const auto& T=Drill.A[I].Bowl.Touch;
            Check|=T.Checking() && T.Weight>0;
            if (T.JoltLeft>0)
            {
                Cut|=Drill.Owner!=I;
                Ball|=Drill.Owner==I;
            }
        }
    }
    TestTrue(TEXT("QA hand plant"),Check);
    TestTrue(TEXT("QA backdoor jolt"),Cut);
    TestTrue(TEXT("QA blow-by jolt"),Ball);
#endif
    return true;
}
#endif
