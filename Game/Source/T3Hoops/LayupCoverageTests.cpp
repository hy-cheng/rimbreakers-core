#include "OffenseView.h"
#include "HangProof.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLayCoverageTest,"T3.Stride.LayupCoverage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLayCoverageTest::RunTest(const FString&)
{
    TestEqual(TEXT("Euro leaves support after 44..51"),OffenseView::LayLaunchFrame("OB_Euro_Step"),52);
    TestEqual(TEXT("Euro retains release"),OffenseView::LayReleaseFrame("OB_Euro_Step"),60);
    TestEqual(TEXT("D03 retains its own launch"),OffenseView::LayLaunchFrame("OB_Rim_D03"),24);
    for (int Tick=0; Tick<=12; ++Tick)
    {
        const float Frame=OffenseView::TomahawkFrame(Tick/60.f);
        TestEqual(TEXT("D10 left step"),OffenseView::TomahawkSupport(Frame,true),Tick<7);
        TestEqual(TEXT("D10 right step"),OffenseView::TomahawkSupport(Frame,false),Tick>=7 && Tick<12);
    }
    // Exercise the same release and cancellation as a stationary open scoop.
    {
        FMatch Trial;
        Trial.Start(0,73,nullptr,180,false,FString(),3);
        Trial.ConfigureQuickMatch();
        Trial.Live=5;
        Trial.Gain(0);
        auto& Shooter=Trial.A[0];
        Shooter.P=Trial.Rim(0)-V2(2,0);
        for (int J:Trial.Opponents(0)) Trial.A[J].P=Shooter.P-V2(4,J);
        Shooter.PressD=2;
        Shooter.Finish=EFinish::Lay;
        Shooter.Hold=Trial.T.ReadTime;
        Trial.HandleShot(0,FCommands{},1.f/60);
        TestEqual(TEXT("Stationary host"),Shooter.LayTake,FName("OB_Rim_D06"));
        Shooter.Lay=Trial.MoveTiming(Shooter.MoveClip).LayTime;
        const float Peak=Trial.Height(0);
        Trial.Shoot();
        TestTrue(TEXT("Scoop keeps release height"),Peak>.6f && FMath::IsNearlyEqual(Trial.Height(0),Peak));
        const float Follow=Shooter.PoseTime;
        const float Land=FHooper::LayLandingS(Follow);
        float Previous=Peak;
        for (int Frame=1; Frame<=20; ++Frame)
        {
            Shooter.PoseTime=Follow-Land*Frame/20.f;
            const float Lift=Trial.Height(0);
            TestTrue(TEXT("Continuous scoop descent"),Lift>=0 && Lift<=Previous && Previous-Lift<.06f);
            Previous=Lift;
        }
        TestTrue(TEXT("Scoop touches down"),FMath::IsNearlyZero(Previous));
        Shooter.Cancel();
        TestTrue(TEXT("Release lift clears on interruption"),Shooter.LayReleaseLift==0 && Shooter.LayFollowSpan==0);
    }
    // The outgoing shape remains available for the shot camera after
    // Cancel clears FloatShot. It must not affect the next ball handler.
    for (bool PriorFloater : {false,true})
    {
        FMatch Trial;
        Trial.Start(0,119,nullptr,180,false,FString(),3);
        Trial.ConfigureQuickMatch();
        Trial.Live=5;
        Trial.Gain(1);
        auto& Shooter=Trial.A[1];
        Shooter.P=Trial.Rim(0)-V2(2,0);
        Shooter.PressD=2;
        Shooter.Finish=EFinish::Jumper;
        Shooter.Hold=.2f;
        Shooter.FloatShot=PriorFloater;
        if (PriorFloater)
            TestEqual(TEXT("Live floater override"),OffenseView::LayClip(Trial,1),FName("OB_Floater"));
        Trial.Shoot();
        TestTrue(TEXT("Flight shape survives release"),Trial.Phase==EPlay::Shot && Trial.Floater==PriorFloater);
        if (PriorFloater)
            TestEqual(TEXT("Floater follow-through"),OffenseView::LayClip(Trial,1),FName("OB_Floater"));
        Trial.Gain(0);
        Trial.Passives=true;
        Trial.Data[0].Id="ji_yeon_park";
        auto& H=Trial.A[0];
        H.P=Trial.Rim(0)-V2(2,0);
        for (int J:Trial.Opponents(0)) Trial.A[J].P=H.P-V2(4,J);
        H.PressD=2;
        H.Finish=EFinish::Lay;
        H.Hold=Trial.T.ReadTime;
        Trial.HandleShot(0,FCommands{},1.f/60);
        TestTrue(TEXT("Next open gather"),H.Lay>0 && H.MoveClip=="OB_Finger_Roll" && H.LayTake=="OB_Rim_D06");
        Trial.A[Trial.First(1)].P=H.P+V2(.65,.5);
        TestEqual(TEXT("Latched gather survives help"),OffenseView::Pick(Trial,0,"Layup_L",NAME_None),H.MoveClip);
        H.Cancel();
        H.Lock=0;
        H.MoveClip="OB_Quick_R";
        H.CrossAge=Trial.MoveTiming(H.MoveClip).ChainCancelStartS;
        FCommands Next;
        Next.Shoot=true;
        TestTrue(TEXT("Euro chain after flight"),Trial.TryChain(0,Next) && H.Link.Queued && H.Link.Euro);
    }
    TestTrue(TEXT("Hook starts at release"),FMath::IsNearlyEqual(OffenseView::HookFollow(.55f,.9f,.28f,.28f),.55f));
    TestTrue(TEXT("Hook finishes at end"),FMath::IsNearlyEqual(OffenseView::HookFollow(.55f,.9f,0,.28f),.9f));
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    M.ConfigureQuickMatch();
    M.Live=1;
    M.Gain(0);
    auto& P=M.A[0];
    for (FName Profile : {FName("OB_Finger_Roll"),FName("OB_Reverse"),FName("OB_Euro_Step")})
    {
        const auto& Timing=M.MoveTiming(Profile);
        TestTrue(*Profile.ToString(),Timing.LaneOpenS>0 && Timing.LaneOpenS<Timing.LayTime);
        AddInfo(FString::Printf(TEXT("%s launch %.4f peak %.4f release %.4f"),
            *Profile.ToString(),Timing.LaneOpenS,Timing.LayTime*M.LayTiming.Peak,Timing.LayTime));
        for (double Degrees : {80.,53.,27.,0.,-27.,-53.,-80.})
            for (double Speed : {.3,2.5,6.})
            {
                const double Rad=FMath::DegreesToRadians(Degrees);
                const V2 Dir(FMath::Cos(Rad),FMath::Sin(Rad));
                P.P=M.Rim(0)-Dir*2.;
                P.RunIn=Dir*Speed;
                M.StartLay(0,Profile,false);
                TestTrue(TEXT("Natural hand"),P.LayLeft==(Degrees>0));
                TestEqual(TEXT("Timing stays on the selected profile"),
                    OffenseView::Pick(M,0,"Layup_R",NAME_None),Profile);
                if (Speed<3.)
                    TestEqual(TEXT("Low-speed gather takes one step even in traffic"),P.LayTake,FName(Degrees>0?"Layup_L":"Layup_R"));
                else if (Profile=="OB_Euro_Step" && FMath::Abs(Degrees)==27)
                    TestTrue(TEXT("Lateral Euro"),P.LayTake=="OB_Rim_D03" || P.LayTake==Profile);
                else if (Profile!="OB_Finger_Roll")
                    TestEqual(TEXT("Special take"),P.LayTake,Profile);
                else
                    TestTrue(TEXT("Power take"),P.LayTake=="OB_Power_Lay" || P.LayTake==Profile);
            }
    }
    // Critic lay3, straight drive with help in front, at the X edge.
    P.Cancel();
    P.P=M.Rim(0)-V2(3.1,0);
    P.RunIn={.3,0};
    M.A[M.First(1)].P=P.P+V2(.8,.4);
    M.StartLay(0,OffenseView::LayClip(M,0),false);
    TestEqual(TEXT("lay3 keeps contested profile"),P.MoveClip,FName("OB_Euro_Step"));
    TestEqual(TEXT("lay3 uses one right step"),P.LayTake,FName("Layup_R"));
    TestEqual(TEXT("One-step launch"),OffenseView::LayLaunchFrame(P.LayTake),5);
    TestEqual(TEXT("Moving soft finish"),OffenseView::PreferredLayTake("OB_Floater",27.,2.7,.3f),FName("Layup_L"));
    TestEqual(TEXT("Jog boundary restores Euro"),OffenseView::PreferredLayTake("OB_Euro_Step",27.,2.,3.f),FName("OB_Rim_D03"));
    TestEqual(TEXT("Open wing"),OffenseView::PreferredLayTake("OB_Finger_Roll",53.,2.,4.f),FName("OB_Finger_Roll"));
    TestEqual(TEXT("High bank"),OffenseView::PreferredLayTake("OB_Finger_Roll",-53.,2.,4.56f),FName("OB_Rim_D07"));
    TestEqual(TEXT("Stopped"),OffenseView::PreferredLayTake("OB_Finger_Roll",0.,2.,0),FName("OB_Rim_D06"));
    for (float Span : {.22f,.65f})
    {
        const float Touch=FHooper::LayLandingS(Span);
        const auto ReleaseTail=OffenseView::D06Tail(Span,Span);
        const auto MidTail=OffenseView::D06Tail(Span,Span-.05f);
        const auto LateTail=OffenseView::D06Tail(Span,Span-Touch*.6f);
        const auto EndTail=OffenseView::D06Tail(Span,0);
        TestTrue(TEXT("D06 keeps release arms and finishes before settling"),
            ReleaseTail.ArmRecovery()==0 && MidTail.ArmRecovery()<MidTail.ReachWeight &&
            LateTail.ArmRecovery()>0 && LateTail.ArmRecovery()<1 && EndTail.ArmRecovery()==1);
        float PriorArm=0;
        for (int Tick=1; Tick<=60; ++Tick)
        {
            const float Arm=OffenseView::D06Tail(Span,Span*(1-Tick/60.f)).ArmRecovery();
            TestTrue(TEXT("D06 arm handoff never reverses or snaps"),Arm>=PriorArm && Arm-PriorArm<.06f);
            PriorArm=Arm;
        }
        TestTrue(TEXT("D06 releases unchanged"),ReleaseTail.HostS==.5f &&
            ReleaseTail.ReachWeight==0 && ReleaseTail.SettleWeight==0 && !ReleaseTail.Ground);
        TestTrue(TEXT("D06 advances at source speed into moving follow"),
            FMath::IsNearlyEqual(MidTail.HostS,.55f) && MidTail.ReachWeight>0 &&
            LateTail.ReachWeight==1 && LateTail.Reach>MidTail.Reach && !LateTail.Ground);
        TestTrue(TEXT("D06 completes landing"),EndTail.Ground && EndTail.SettleWeight==1 &&
            FMath::IsNearlyEqual(EndTail.Settle,1.f) && EndTail.HostS<=.60001f);
        if (Span>Touch)
        {
            const auto Landed=OffenseView::D06Tail(Span,Span-Touch-.001f);
            TestTrue(TEXT("D06 plants on lift clock and keeps settling"),
                Landed.Ground && Landed.SettleWeight==1 && Landed.Settle<EndTail.Settle);
        }
    }
    for (const TCHAR* Rig : {TEXT("Guard"),TEXT("Forward")})
    {
        const FString Asset=FString::Printf(TEXT("/Game/Hoops/Stride/%s/Absorb.Absorb"),Rig);
        const FString ReadyPath=FString::Printf(TEXT("/Game/Hoops/Stride/%s/Ready.Ready"),Rig);
        const auto* ReadyTake=LoadObject<UAnimSequence>(nullptr,*ReadyPath);
        const auto* LandingTake=LoadObject<UAnimSequence>(nullptr,*Asset);
        if (TestNotNull(*ReadyPath,ReadyTake) && LandingTake)
            TestTrue(TEXT("Arm and landing donors use the same bind"),
                ReadyTake->GetSkeleton()==LandingTake->GetSkeleton());
        if (TestNotNull(*Asset,LandingTake))
            TestTrue(TEXT("Landing donor has motion duration"),LandingTake->GetPlayLength()>.1f);
    }
    TestEqual(TEXT("Running floater"),OffenseView::PreferredLayTake("OB_Floater",0.,2.7,4.f),FName("OB_Rim_D04"));
    for (const TCHAR* Folder : {TEXT("/Game/Hoops/Guard"),TEXT("/Game/Hoops/Forward")})
        for (const TCHAR* Name : {TEXT("Layup_L"),TEXT("Layup_R"),TEXT("OB_Euro_Step"),
            TEXT("OB_Finger_Roll"),TEXT("OB_Reverse"),TEXT("OB_Power_Lay"),
            TEXT("OB_Rim_D03"),TEXT("OB_Rim_D04"),TEXT("OB_Rim_D06"),TEXT("OB_Rim_D07")})
        {
            const FString Path=OffenseView::Sequence(M,Folder,FName(Name))+TEXT(".")+Name;
            const auto* Take=LoadObject<UAnimSequence>(nullptr,*Path);
            if (TestNotNull(*Path,Take))
                TestTrue(TEXT("Follow-through after release"),Take->GetPlayLength()>OffenseView::LayReleaseFrame(FName(Name))/30.f);
        }
    {
        const FName Six[]={"mina_takahashi","camille_laurent","sina_taufa","val_kovacs","amara_okafor","ishani_menon"};
        FMatch Drill;
        Drill.Start(-1,HangProof::Seed,Six,90,false,FString(),3);
        Drill.Gain(0);
        Drill.Live=1.25;
        for (int J:Drill.Players())
        {
            Drill.A[J].P=V2(-6+J*2,5);
            Drill.A[J].Velocity={};
        }
        const V2 Drive=V2(1,0).GetRotated(-27.);
        Drill.A[0].P=Drill.Rim(0)-Drive*1.16;
        Drill.A[0].Face=Drive;
        HangProof::PlaceMark(Drill,Drive);
        Drill.StartLay(0,OffenseView::LayClip(Drill,0),false);
        TestTrue(TEXT("1554 weak-side Val triggers Mina Hang through the live read"),
            !Drill.A[0].ForwardRig && Drill.A[3].ForwardRig && !Drill.A[0].LayLeft &&
            Drill.A[0].LayContest==ContestedLayup::ETake::Hang);
    }
    return true;
}
#endif
