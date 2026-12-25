#include "Match.h"
#include "Scouting.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPassFundamentals,"T3.Rules.PassFundamentals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPassFundamentals::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for(int Trial=0;Trial<23;++Trial)
    {
        FMatch M;
        M.Start(-1,119);
        M.Gain(0);
        M.Live=2;
        auto& P=M.A[0];
        auto& Q=M.A[1];
        P.ForwardRig=false; // Baseline speeds; paired frames covered below.
        P.P={-3,0};
        P.Face=V2(1,0).GetRotated(Trial*18.);
        Q.P={3,0};
        Q.Velocity={};
        M.A[2].P=M.A[2].Prev={0,5};
        M.A[3].P=M.A[3].Prev={0,-5};
        const int Kind=Trial>=21 ? 0 : Trial%3;
        M.Data[0].ReplacesMove=Kind==1 ? "Chest:Bounce" : "Chest:Pass";
        FCommands Send;
        Send.Pass=true;
        Send.Move={1,0};
        Send.Lob=Send.PlainLob=Kind==2;
        M.Act(0,Send,Dt);
        for(int Tick=1;Tick<6 && P.Throw.Left;++Tick) M.Act(0,{},Dt);
        TestTrue(TEXT("Pass accepted"),M.Phase==EPlay::Pass && M.PassReceiver==1);
        const float Arrival[]={.429f,.522f,.632f};
        TestTrue(TEXT("Six metre flight"),FMath::Abs(M.Duration-Arrival[Kind])<=Dt);
        if(Trial>=20)
        {
            if(Trial==20)
            {
                Q.Velocity={0,2};
                TestTrue(TEXT("Lead"),M.Lead(Q).Equals({3,.4},.001));
                Q.Velocity={0,8};
                TestTrue(TEXT("Capped lead"),M.Lead(Q).Equals({3,1},.001));
                continue;
            }
            auto& D=M.A[2];
            D.P=D.Prev={0,0};
            D.Face={-1,0};
            D.Reach=Trial==21 ? .08f : 0;
            M.PassFlight(1,M.Duration);
            TestEqual(TEXT("Chest lane picked even during poke"),M.Owner,2);
            continue;
        }
        M.PassFlight(1,M.Duration);
        TestEqual(TEXT("Open catch"),M.Owner,1);
        FCommands Drive;
        Drive.Move={1,0};
        M.Act(1,Drive,Dt);
        TestTrue(TEXT("Immediate drive"),Q.P.X>3);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFramePassTest,"T3.Rules.FramePassing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFramePassTest::RunTest(const FString&)
{
    FMatch Base;
    Base.Start(-1,119,nullptr,180,false,FString(),3);
    Base.Gain(0);
    Base.Live=2;
    for (auto& P:Base.A)
    {
        P.Cancel();
        P.Velocity={};
        P.Fuel=Base.T.MaxTurbo;
    }
    Base.A[0].P={-3,0};
    Base.A[1].P={3,0};
    Base.A[4].P=Base.A[4].Prev={0,5};
    Base.A[3].P=Base.A[3].Prev={0,-5};
    Base.A[2].P=Base.A[2].Prev={-6,4};
    Base.A[5].P=Base.A[5].Prev={-7,-4};
    Base.A[0].ForwardRig=false;
    Base.Data[0].Handle=60; // isolate frame and pass kit
    const float GuardReach=Base.PickReach(0,4);
    for (bool Big:{false,true})
    {
        FMatch Restart=Base;
        for(auto& Player:Restart.A) Player.ForwardRig=Big;
        Restart.Restart(0);
        TestTrue(TEXT("Inbound scales only flight"),FMath::IsNearlyEqual(Restart.Duration,
            Restart.T.Inbound/(Big ? .9f : 1.f),.0001f));
        FMatch Read=Base;
        Read.A[0].ForwardRig=Big;
        Read.Data[0].ReplacesMove="Chest:Pass";
        Read.Live=Read.Clock=Read.Time=Read.Transition=8;
        Read.A[0].P={};
        Read.A[1].P={6,0};
        Read.A[4].P=Read.A[4].Prev={1,5};
        Read.A[3].P=Read.A[3].Prev={-4,-5};
        const auto Outlet=HoopsAI::FPlanRead(Read,0).DeliveryTo(1);
        Read.BeginPass(0,false,{},1);
        TestTrue(TEXT("AI and live outlet flight agree"),FMath::IsNearlyEqual(Outlet.Flight,Read.Duration,.0001f));
        const float Scale=Big ? .9f : 1.f;
        for (int Kind=0;Kind<6;++Kind)
        {
            FMatch M=Base;
            M.A[0].ForwardRig=Big;
            M.A[1].ForwardRig=!Big;
            auto& D=M.Data[0];
            D.ReplacesMove=Kind==1 ? "Chest:Bounce" : Kind==3 ? "Chest:Skip" : "Chest:Pass";
            D.MoveSpeedMps=20;
            D.MoveDistanceM=3;
            D.SignatureValue=17;
            const bool Lob=Kind==2 || Kind==5;
            M.A[0].Feed=Kind>=4;
            if (Lob && M.A[0].Feed)
            {
                // Keep the six-metre flight and marginal catch, with both
                // ends of the powered feed inside the arc.
                M.A[0].P=M.Rim(0)-V2(3,3);
                M.A[1].P=M.Rim(0)-V2(3,-3);
            }
            const float Rates[]={M.T.PassSpeed,M.T.BounceSpeed,M.T.LobSpeed,20,23,17};
            const float Forecast=M.DeliverySpeed(0,M.A[1].P,Lob,M.A[0].Feed);
            M.BeginPass(0,Lob,{},1,true);
            TestTrue(TEXT("Forecast rate matches live kit"),FMath::IsNearlyEqual(Forecast,M.PassRate) &&
                FMath::IsNearlyEqual(M.PassRate,Rates[Kind]*Scale,.0001f));
            TestTrue(TEXT("Actual flight"),FMath::IsNearlyEqual(M.Duration,6.f/Forecast,.0001f));
            if (Lob)
            {
                M.A[1].P.Y+=M.T.Pass.CatchReachM*.9;
                M.Travel(M.Duration);
                TestTrue(TEXT("Placement error changes a marginal lob"),Big ? M.Phase==EPlay::Loose : M.Owner==1);
            }
        }
        FMatch Lane=Base;
        Lane.A[0].ForwardRig=Big;
        Lane.Data[0].ReplacesMove="Chest:Pass";
        Lane.A[4].P=Lane.A[4].Prev={0,GuardReach+.075};
        Lane.A[4].Face={0,-1};
        TestTrue(TEXT("Deflect reach follows passer"),FMath::IsNearlyEqual(Lane.PickReach(0,4,true),
            Base.PickReach(0,4,true)+(Big ? .15f : 0.f),.0001f));
        Lane.BeginPass(0,false,{},1);
        Lane.Travel(Lane.Duration);
        TestEqual(TEXT("Marginal lane picked only vs forward"),Lane.Owner,Big ? 4 : 1);
    }

    Base.A[0].P=Base.Rim(0)-V2(4.8,3);
    Base.A[1].P=Base.Rim(0)-V2(4.2,0);
    Base.A[4].P=Base.Rim(0)-V2(1,4);
    Base.A[3].P=Base.Rim(0)-V2(1,-4);
    Base.Data[1].Finish=85; // Hold receiver eligibility constant across passer frames.
    const auto Guard=Base.SolveAlleyOop(0,{},1);
    Base.A[0].ForwardRig=true;
    const auto BigPlan=Base.SolveAlleyOop(0,{},1);
    if (!TestTrue(TEXT("Both alley plans legal"),Guard.Valid() && BigPlan.Valid())) return false;
    TestTrue(TEXT("Placement miss probability"),FMath::IsNearlyEqual(1-BigPlan.Chance,1.25f*(1-Guard.Chance),.0001f));
    TestTrue(TEXT("Rip reach"),FMath::IsNearlyEqual(BigPlan.RipBonusM-Guard.RipBonusM,.15f));
    Base.BeginPass(0,true,{},1);
    if (!TestTrue(TEXT("Live alley matches preview"),Base.Alley.Index==BigPlan.Index && Base.Alley.Valid())) return false;
    Base.Travel(Guard.ToCatch());
    TestTrue(TEXT("Forward pass still airborne at guard time"),!Base.AlleyCaught &&
        FMath::IsNearlyEqual(BigPlan.Fraction(Base.Elapsed),.9f,.0001f));
    Base.AlleyProbe=EAlleyProbe::Running;
    Base.Travel(BigPlan.ToCatch()-Guard.ToCatch());
    TestTrue(TEXT("Arrives at grip on predicted tick"),Base.AlleyCaught &&
        FMath::IsNearlyEqual(Base.Elapsed,BigPlan.Apex,.0001f) &&
        FVector(Base.Ball,Base.Z).Equals(BigPlan.Catch,.001));
    return true;
}
#endif
