#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMidDriveTest,"T3.Rules.MidDrive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMidDriveTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    FMatch Base;
    Base.Start(0,119,nullptr,180,false,FString(),3);
    Base.ConfigureQuickMatch();
    Base.T.HandleBands.Reset(); // Isolate the finish from independent dribble losses.
    Base.Live=2;
    Base.Gain(0);
    for (int J:Base.Players())
    {
        auto& Q=Base.A[J];
        Q.Cancel();
        Q.P=Q.Prev=Base.Rim(1)+V2(1,J-3);
        Q.Velocity={};
        Q.Fuel=Base.T.MaxTurbo;
    }
    const int Mark=Base.First(1);
    Base.Data[0].Power=50;
    Base.Data[0].Finish=70;
    FCommands Press;
    Press.Shoot=Press.Turbo=true;
    Press.Move=V2(1,0);
    auto& H=Base.A[0];
    H.Face=Press.Move;
    H.Velocity=Press.Move*5.;
    H.P=H.Prev=Base.Ball=Base.Rim(0)-V2(5.3,0);
    FCommands Walk=Press;
    Walk.Turbo=false;
    TestTrue(TEXT("Normal X keeps jumper"),Base.Choose(0,Walk)==EFinish::Jumper);
    H.Velocity=V2(0,5);
    TestTrue(TEXT("No forward momentum"),Base.Choose(0,Press)==EFinish::Jumper);
    H.Velocity=Press.Move*5.;
    for (double D:{4.75,4.76,5.3,7.,7.01})
    {
        FMatch M=Base;
        auto& P=M.A[0];
        P.P=P.Prev=M.Ball=M.Rim(0)-V2(D,0);
        const bool Mid=D>4.75 && D<=7.;
        TestEqual(TEXT("Press edges"),M.MidRangeDrive(0,Press)==EMidDrive::Euro,Mid);
        if (!Mid) continue;
        TestTrue(TEXT("Picker launches without buffering"),M.Choose(0,Press)==EFinish::Lay && M.FinishNow(0,Press));
        M.Act(0,Press,Dt);
        if (!TestTrue(TEXT("Moving meter on press"),P.MidDrive==EMidDrive::Euro && P.Lay>0 &&
            P.MoveClip=="OB_Euro_Step" && P.LayTake==P.MoveClip && P.ShotCue()==EShotCue::Layup &&
            FMath::IsNearlyEqual(P.LayElapsed,Dt) && FMath::IsNearlyEqual(P.TravelM,2.4f))) return false;
        const float Span=P.LaySpan;
        const auto& Profile=M.MoveTiming(P.MoveClip);
        TestTrue(TEXT("Entry speed through first support"),
            P.LeadM/P.LeadEnd(Profile)>=P.RunIn.Size()-.01);
        TestTrue(TEXT("No change to meter duration"),
            FMath::IsNearlyEqual(Span,M.LayTiming.Span(Profile.LayTime)+M.LeadSeconds(0,P.MidDrive,float(D)),.001f));
        double Side=0;
        for (int N=1;N<210 && M.Phase==EPlay::Carry;++N)
        {
            FCommands C;
            C.Release=P.LayButton<0 && P.LayElapsed>=Span*M.LayTiming.Peak;
            M.Act(0,C,Dt);
            Side=FMath::Max(Side,FMath::Abs(P.P.Y));
        }
        UE_LOG(LogTemp,Display,TEXT("MID_PROOF seed=119 press=%.3f span=%.3f side=%.3f releaseM=%.3f"),
            D,Span,Side,V2::Distance(P.P,M.Rim(0)));
        TestTrue(TEXT("Euro cuts and reaches release with follow-through"),Side>.001 && M.Phase==EPlay::Shot &&
            M.Scoop && P.MidDrive==EMidDrive::Euro && FMath::Abs(V2::Distance(P.P,M.Rim(0))-.6)<.05);
    }
    auto Traffic=Base;
    Traffic.A[Mark].P=H.P+V2(1,.2);
    Traffic.A[Mark].Face=-H.Face;
    Traffic.Act(0,Press,Dt);
    TestTrue(TEXT("Front guard cancels Euro on press"),Traffic.A[0].MidDrive==EMidDrive::Contact &&
        Traffic.A[0].Lay>0 && Traffic.A[0].MoveClip=="OB_Finger_Roll");
    for (int Hz:{30,60,120})
    {
        const float Tick=1.f/Hz;
        auto Runner=Base;
        Runner.Data[0].Finish=90;
        Runner.Act(0,Press,Tick);
        TestTrue(TEXT("Long running entry"),Runner.A[0].MidDrive==EMidDrive::Running);
        const double HandoffM=V2::Distance(H.P,Base.Rim(0))-Runner.A[0].LeadM;
        auto Spent=Runner;
        Spent.A[0].Fuel=0;
        for (int N=0;N<3*Hz && Runner.Phase==EPlay::Carry;++N) Runner.Act(0,{},Tick);
        UE_LOG(LogTemp,Display,TEXT("MID_HANDOFF hz=%d dunk=%d range=%.4f cost=%.2f"),
            Hz,int(Runner.Phase==EPlay::Dunk),Runner.Distance,Runner.T.MaxTurbo-Runner.A[0].Fuel);
        TestTrue(TEXT("Runner pays once at legal takeoff"),Runner.Phase==EPlay::Dunk &&
            Runner.Distance<=Runner.T.DunkRadius && FMath::IsNearlyEqual(Runner.A[0].Fuel,Runner.T.MaxTurbo-Runner.T.DunkCost));
        TestTrue(TEXT("Launch at the swept handoff"),FMath::Abs(Runner.Distance-HandoffM)<.001);
        for (int N=0;N<3*Hz && Spent.Phase==EPlay::Carry;++N) Spent.Act(0,{},Tick);
        TestTrue(TEXT("Spent runner retains the rest of the layup"),Spent.Phase==EPlay::Shot && Spent.Scoop &&
            FMath::Abs(V2::Distance(Spent.A[0].P,Spent.Rim(0))-.6)<.01);
    }
    auto Long=Base;
    Long.Data[0].Finish=90;
    Long.A[0].P=Long.Rim(0)-V2(5.85,0);
    Long.Act(0,Press,Dt);
    TestTrue(TEXT("Approved long take keeps precedence"),Long.Phase==EPlay::Dunk && Long.DunkTrack() &&
        Long.DunkLimits.LongClips.Contains(Long.DunkTrack()->Clip));
    // Direct C uses the same additional translation for feet and ball.
    auto Direct=Base;
    Direct.A[0].P=Direct.Rim(0)-V2(5.85,0);
    Direct.A[0].Finish=EFinish::Power;
    const int CIndex=PowerDunks::TrackFor("Dunk_C",5.85);
    if (!TestTrue(TEXT("Direct C eligible"),CIndex>=0)) return false;
    Direct.Launch(0,false,CIndex);
    Direct.SetDunkEntry();
    const auto* Track=Direct.DunkTrack();
    if (!TestNotNull(TEXT("C track"),Track)) return false;
    const bool Rig=Direct.A[0].ForwardRig;
    for (double At:{Track->Takeoff*.5,Track->Takeoff})
    {
        const auto Shift=Direct.DunkEntryOffset(At);
        TestTrue(TEXT("C carries approach to lift"),FMath::IsNearlyEqual(
            Track->Root(Rig,At).Y+(Shift|Direct.DunkDir),5.*At,.001));
        const FVector Held=Track->Ball(Direct.DunkStart,Direct.DunkDir,Rig,At,Direct.Origin)+FVector(Shift,0);
        TestTrue(TEXT("C grip follows corrected root"),Held.Equals(
            Direct.Arc(Direct.Origin,Direct.Goal,float(At/Track->Contact),true,false,false),.001));
    }
    TestTrue(TEXT("C reaches original pair and rim"),
        Direct.DunkEntryOffset(Track->Impact).IsZero() && Direct.DunkEntryOffset(Track->Contact).IsZero());
    auto Sell=Base;
    Sell.Act(0,Press,Dt);
    Sell.Data[0].Handle=Sell.Data[0].Finish=Sell.Data[Mark].Steal=60;
    const float Even=Sell.BreakChance(0,Mark,false);
    Sell.Data[0].Finish=80;
    TestTrue(TEXT("Finish contributes to bite"),Sell.BreakChance(0,Mark,false)>Even);
    Sell.Data[0].Handle=40;
    TestTrue(TEXT("Handle contributes equally"),FMath::IsNearlyEqual(Sell.BreakChance(0,Mark,false),Even));
    Sell.Data[Mark].Steal=80;
    TestTrue(TEXT("Guard resists"),Sell.BreakChance(0,Mark,false)<Even);
    return true;
}
#endif
