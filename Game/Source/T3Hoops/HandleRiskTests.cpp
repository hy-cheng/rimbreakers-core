#include "Match.h"
#include "SpinRig.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "OffenseView.h"
#include "Animation/AnimSequence.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHandleRiskTest,"T3.Rules.HandleRisk",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHandleRiskTest::RunTest(const FString&)
{
    // 3v3 (r13): 0-2 are the handler's team, 3-5 the opponents.
    FMatch M;
    M.Start(-1,119,nullptr,0,false,FString(),3);
    M.Gain(0);
    auto Check=[&](int Rating,float Expected)
    {
        M.Data[0].Handle=Rating;
        TestTrue(FString::FromInt(Rating),FMath::IsNearlyEqual(M.HandleLossPct(0),Expected,.0001f));
    };
    // A smooth curve through 30=24%, 50=14%, 65=7%, 80=3%, 99=1% (rating audit, 19 Dec): no step at 49-50.
    Check(30,24); Check(50,14); Check(65,7); Check(80,3); Check(99,1); Check(29,24.5f);
    float Last=101;
    for (int Rating=20;Rating<=100;++Rating)
    {
        M.Data[0].Handle=Rating;
        const float Pct=M.HandleLossPct(0);
        TestTrue(FString::Printf(TEXT("Smooth and falling at %d (%.3f after %.3f)"),Rating,Pct,Last),Pct<Last && (Rating==20 || Last-Pct<=.6f));
        Last=Pct;
    }
    for (auto& Band : M.T.HandleBands) Band.StartPct=Band.EndPct=100;
    for (bool Forward : {false,true})
    for (auto Name : {"OB_Quick_L","OB_Quick_R","OB_Hesitation_L","OB_Hesitation_R_Repeat","OB_Euro_Step","OB_Spin_R"})
    {
        FMatch Trial=M;
        auto& P=Trial.A[0];
        P.P={0,0}; P.Face={1,0}; P.ForwardRig=Forward;
        P.MoveClip=Name;
        const auto& D=Trial.MoveTiming(P.MoveClip);
        if (!TestTrue(TEXT("Authored risk"),D.FumbleS>0 && D.FumbleDurationS>0)) return false;
        for (auto Rig : {TEXT("Guard"),TEXT("Forward")})
        {
            const FString Path=OffenseView::Sequence(Trial,FString(TEXT("/Game/Hoops/"))+Rig,D.FumbleClip)+"."+D.FumbleClip.ToString();
            TestNotNull(*Path,LoadObject<UAnimSequence>(nullptr,*Path));
        }
        TestFalse(TEXT("No early loss"),Trial.RollHandle(0,0,D.FumbleS-.001f));
        TestTrue(TEXT("Loss at marker"),Trial.RollHandle(0,D.FumbleS-.001f,D.FumbleS));
        TestTrue(TEXT("Loose with matching animation"),Trial.Phase==EPlay::Loose && P.Pose==D.FumbleClip && P.SelfLosses==1);
        const auto& Loss=P.LastFumble;
        TestTrue(TEXT("Fumble records actor, move and flight"),Loss.Actor==0 && Loss.Serial==1 &&
            Loss.Move==Name && Loss.Release.Equals(FVector(Trial.Ball,Trial.Z),.0001) &&
            Loss.Target.Equals(Trial.Goal) && Loss.ExitMps.Equals(Trial.Spill.Velocity,.0001));
        const auto Spawn=(Forward ? D.ForwardSpawn : D.FumbleSpawn)*
            (D.SpinExitM.IsNearlyZero() ? 1. : SpinRig::Scale(Trial.Data[0].Id));
        TestTrue(TEXT("Release from bind socket"),Trial.Ball.Equals(V2(Spawn.Y,Spawn.X),.0001) &&
            FMath::IsNearlyEqual(double(Trial.Z),FMath::Max(double(D.BallRadiusM),Spawn.Z),.0001));
        const V2 Authored(D.ExitMps.Y,D.ExitMps.X);
        const V2 Actual(Loss.ExitMps);
        TestTrue(TEXT("Capped signed branch exit velocity"),Actual.Size()<=4.201 &&
            Actual.Size()<=Authored.Size()+.0001 && Actual.GetSafeNormal().Equals(Authored.GetSafeNormal(),.0001) && FMath::IsNearlyEqual(double(Trial.LooseVelocityZ),D.ExitMps.Z,.0001));
        FMatch Free=Trial;
        for (auto& Player:Free.ActiveAthletes()) Player.Lock=10;
        Free.Travel(5.f);
        TestTrue(TEXT("Unclaimed fumble slows to rest in court"),Free.Spill.Bounced &&
            Free.Spill.Velocity.IsNearlyZero() && Free.Phase==EPlay::Loose &&
            V2::Distance(Free.Ball,Trial.Origin)<=4.81 && Free.Ball==Free.Bound(Free.Ball));
        for (int Winner : {1,3})
        {
            FMatch Board=Trial;
            for (auto& Player : Board.A) Player.P={5,4};
            Board.A[Winner].P=Board.Goal;
            Board.Travel(Board.Duration);
            const auto& Saved=Board.A[0].LastFumble;
            TestTrue(TEXT("Recovery preserves the cause and actual pickup"),Saved.Serial==1 &&
                Saved.Actor==0 && Saved.Move==Name && Saved.RecoveredBy==Winner &&
                Saved.LastBall.Equals(Loss.Target,.001) && Board.A[Winner].LastFumble.Serial==0);
            TestTrue(TEXT("Either team can recover"),Board.Phase==EPlay::Carry && Board.Owner==Winner);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCurtainCallTest,"T3.Rules.CurtainCall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCurtainCallTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    M.Live=5;
    M.Data[0].Id="ji_yeon_park";
    M.Data[0].Handle=90;
    auto& P=M.A[0];
    P.P={0,0}; P.Face={1,0}; P.Shield=0;
    M.A[2].P={1,0}; M.A[2].Face={-1,0};
    FCommands C;
    C.Flick={0,1};
    for (auto Name : {"OB_Quick_R","OB_Hesitation_L","OB_Euro_Step","OB_Spin_R"})
    {
        P.Cancel();
        P.MoveClip=Name;
        const auto& D=M.MoveTiming(P.MoveClip);
        auto& Age=OffenseView::Lay(P.MoveClip) ? P.Lay : P.CrossAge;
        Age=D.ChainCancelStartS-.001f;
        TestFalse(TEXT("Before"),M.CanChain(0));
        Age=D.ChainCancelStartS;
        TestTrue(TEXT("Window opens"),M.CanChain(0));
        Age=D.ChainCancelEndS+.001f;
        TestFalse(TEXT("After"),M.CanChain(0));
        Age=D.ChainCancelEndS;
        TestTrue(TEXT("Inclusive end"),M.CanChain(0));
    }
    M.Passives=false;
    TestFalse(TEXT("Requires passive"),M.CanChain(0));
    M.Passives=true;
    P.LastCross=M.Live;
    M.Act(0,C,1.f/60);
    TestTrue(TEXT("Second move begins a chain"),P.CurtainChain && P.CurtainChains==1);
    // Spin now has a planted link to Quick. Finish the transition before
    // seeking the destination's exposure and testing its next cancel.
    if (!P.Link.Clip.IsNone())
        M.Act(0,{},M.T.HandleBranches.FindChecked(P.Link.Clip).DurationS-P.Link.Age);
    TestTrue(TEXT("Chain reached destination"),P.Link.Clip.IsNone() && P.CurtainChain);
    const auto& D=M.MoveTiming(P.MoveClip);
    P.CrossAge=D.RepeatExposureSStart;
    P.CurtainChain=false;
    TestTrue(TEXT("Identical unprotected move reachable"),M.CanPoke(2,P.P));
    P.CurtainChain=true;
    TestTrue(TEXT("No exposure or rush"),!M.Wide(0) && !M.Window(0) && !M.CanPoke(2,P.P,0,true));
    P.Fuel=10;
    M.A[2].Victim=0;
    M.Steal(2);
    TestTrue(TEXT("Whiff without refund"),M.Owner==0 && M.A[2].Whiff>0 && P.Fuel==10);
    TestEqual(TEXT("Unchanged risk"),M.HandleLossPct(0),2.f);
    FMatch Interrupted=M;
    Interrupted.Data[0].Handle=30;
    for (auto& Band : Interrupted.T.HandleBands) Band.StartPct=Band.EndPct=100;
    TestTrue(TEXT("Chain can fumble"),Interrupted.RollHandle(0,0,D.FumbleS) &&
        !Interrupted.A[0].CurtainChain && Interrupted.Phase==EPlay::Loose);
    P.CrossAge=D.ChainCancelStartS;
    FMatch Passing=M;
    FCommands Pass;
    Pass.Pass=true;
    Passing.Act(0,Pass,1.f/60);
    TestFalse(TEXT("Passing ends chain"),Passing.A[0].CurtainChain);
    M.Act(0,C,1.f/60);
    TestTrue(TEXT("One chain across links"),P.CurtainChain && P.CurtainChains==1);
    TestTrue(TEXT("Cancel buffers before the final plant"),P.Link.Queued);
    for (int K=0;K<30 && (P.Link.Queued || !P.Link.Clip.IsNone());++K) M.Act(0,{},1.f/60);
    P.CrossAge=M.MoveTiming(P.MoveClip).ChainCancelEndS;
    M.Act(0,{},1.f/60);
    TestFalse(TEXT("Missed cancel ends immunity"),P.CurtainChain);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlantedLinksTest,"T3.Rules.PlantedLinks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlantedLinksTest::RunTest(const FString&)
{
    const FName Lineup[]={"ji_yeon_park","val_kovacs","amara_okafor","freya_lindqvist"};
    FMatch M;
    M.Start(0,119,Lineup);
    M.Gain(0);
    M.Live=5;
    for (auto& Band : M.T.HandleBands) Band.StartPct=Band.EndPct=0;
    auto& P=M.A[0];
    P.P=M.Rim(0)-V2(2,0);
    P.Face={1,0};
    M.A[2].P=P.P+V2(1.3,0);
    M.A[3].P={0,4};
    M.StartCross(0,{},false,false,1);
    TestTrue(TEXT("Clockwise selects Spin"),P.MoveClip.ToString().StartsWith(TEXT("OB_Spin_")));
    int Links=0,Lost=0;
    for (const auto& Pair : M.T.HandleBranches)
    {
        const auto& Branch=Pair.Value;
        for (auto Rig : {TEXT("Guard"),TEXT("Forward")})
        {
            const FString Path=OffenseView::Sequence(M,FString(TEXT("/Game/Hoops/"))+Rig,Pair.Key)+"."+Pair.Key.ToString();
            auto* Asset=LoadObject<UAnimSequence>(nullptr,*Path);
            if (!TestNotNull(*Path,Asset)) return false;
            TestTrue(*Path,FMath::IsNearlyEqual(Asset->GetPlayLength()*M.T.HandleMoveTimeScale,Branch.DurationS,.0001f));
        }
        if (Branch.Destination.IsNone())
        {
            ++Lost;
            TestTrue(TEXT("Lost-handle recovery"),FMath::IsNearlyEqual(Branch.DurationS,.7f*M.T.HandleMoveTimeScale));
            continue;
        }
        ++Links;
        FMatch Trial=M;
        // Links into reactive takes come from the AI's flick path. A human RS flick is always the
        // crossover (T3.Rules.StickDribble).
        Trial.Selected=1;
        auto& H=Trial.A[0];
        H.Cancel();
        H.MoveClip=Branch.Source;
        const auto& From=Trial.MoveTiming(H.MoveClip);
        H.Left=H.MoveClip.ToString().EndsWith(TEXT("_L"));
        H.TravelM=0;
        const bool Lay=OffenseView::Lay(H.MoveClip);
        (Lay ? H.Lay : H.CrossAge)=From.ChainCancelStartS;
        const FString Dest=Branch.Destination.ToString();
        FCommands Input;
        if (OffenseView::Lay(Branch.Destination)) Input.Shoot=true;
        else if (Dest.Contains(TEXT("Spin"))) Input.Spin=Dest.EndsWith(TEXT("_L")) ? 1 : -1;
        else Input.Flick=Dest.Contains(TEXT("Hesitation")) ? V2(-1,0) : V2(0,1);
        const float Half=(From.ChainCancelEndS-From.ChainCancelStartS)*.5f;
        Trial.Act(0,Input,Half);
        TestTrue(TEXT("Source stays active while buffered"),H.MoveClip==Branch.Source && H.Link.Queued);
        Trial.Act(0,{},Half);
        TestEqual(*Dest,H.Link.Clip,Pair.Key);
        TestTrue(TEXT("No second cancel in link"),!Trial.CanChain(0));
        const V2 Origin=H.P;
        Trial.Act(0,{},Branch.DurationS);
        TestTrue(TEXT("Authored resume"),H.Link.Clip.IsNone() &&
            FMath::IsNearlyEqual(H.Lay ? H.Lay : H.CrossAge,Branch.ResumeS,.0001f));
        const V2 Shift=Branch.Sample(false,Branch.DurationS)*SpinRig::Scale(Trial,0,Branch);
        TestTrue(TEXT("Single root contribution"),(H.P-Origin).Equals(V2(Shift.Y,Shift.X),.001));
        if (Branch.ResumeS>=Trial.MoveTiming(H.MoveClip).ChainCancelStartS)
            TestFalse(TEXT("Already open window consumed"),Trial.CanChain(0));
    }
    TestTrue(TEXT("Both hands and all branch pairs"),Links>=12 && Lost>=5);
    return true;
}
#endif
