#include "Match.h"
#include "DunkFlight.h"
#include "FrameMods.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRimFinishTest,"T3.HUD.RimFinish",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRimFinishTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    M.ConfigureQuickMatch();
    // Test releases and motor speed on completed gathers. Independent
    // Euro self-loss rolls are exercised in HandleRiskTests.
    M.T.HandleBands.Reset();
    M.Live=1;
    M.Gain(0);
    auto& H=M.A[0];
    H.Hold=.1f;
    H.Finish=EFinish::Jumper;
    TestTrue(TEXT("Jumper keeps meter"),H.ShotCue()==EShotCue::Jumper);
    for (auto Type:{EFinish::Power,EFinish::Auto})
    {
        H.Finish=Type;
        TestTrue(TEXT("No dunk meter"),H.ShotCue()==EShotCue::None);
    }
    H.Cancel();
    H.Finish=EFinish::Lay;
    H.Lay=.1f;
    TestTrue(TEXT("Layup uses moving meter"),H.ShotCue()==EShotCue::Layup);
    const auto& T=M.LayTiming;
    const float Peak=T.Peak*.5f;
    TestTrue(TEXT("Peak preserves baseline"),T.Chance(84,Peak,.5f,1)==84 && T.Chance(56,Peak,.5f,1)==56);
    TestTrue(TEXT("Early and late below average"),T.Chance(84,.01f,.5f,1)<T.Chance(84,-1,.5f,1) &&
        T.Chance(84,.5f,.5f,1)<T.Chance(84,-1,.5f,1) && T.Chance(84,-1,.5f,1)<84);
    // Check the live release and automatic end-of-clip path against the same contest.
    auto FinishShot=[&](float Fraction,bool Contest)
    {
        M.Gain(0);
        for (int I:M.Players()) M.A[I].P={-6.,double(I)};
        H.P=M.Rim(0)-V2(1.,0);
        H.Face=V2(1,0);
        if (Contest)
        {
            M.A[3].P=H.P+V2(.68,0);
            M.A[3].Face=-H.Face;
        }
        H.PressD=2;
        H.Finish=EFinish::Lay;
        // The long Euro leaves 194 ms after peak. A 620 ms finger roll
        // ends 136 ms past peak, still inside a wide-open Good window.
        M.StartLay(0,"OB_Euro_Step",false);
        H.TravelM=0;
        const float End=H.LaySpan;
        for (int N=0;N<240 && M.Phase==EPlay::Carry;++N)
            M.AdvanceLay(0,Fraction>=0 && H.LayElapsed+Dt>=Fraction*End,Dt);
        TestTrue(TEXT("Layup releases from the clip"),M.Phase==EPlay::Shot && M.Scoop);
        return M.ChancePct;
    };
    const float Best=FinishShot(T.Peak,false);
    const float AutoChance=FinishShot(-1,false);
    TestTrue(TEXT("Held X receives the average auto-release"),Best>AutoChance &&
        AutoChance>FinishShot(.1f,false) && AutoChance>FinishShot(1,false));
    TestTrue(TEXT("Defense still reduces a perfect layup"),Best>FinishShot(T.Peak,true));
    H.Lock=H.PoseTime=0;
    for (const FName ClipId:{FName("OB_Euro_Step"),FName("OB_Reverse"),FName("OB_Finger_Roll")})
    for (double Speed:{.3,2.74,4.56})
    {
        M.Gain(0);
        // Clear the prior contest before measuring unimpeded ground speed.
        for (int J:M.Players()) M.A[J].P={-6.,double(J)};
        H.Cancel();
        H.Finish=EFinish::Lay;
        H.P=M.Rim(0)-V2(2.12,0);
        H.RunIn=V2(Speed,0);
        M.StartLay(0,ClipId,false);
        int Ticks=0;
        while (H.Lay && M.Phase==EPlay::Carry && Ticks<90)
        {
            const V2 Start=H.P;
            const bool Ground=H.Lay+Dt*H.GroundRate<M.MoveTiming(ClipId).LaneOpenS;
            M.AdvanceLay(0,false,Dt);
            if (Ground && Speed>=2.7)
            {
                const double Kept=V2::Distance(H.P,Start)/(Speed*Dt);
                TestTrue(FString::Printf(TEXT("%s at %.2f m/s tick %d kept %.3f"),
                    *ClipId.ToString(),Speed,Ticks,Kept),Kept>=.80 && Kept<=1.12);
            }
            ++Ticks;
        }
        TestTrue(TEXT("Real-time layup resolves in 0.60 to 0.90 seconds"),
            Ticks>=36 && Ticks<=54 && M.Phase==EPlay::Shot);
    }
    for (double Speed:{2.74,4.56})
    {
        M.Gain(0);
        for (int J:M.Players()) M.A[J].P={-6.,double(J)};
        H.P=M.Rim(0)-V2(2.,0);
        H.RunIn=V2(Speed,0);
        H.PressD=2;
        H.Finish=EFinish::Lay;
        M.StartLay(0,"OB_Euro_Step",false);
        const auto& Clip=M.MoveTiming(H.MoveClip);
        int Count=0;
        while (H.Lay && H.Lay+Dt*H.GroundRate<Clip.LaneOpenS && Count<120)
        {
            const V2 Prev=H.P;
            M.AdvanceLay(0,false,Dt);
            const double Ratio=V2::Distance(Prev,H.P)/(Speed*Dt);
            TestTrue(TEXT("Euro plants retain speed without an acceleration spike"),Ratio>=.8 && Ratio<=1.12);
            ++Count;
        }
        TestTrue(TEXT("Euro reaches takeoff"),Count>2 && Count<120 && H.Lay>0);
    }
    // The press spends one stride. A tap cannot carry on sliding after release.
    for (bool Tap:{false,true})
    {
        FMatch Trial=M;
        Trial.Gain(0);
        Trial.Selected=0;
        Trial.Live=2;
        Trial.LocalTeams=Trial.Basics=false;
        for (int J:Trial.Players()) Trial.A[J].P=Trial.Rim(1)+V2(1,J-3);
        auto& Shooter=Trial.A[0];
        Shooter.Cancel();
        Shooter.Face=V2(1,0);
        Shooter.Velocity=Shooter.Face*6.;
        const V2 Start=Trial.Rim(0)-V2(8.,0);
        Shooter.P=Shooter.Prev=Trial.Ball=Start;
        FCommands C;
        C.Move=Shooter.Face;
        C.Shoot=C.ShootHeld=true;
        Trial.Act(0,C,Dt);
        const V2 Edge=Shooter.P;
        TestTrue(TEXT("Forward jumper brakes on the press"),Shooter.Hold && Shooter.Velocity.X>0 && Shooter.Velocity.X<6);
        C.Shoot=false;
        C.ShootHeld=!Tap;
        C.Release=Tap;
        for (int K=1;K<10;++K)
        {
            Trial.Act(0,C,Dt);
            C.Release=false;
        }
        TestTrue(TEXT("One braking step or immediate pump stop"),Shooter.Velocity.IsNearlyZero() &&
            (Tap ? !Shooter.Hold && V2::Distance(Edge,Shooter.P)<.001 :
            Shooter.Hold && FMath::Abs(V2::Distance(Start,Shooter.P)-.45)<.001));
    }
    // Keep room to fly on short sprints without changing the release clock.
    {
        FMatch Trial=M;
        Trial.Phase=EPlay::Dunk;
        Trial.Ultimate=Trial.OopFinish=false;
        Trial.DunkIndex=-1;
        Trial.Duration=.9f;
        for (float Range:{1.87f,2.34f})
        for (float Speed:{0.f,3.5f,6.57f})
        {
            Trial.Distance=Range;
            Trial.Origin=Trial.Rim(0)-V2(Range,0);
            Trial.DunkRunRate=FMath::Max(1.f,Speed*Trial.Duration/Range);
            const auto Path=DunkFlight::Path(Trial);
            const double Expected=Speed<=3.5 ? .9*6/26 : Range>2 ? .099 : .44*Range/Speed;
            TestTrue(TEXT("Running plant leaves space before the rim"),
                FMath::Abs(Path.Takeoff-Expected)<.001 && Path.Distance>=Range*.559);
            TestTrue(TEXT("Keep strike and one airborne crest"),
                Path.Contact==Trial.Duration && Path.Lift(Path.Takeoff)==0 &&
                Path.Lift(Path.Takeoff+.05)>0 && Trial.DunkProgress(1)==1);
        }
    }
    // Same ordinary Power cut from a short sprint and a slower drive.
    {
        FMatch Trial=M;
        Trial.Phase=EPlay::Dunk;
        Trial.Owner=Trial.Team=0;
        Trial.Ultimate=Trial.Sky=Trial.OopFinish=false;
        Trial.Duration=.9f;
        Trial.Distance=2.513f;
        Trial.Origin=Trial.Rim(0)-V2(Trial.Distance,0);
        Trial.DunkIndex=7; // Power_Drop_Step
        for (float Speed:{0.f,4.96f,6.53f})
        {
            Trial.DunkRunRate=FMath::Max(1.f,Speed*Trial.Duration/Trial.Distance);
            const auto Path=DunkFlight::Path(Trial);
            const double Plant=Speed>6 ? .55*Trial.Distance/Speed : .9*13/37;
            TestTrue(TEXT("Power plant changes only on a compressed run"),
                FMath::Abs(Path.Takeoff-Plant)<.001 && Path.Distance>1);
            TestTrue(TEXT("Power marker and strike survive the change"),
                FMath::Abs(Path.Marker-.9*23/37)<.001 && Path.Contact==Trial.Duration &&
                Path.Lift(Path.Takeoff)==0 && Path.Lift(Path.Takeoff+.05)>0);
            TestTrue(TEXT("Committed stride before easing into the reach"),
                FMath::Abs(Trial.DunkProgress(.1f)-.1f*Trial.DunkRunRate)<.001 &&
                Trial.DunkProgress(1)==1);
        }
        Trial.Ultimate=true;
        TestTrue(TEXT("Power clock stays authored on an Ultimate"),
            DunkFlight::PowerBeat(Trial,.25f,.35f)==.25f);
    }
    // Measure the first published tell, including the transition out of a
    // running dribble. A close defender gets the original poke interval.
    for (bool Guarded:{false,true})
    {
        FMatch Trial=M;
        Trial.Phase=EPlay::Tell;
        Trial.Owner=Trial.Caller=0;
        Trial.ManualUltimate=false;
        Trial.Data[0].UltimatePrimary="VerticalMonsterDunk";
        Trial.Goal=Trial.Rim(0);
        for (int J:Trial.Opponents(0)) Trial.A[J].P=V2(0,6);
        auto& Runner=Trial.A[0];
        Runner.Cancel();
        Runner.FinishClip=NAME_None;
        Runner.P=Trial.Origin=Trial.Goal-V2(2.8,0);
        if (Guarded) Trial.A[3].P=Runner.P+V2(.9,0);
        for (float Speed:{0.f,4.3f,6.6f})
        {
            Trial.Duration=.75f;
            Trial.DunkRunDuration=Speed>0 ? .5f : 0.f;
            Trial.DunkRunAge=Trial.DunkRunDuration;
            Runner.Velocity=V2(Speed,0);
            Trial.SetRunningTell();
            TestTrue(TEXT("Carry the final step or brace at contact"),
                FMath::Abs(Runner.Velocity.X-(Guarded?0.f:Speed))<.001);
            if (!Speed) TestEqual(TEXT("Stationary tell"),Trial.Duration,.75f);
            if (Speed>6)
                TestTrue(TEXT("Sprint tell duration"),FMath::Abs(Trial.Duration-(Guarded?.57f:.24f))<.001);
        }
        for (bool Fake:{false,true})
        {
            Trial.Data[0].UltimatePrimary=Fake ? TEXT("ShootingStar") : TEXT("Tornado");
            const float Windup=Fake ? .40f : .23f;
            Trial.Duration=Windup;
            Runner.Velocity=V2(6.6,0);
            Trial.SetRunningTell();
            TestEqual(TEXT("Keep the signature preparation"),Trial.Duration,Windup);
        }
    }
    // A layup can convert to a dunk partway through a tick. Count the
    // distance before and after that switch against the same stride.
    for (int Hz:{30,60,120})
    {
        FMatch Trial=M;
        Trial.Gain(0);
        Trial.Selected=0;
        Trial.Live=2;
        Trial.LocalTeams=Trial.Basics=false;
        Trial.Data[0].Finish=90;
        for (int J:Trial.Players()) Trial.A[J].P=Trial.Rim(1)+V2(1,J-3);
        auto& Runner=Trial.A[0];
        Runner.Cancel();
        Runner.Fuel=Trial.T.MaxTurbo;
        Runner.Face=V2(1,0);
        const double Speed=Trial.Speed(0,true);
        Runner.Velocity=Runner.Face*Speed;
        Runner.P=Runner.Prev=Trial.Ball=Trial.Rim(0)-V2(5.3,0);
        FCommands Press;
        Press.Move=Runner.Face;
        Press.Shoot=Press.Turbo=true;
        const float Tick=1.f/Hz;
        Trial.Act(0,Press,Tick);
        V2 Before=Runner.P;
        for (int N=0;N<Hz && Trial.Phase==EPlay::Carry;++N)
        {
            Before=Runner.P;
            Trial.Act(0,Press,Tick);
        }
        TestTrue(TEXT("Running gather converts to a dunk"),Trial.Phase==EPlay::Dunk);
        Trial.Travel(Tick);
        TestTrue(TEXT("No second stride on the conversion frame"),
            FMath::Abs(V2::Distance(Before,Runner.P)/Tick-Speed)<.05);
    }
    // Replay the linear fallback from GatherProof 154/164 past the original
    // Tomahawk takeoff. Entering EPlay::Dunk is not the end of the gather.
    for (const double Speed:{3.5,5.48})
    {
        M.Gain(0);
        H.Cancel();
        H.Finish=EFinish::Auto;
        H.P=M.Rim(0)-V2(2.153,0);
        H.Velocity=V2(Speed,0);
        M.Launch(0,false,0);
        TestNull(TEXT("Tomahawk fallback"),M.DunkTrack());
        for (int Frame=0;Frame<13;++Frame)
        {
            const V2 Before=H.P;
            M.Travel(Dt);
            TestTrue(TEXT("Run through Tomahawk lift"),(H.P.X-Before.X)>=Speed*Dt*.8);
            TestTrue(TEXT("Ball follows dunker"),V2::Distance(H.P,M.Ball)<.001);
        }
        float Previous=0;
        for (int K=1;K<=60;++K)
        {
            const float U=M.DunkProgress(K/60.f);
            TestTrue(TEXT("No reversal or overshoot"),U>=Previous && U<=1);
            Previous=U;
        }
        TestEqual(TEXT("Unchanged contact time"),Previous,1.f);
    }
    const auto Dunker=M.Data[0];
    for (bool Turbo:{false,true})
    for (V2 Dir:{V2(1,0),V2(.8,.6),V2(0,1)})
    for (bool Lay:{false,true})
    {
        M.Gain(0);
        for (int J:M.Players()) M.A[J].P={-5.,double(J)};
        H.Cancel();
        H.Lock=H.PoseTime=0;
        H.P=M.Rim(0)-Dir*1.95;
        H.Face=Dir;
        if (Lay) M.A[3].P=M.Rim(0)+V2(-Dir.Y,Dir.X)*.84;
        // Use the low-Finish guard for the layup motor. An exhausted
        // Highflyer can now rise directly through this coverage.
        M.Data[0]=Lay ? M.Data[1] : Dunker;
        H.ForwardRig=Lay ? M.A[1].ForwardRig : IsForwardHero(Dunker.Id);
        H.Fuel=Lay ? 0 : 100;
        const double Speed=Turbo ? 5. : 3.5;
        H.Velocity=Dir*Speed;
        FCommands C;
        C.Move=Dir; C.Turbo=Turbo; C.Shoot=true;
        double Min=1;
        int Frames=0;
        do
        {
            const V2 Last=H.P;
            M.Act(0,C,Dt);
            C.Shoot=false;
            TestTrue(TEXT("Never charges jumper"),H.ShotCue()!=EShotCue::Jumper);
            if (M.Phase==EPlay::Dunk || (H.Lay && H.Lay>=M.MoveTiming(H.MoveClip).LaneOpenS)) break;
            Min=FMath::Min(Min,V2::Distance(H.P,Last)/(Speed*Dt));
        } while (++Frames<90);
        TestTrue(FString::Printf(TEXT("Drive turbo=%d lay=%d axis=%.1f min=%.3f"),Turbo,Lay,Dir.X,Min),
            Frames<90 && Min>=.80 && (Lay ? H.Lay>0 : M.Phase==EPlay::Dunk));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrafficGatherTest,"T3.HUD.TrafficGather",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrafficGatherTest::RunTest(const FString&)
{
    // Critic lay3 at the X edge. Hold X beyond the release, with help
    // shading the lane. Contact may change travel but never the clock.
    constexpr float Dt=1.f/60;
    FMatch M;
    M.Start(0,73,nullptr,180,false,FString(),3);
    M.ConfigureQuickMatch();
    M.Data[0]=M.Data[1]; // Mina remains a layup finisher in traffic.
    M.A[0].ForwardRig=M.A[1].ForwardRig;
    M.T.HandleBands.Reset(); // Time a completed gather, independent of self-loss.
    M.Live=1;
    M.Gain(0);
    for (int I:M.Players()) M.A[I].P={-6.,double(I)};
    auto& H=M.A[0];
    const V2 Start=M.Rim(0)-V2(3.1,0);
    H.P=Start;
    H.Face=V2(1,0);
    H.Velocity=V2(.3,0);
    auto& Help=M.A[M.First(1)];
    Help.P=Start+V2(.8,.4);
    Help.Face=-H.Face;
    FCommands C;
    C.Shoot=C.Turbo=true;
    C.Move=V2(.63,0);
    M.Act(0,C,Dt);
    if (!TestTrue(TEXT("X starts one step immediately"),H.LayTake=="Layup_R" &&
        H.Lay>0 && H.Hold==0 && H.ShotCue()==EShotCue::Layup)) return false;
    const float Span=H.LaySpan;
    C.Shoot=false;
    int Tick=1;
    while (M.Phase==EPlay::Carry && Tick<60)
    {
        TestTrue(TEXT("Meter tracks moving gather"),
            FMath::IsNearlyEqual(H.LayElapsed,Tick*Dt,.0001f) && H.ShotCue()==EShotCue::Layup);
        M.Act(0,C,Dt);
        ++Tick;
    }
    const float Seconds=Tick*Dt;
    const double Travel=V2::Distance(Start,H.P);
    UE_LOG(LogTemp,Display,TEXT("TRAFFIC_GATHER lay3 X-to-release=%.3fs displacement=%.3fm span=%.3fs"),
        Seconds,Travel,Span);
    TestTrue(TEXT("Contact does not stretch release"),M.Phase==EPlay::Shot && M.Scoop &&
        Seconds>=.60f && Seconds<=.9001f && Seconds>=Span-.0001f && Seconds<Span+Dt+.0001f);
    TestTrue(TEXT("Carries forward"),H.P.X>Start.X);
    return true;
}
#endif
