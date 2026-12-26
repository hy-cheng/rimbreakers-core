#include "Match.h"
#include "ShotOpenness.h"
#include "OffenseView.h"
#include "PowerDunks.h"
#include "PlayHighlights.h"
#include "CourtMarker.h"
#include "GoalRock.h"
#include "Animation/AnimSequence.h"
#include "CourtAudio.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Scouting.h"
#define HOOPS_TEST(N)                                                                                        \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(                                                                        \
        FHoops##N, "T3.Rules." #N, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
    bool FHoops##N::RunTest(const FString &Parameters)
HOOPS_TEST(PossessionSpeed)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    M.Live=1;
    constexpr float Dt=1.f/60;
    TestTrue(TEXT("Handle timing independent of running"),FMath::IsNearlyEqual(M.T.HandleMoveTimeScale,1.08f));
    const double Base=M.T.Speed+M.T.PaceScale*M.Data[0].Pace;
    M.Data[2].Pace=M.Data[0].Pace;
    TestTrue(TEXT("Dribble run"),FMath::IsNearlyEqual(M.Speed(0),Base*.72,.00001));
    TestTrue(TEXT("Off-ball run"),FMath::IsNearlyEqual(M.Speed(2),Base*.78,.00001));
    for (int I : {0,2})
    {
        const double Scale=M.RunScale(I);
        TestTrue(TEXT("Turbo retains its multiplier"),FMath::IsNearlyEqual(M.Speed(I,true),Base*Scale*M.T.Sprint,.00001));
        const auto Unscaled=[&] {
            auto Reference=M;
            Reference.OnBallSpeedScale=Reference.OffBallSpeedScale=1;
            return Reference;
        }();
        for (double Target : {0.,.5,1.3})
        {
            const V2 V(Base,0), Goal(Base*Target,0);
            TestTrue(TEXT("Acceleration, downshift and brake scale together"),
                M.Motor(I,V*Scale,Goal*Scale,Dt).Equals(Unscaled.Motor(I,V,Goal,Dt)*Scale,.00001));
        }
        auto Trial=M;
        for (int J=0;J<4;++J) Trial.A[J].P=V2(-4.,J-2.);
        auto& P=Trial.A[I];
        P.P={}; P.Velocity={}; P.Lock=0; P.Fuel=Trial.T.MaxTurbo;
        auto Forecast=P;
        const V2 Destination(7,0);
        FCommands Run;
        Run.Move={1,0};
        Run.Turbo=true;
        for (int K=0;K<20;++K)
        {
            HoopsAI::Project(Trial,I,Forecast,Dt,&Destination);
            Trial.Act(I,Run,Dt);
            TestTrue(TEXT("AI sprint projection matches live motion"),
                P.P.Equals(Forecast.P,.0001) && P.Velocity.Equals(Forecast.Velocity,.0001));
        }
        TestTrue(TEXT("Turbo still accelerating at one third second"),P.Velocity.Size()<M.Speed(I,true));
        const int SprintTicks=FMath::CeilToInt(Trial.PushTime(I,0.,Trial.Speed(I,true),true)/Dt);
        for (int K=20;K<SprintTicks+1;++K) Trial.Act(I,Run,Dt);
        TestTrue(TEXT("Live turbo reaches cap"),FMath::IsNearlyEqual(P.Velocity.Size(),M.Speed(I,true),.0001));
    }
    M.Phase=EPlay::Pass;
    TestTrue(TEXT("Passer runs free during flight"),FMath::IsNearlyEqual(M.Speed(0),M.Speed(2)));
    M.Gain(2);
    TestTrue(TEXT("Possession swaps the advantage"),M.Speed(0)>M.Speed(2));
    return true;
}
HOOPS_TEST(BurstResponse)
{
    FMatch M;
    const FName Lineup[]={"val_kovacs","mina_takahashi","dani_reyes",
                          "camille_laurent","amara_okafor","soraia_vance"};
    M.Start(-1,1,Lineup,300,true,FString(),3,0);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live=12;
    for (int J:M.Players()) M.A[J].P=V2(0,J);
    constexpr float Dt=1.f/60;
    for (int I:{0,1})
    {
        auto& P=M.A[I];
        P.Fuel=P.TurboLimit;
        const double Cap=M.Speed(I,true);
        for (bool Paid:{false,true})
        {
            M.FirstStepEnabled=Paid;
            P.LaunchAt=M.Live;
            const double Start=M.Live;
            const double Forecast=M.PushTime(I,0,Cap,true);
            const double Travel=M.PushDistance(I,0,Cap,true);
            V2 V{};
            double Distance=0;
            for (int Tick=1;Tick<=120 && V.X<Cap;++Tick)
            {
                V=M.Motor(I,V,V2(Cap,0),Dt,true);
                Distance+=V.X*Dt;
                M.Live+=Dt;
                if (Tick==15)
                    TestTrue(TEXT("Paid burst covers more ground in the first quarter second"),
                        Paid ? Distance>.08*Cap : Distance<.06*Cap);
            }
            TestTrue(TEXT("Launch respects the sprint cap"),FMath::Abs(V.X-Cap)<.0001);
            TestTrue(TEXT("Launch time matches forecast"),FMath::Abs(M.Live-Start-Forecast)<Dt+.0001);
            TestTrue(TEXT("Launch distance matches forecast through cap tick"),
                FMath::Abs(Distance-Travel-(M.Live-Start-Forecast)*Cap)<Cap*Dt);
        }
    }
    return true;
}
HOOPS_TEST(OrdinaryResponse)
{
    FMatch M;
    M.Start(-1,119);
    constexpr float Dt=1.f/60;
    M.Gain(0);
    M.Data[0].Pace=90;
    TestEqual(TEXT("Opening acceleration"),M.T.SharedReference.MovementAccelMps2,9.15f);
    TestEqual(TEXT("Sprint"),M.T.Sprint,1.2f);
    for (bool Turbo : {false,true})
    {
        V2 Velocity(0,0);
        const double Pace=M.Speed(0,Turbo);
        int Run=0,Stop=0;
        const double Target=.9*Pace;
        double DistanceM=0,BrakeM=0;
        TestTrue(TEXT("Push tapers with speed"),M.Acceleration(0,Turbo)>M.Acceleration(0,Turbo,Target));
        while (Run<150 && Velocity.X<Target)
        {
            Velocity=M.Motor(0,Velocity,V2(Pace,0),Dt,Turbo);
            ++Run;
            DistanceM+=Velocity.X*Dt;
            if (Run==1) TestTrue(TEXT("The first step responds to input"),Velocity.X>0.);
        }
        TestTrue(TEXT("Push prediction within one tick"),
            FMath::Abs(Run*Dt-M.PushTime(0,0.,Target,Turbo))<=Dt);
        TestTrue(TEXT("Push distance within one integrated step"),
            FMath::Abs(DistanceM-M.PushDistance(0,0.,Velocity.X,Turbo))<=Velocity.X*Dt);
        const double Speed=Velocity.X;
        while (Stop<150 && Velocity.X>0.)
        {
            Velocity=M.Motor(0,Velocity,V2::ZeroVector,Dt,Turbo);
            ++Stop;
            BrakeM+=Velocity.X*Dt;
        }
        TestTrue(TEXT("Brake to exact rest"),Velocity.X==0.);
        TestTrue(TEXT("Brake prediction within one tick"),FMath::Abs(Stop*Dt-M.StopTime(0,Speed))<=Dt);
        TestTrue(TEXT("Brake distance within one integrated step"),
            FMath::Abs(BrakeM-M.StopDistance(0,Speed))<=Speed*Dt);
    }
    FHooper P;
    TestEqual(TEXT("Ordinary jump duration"),M.AirTime(P),.50f);
    TestEqual(TEXT("Committed horizontal takeoff"),M.AirSpeed(P),2.5f);
    P.Air=.25f;
    TestEqual(TEXT("Apex at 250 ms"),M.AirHeight(P),M.T.JumpLift);
    P.Air=.125f;
    TestEqual(TEXT("Parabolic quarter arc"),M.AirHeight(P),.75f*M.T.JumpLift);
    P.Roof=true;
    TestEqual(TEXT("Skill retains original flight"),M.AirTime(P),.65f);
    return true;
}
HOOPS_TEST(BasketballFirst)
{
    for (int Size:{2,3})
    {
        FMatch M;
        M.Start(-1,119,nullptr,0,false,FString(),Size);
        M.Gain(0);
        TestTrue(TEXT("One three-minute game, 14/8 clocks"),
            M.Time==180 && M.Clock==14 && M.T.SecondChance==8);
        TestTrue(TEXT("Both formats use the same motor"),
            M.T.SharedReference.MovementAccelMps2==9.15f && M.T.Sprint==1.20f && M.MaxPace==100);
        TestTrue(TEXT("Profile flight times"),M.T.ShotTime==.92f && M.T.LayFlight==.58f && M.FloaterFlightS==.80f);
        M.Passives=false;
        M.Data[0].Range=M.Data[0].Finish=60;
        auto& H=M.A[0];
        H.P=M.Rim(0)-V2(5,0);
        H.Planted=true;
        auto Grade=[&](bool Contest){
            return M.Grade(0,H.P,EFinish::Jumper,M.ShotTarget(0),5,false,Contest).Pct;
        };
        const float Open=Grade(false);
        // Graded contest: a full team contest costs 22; an uncontested release with nobody within 3 m adds 5.
        const float Wide=ShotOpenness::Assumed(M,0,H.P,false).WideOpen ? ShotOpenness::WideOpenPct : 0.f;
        TestTrue(TEXT("Full contest costs 22"),FMath::IsNearlyEqual(Open-Grade(true),ShotOpenness::ContestPct+Wide,.001f));
        auto& Defender=M.A[M.First(1)];
        Defender.P=H.P+V2(.8,0);
        Defender.Stance=.2f;
        Defender.Face=V2(-1,0);
        TestTrue(TEXT("Containment is a 1.4 team contest"),M.IsContained(0) &&
            FMath::IsNearlyEqual(Open-Wide-Grade(true),ShotOpenness::ContestPct*ShotOpenness::ContainedTeam,.001f));
        M.Time=90.01f;
        M.Clock=7;
        M.LocalTeams=true;
        for (auto& P:M.ActiveAthletes()) P.Velocity={};
        M.Step(.02f,{});
        TestTrue(TEXT("Midgame has no period break"),M.Time<90 && M.Time>89 && M.Clock<7 && M.Clock>6 && M.Phase==EPlay::Carry);
    }
    return true;
}
HOOPS_TEST(ContinuousRegulation)
{
    FMatch M;
    M.Start(-1,119,nullptr,90,true);
    M.Harness=true;
    int Dead=0;
    for (int Tick=1; Tick<=5400; ++Tick)
    {
        if (M.Phase==EPlay::Inbound) ++Dead;
        M.Step(1.f/60,{});
        if (!FMath::IsNearlyEqual(M.Time,90.f-Tick/60.f,.0001f))
            return AddError(TEXT("Regulation drifted from tip-off")),false;
    }
    TestTrue(TEXT("Includes multiple dead ball seconds"),Dead>120);
    TestEqual(TEXT("Exactly 90 seconds"),M.Time,0.f);
    return true;
}
HOOPS_TEST(RimRock)
{
    FGoalRock R;
    const int Bends[]={14,21,25}, Cycles[]={5,6,8};
    for (int Mode=0;Mode<3;++Mode)
    {
        R.Slam(0,Mode>0,Mode==2);
        TestTrue(TEXT("Front lip drop"),FMath::IsNearlyEqual(R.Down(R.LoadS),double(Bends[Mode]),.001));
        TestTrue(TEXT("Hangs below neutral"),R.Down(.3)>.65*R.Bend);
        R.Release=Mode ? .35f : R.LoadS;
        TestTrue(TEXT("Snaps upward"),R.Down(R.Release+.5/R.Hz)<-.55*R.Bend);
        int Crossings=0;
        for (int I=1; I<=120; ++I)
            Crossings+=R.Down(R.Release+I/60.)*R.Down(R.Release+(I-1)/60.)<0;
        TestEqual(TEXT("Oscillation count"),Crossings,Cycles[Mode]*2);
        TestTrue(TEXT("Settles"),FMath::Abs(R.Down(2.4))<.001);
    }
    return true;
}
HOOPS_TEST(OffenseExposure)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    TestTrue(TEXT("Target range"),FMath::IsNearlyEqual(M.T.TargetRangeM,1.65f));
    for (auto Rig : {TEXT("Guard"),TEXT("Forward")})
        for (auto Move : {TEXT("Quick"),TEXT("Between"),TEXT("Behind"),TEXT("Hesitation"),TEXT("Spin"),TEXT("Step_Back")})
            for (auto Hand : {TEXT("L"),TEXT("R")})
                for (bool Repeat : {false,true})
                {
                    const FString Name=FString::Printf(TEXT("OB_%s_%s%s"),Move,Hand,Repeat?TEXT("_Repeat"):TEXT(""));
                    M.A[0].MoveClip=FName(*Name);
                    const auto& Clock=M.MoveTiming(M.A[0].MoveClip);
                    const FString Path=OffenseView::Sequence(M,FString(TEXT("/Game/Hoops/"))+Rig,M.A[0].MoveClip)+"."+Name;
                    const auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
                    if (!TestNotNull(*Path,Seq)) return false;
                    float Start=-1,End=-1,Resolve=-1,Pound=-1,Gather=-1;
                    bool Transfer=false;
                    for (const auto& N : Seq->Notifies)
                        if (const auto* Marker=Cast<UCourtMarker>(N.Notify))
                        {
                            if (Marker->Cue=="expose_start") Start=N.GetTime();
                            if (Marker->Cue=="expose_end") End=N.GetTime();
                            if (Marker->Cue=="resolve") Resolve=N.GetTime();
                            if (Marker->Cue=="hand_to_hand") Transfer=true;
                            if (Marker->Cue=="pound_bounce") Pound=N.GetTime();
                            if (Marker->Cue=="pound_catch") Gather=N.GetTime();
                        }
                    const float Scale=M.T.HandleMoveTimeScale;
                    for (float* Cue : {&Start,&End,&Resolve,&Pound,&Gather}) *Cue*=Scale;
                    if (!Clock.Root.IsEmpty())
                        TestEqual(*Path,Clock.bSwitchesHand,Transfer);
                    if (Clock.GatherS>0 || Gather>=0)
                        TestTrue(*Path,Clock.SetupBounceS>0 && Clock.SetupBounceS<Clock.GatherS &&
                            FMath::IsNearlyEqual(Pound,Clock.SetupBounceS,.0001f) &&
                            FMath::IsNearlyEqual(Gather,Clock.GatherS,.0001f));
                    M.A[0].Repeat=Repeat;
                    TestTrue(*Path,FMath::IsNearlyEqual(End-Start,(Repeat?.33f:.10f)*Scale,.0001f) &&
                        FMath::IsNearlyEqual(Resolve,Clock.BreakResolveS,.0001f) &&
                        FMath::IsNearlyEqual(Seq->GetPlayLength()*Scale,Clock.DurationS,.0001f) &&
                        FMath::IsNearlyEqual(Start,Repeat?Clock.RepeatExposureSStart:Clock.FirstExposureSStart,.0001f) &&
                        FMath::IsNearlyEqual(End,Repeat?Clock.RepeatExposureSEnd:Clock.FirstExposureSEnd,.0001f));
                    for (int Ms=1; Ms<=FMath::CeilToInt(Clock.DurationS*1000); ++Ms)
                    {
                        M.A[0].CrossAge=Ms*.001f;
                        const bool Visible=Ms*.001f>=Start-.0001f && Ms*.001f<=End+.0001f;
                        if (M.Window(0)!=Visible)
                        {
                            AddError(FString::Printf(TEXT("%s exposure mismatch at %d ms"),*Path,Ms));
                            return false;
                        }
                    }
                }
    return true;
}
HOOPS_TEST(PassFacing)
{
    constexpr float Dt=1.f/60;
    for (int I : {0,2})
    for (int Kind=0;Kind<4;++Kind)
    for (double Angle : {-90.,90.,155.,180.})
    {
        FMatch M;
        M.Start(-1,119);
        M.Gain(I);
        M.Live=2;
        M.Basics=true;
        for (int J=0;J<4;++J) M.Cpu[J]=false;
        auto& P=M.A[I];
        auto& Q=M.A[I^1];
        P.P={0,0};
        const V2 Start=M.Rim(I/2).GetSafeNormal();
        P.Face=Start;
        Q.P=Start.GetRotated(Angle)*4;
        M.A[I^2].P={4,3};
        M.A[I^3].P={-4,-3};
        M.Data[I].ReplacesMove=Kind==1 ? "Chest:Bounce" : "Chest:Pass";
        if (Kind==3)
        {
            P.Feed=true;
            M.BeginPass(I,Angle>0);
            TestTrue(TEXT("No-look stays immediate"),P.Face==Start && M.PoweredPass && !P.Throw.Left);
            continue;
        }
        FCommands C;
        C.Pass=true;
        C.PlainLob=C.Lob=Kind==2; // Explicit lob fixture, independent of the RT+A cut check.
        M.Act(I,C,Dt);
        TestTrue(TEXT("Body blends while holding ball"),P.Throw.Left>0 && M.Phase==EPlay::Carry &&
            !P.Face.Equals(Start) && FMath::Abs(P.Throw.Look)>0);
        TestEqual(TEXT("Partial pivot on large turns"),P.Throw.Wrap,FMath::Abs(Angle)>M.PassFacing.WrapDeg);
        int Frames=1;
        while (M.Phase==EPlay::Carry && Frames<8)
        {
            Q.P+=V2(.01,0);
            M.Step(Dt,{});
            ++Frames;
        }
        const V2 To=(Q.P-P.P).GetSafeNormal();
        TestTrue(TEXT("Receiver in release cone"),(P.Face|To)>=FMath::Cos(FMath::DegreesToRadians(double(M.PassFacing.ToleranceDeg))));
        TestTrue(TEXT("Release within 100 ms"),M.Phase==EPlay::Pass && Frames*Dt<=.1001f && !P.Throw.Left);
        TestTrue(TEXT("Preserve intent"),M.LobFlight==(Kind==2) && M.BounceFlight==(Kind==1));
        const V2 Heading=P.Face;
        M.Step(Dt,{});
        TestTrue(TEXT("Follow-through holds the throw line"),P.Face.Equals(Heading,.0001));
        P.PoseTime=0;
        M.Step(Dt,{});
        TestFalse(TEXT("Normal turn resumes"),P.Face.Equals(Heading,.0001));
    }
    return true;
}
HOOPS_TEST(HandleHand)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    M.Live=5;
    for (bool Hesitate : {false,true})
    for (bool EntryLeft : {false,true})
    for (bool Repeat : {false,true})
    {
        auto Trial=M;
        auto& P=Trial.A[0];
        P.P=V2(0,0);
        P.Face=V2(1,0);
        P.Left=EntryLeft;
        P.LastCross=Repeat ? Trial.Live-Trial.T.ResetGapS : -100;
        // Keep a legal defender in reach and force the successful break roll.
        Trial.Basics=true;
        // The defender-reactive take is the AI's flick path. A human RS flick is always the
        // crossover (T3.Rules.StickDribble).
        Trial.Cpu[0]=true;
        P.Mark=2;
        Trial.A[2].P=V2(1,0);
        Trial.A[2].Face=V2(-1,0);
        Trial.A[2].Velocity=V2(Hesitate?2:0,0);
        Trial.A[3].P=V2(4,3);
        FCommands Input;
        Input.Flick=V2(0,1);
        Trial.Act(0,Input,1.f/60);
        const bool ExitLeft=Hesitate ? EntryLeft : !EntryLeft;
        const FName Expected(*FString::Printf(TEXT("OB_%s_%s%s"),Hesitate?TEXT("Hesitation"):TEXT("Quick"),
            ExitLeft?TEXT("L"):TEXT("R"),Repeat?TEXT("_Repeat"):TEXT("")));
        TestEqual(TEXT("Exit hand selects matching take"),P.MoveClip,Expected);
        TestEqual(TEXT("Carry side after input"),P.Left,ExitLeft);
        const auto& Profile=Trial.MoveTiming(P.MoveClip);
        const int Frames=FMath::CeilToInt(Profile.BreakResolveS*60-.0001f);
        for (int K=1;K<Frames;++K) Trial.Act(0,{},1.f/60);
        TestTrue(TEXT("Lean precedes resolve, bonus waits"),P.CrossAge>0 && P.Read.Won && Trial.A[2].Broken && !P.Extra);
        Trial.Act(0,{},1.f/60);
        TestTrue(TEXT("Correct hand survives resolve"),!P.CrossAge && P.Left==ExitLeft);
        TestTrue(TEXT("Bonus at profile resolve"),P.Extra==Trial.T.BonusStepS);
        if (!EntryLeft && !Repeat)
            UE_LOG(LogTemp,Display,TEXT("Handle input to break %s %d ticks %.3fs"),*Expected.ToString(),Frames,Frames/60.f);
    }
    return true;
}
HOOPS_TEST(MoveTiming)
{
    constexpr float Dt=1.f/60;
    for (bool Hesitate : {false,true})
    {
        FMatch M;
        M.Start(-1,119);
        M.Gain(0);
        M.Live=1;
        auto& P=M.A[0];
        P.P=V2(0,0);
        P.Face=V2(1,0);
        M.A[2].P=V2(4,0);
        M.A[3].P=V2(4,3);
        M.A[2].Velocity=V2(Hesitate?2:0,0);
        FCommands C;
        C.Flick=V2(0,1);
        M.Act(0,C,Dt);
        const auto Clip=P.MoveClip;
        TestTrue(TEXT("Selector"),Clip.ToString().StartsWith(Hesitate?TEXT("OB_Hesitation_"):TEXT("OB_Quick_")));
        M.A[2].Reach=1;
        const auto& Clock=M.MoveTiming(Clip);
        TestTrue(TEXT("Authored sell before exit"),Clock.Root.ContainsByPredicate([](V2 Key){ return Key.X<0; }));
        const int Frames=FMath::CeilToInt(Clock.DurationS/Dt-.0001f);
        for (int K=1;K<Frames;++K) M.CrossMove(0,Dt);
        TestTrue(TEXT("Still on selected move"),P.CrossAge>0 && OffenseView::Cross(M,0,NAME_None)==Clip);
        M.CrossMove(0,Dt);
        TestTrue(TEXT("Resolve and displacement"),!P.CrossAge && P.P.Equals(V2(0,P.TravelM),.0001));
    }
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    auto& P=M.A[0];
    P.P=M.Rim(0)-V2(2,0);
    M.A[2].P=P.P+V2(1,0);
    P.PressD=2;
    P.Finish=EFinish::Lay;
    P.Hold=M.T.ReadTime;
    FCommands Release;
    Release.Release=true;
    M.HandleShot(0,Release,Dt);
    TestTrue(TEXT("Euro selected"),P.MoveClip=="OB_Euro_Step");
    const auto& Clock=M.MoveTiming(P.MoveClip);
    if (!TestTrue(TEXT("Euro timing loaded"),Clock.ReleaseS>0)) return false;
    for (auto Rig : {TEXT("Guard"),TEXT("Forward")})
    {
        const FString Path=OffenseView::Sequence(M,FString(TEXT("/Game/Hoops/"))+Rig,P.MoveClip)+".OB_Euro_Step";
        auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
        if (!TestNotNull(*Path,Seq)) return false;
        TestTrue(TEXT("Euro length"),FMath::IsNearlyEqual(Seq->GetPlayLength()*M.T.HandleMoveTimeScale,Clock.ClipDurationS,.0001f));
        float Plant=-1,ReleaseAt=-1,Bounce=-1;
        for (const auto& N : Seq->Notifies)
            if (const auto* Marker=Cast<UCourtMarker>(N.Notify))
            {
                if (Marker->Cue=="plant") Plant=N.GetTime();
                if (Marker->Cue=="bounce") Bounce=N.GetTime();
                if (Marker->Cue=="release") ReleaseAt=N.GetTime();
            }
        TestTrue(TEXT("Euro bounce during gather"),Bounce>0 && Bounce<Plant && FCourtMix::MoveBounce(P,*Seq,Bounce-Dt,Bounce));
        TestFalse(TEXT("No double bounce"),FCourtMix::MoveBounce(P,*Seq,Bounce,Bounce+Dt));
        auto Released=P;
        Released.Lay=0;
        TestFalse(TEXT("No bounce on follow-through"),FCourtMix::MoveBounce(Released,*Seq,Bounce-Dt,Bounce));
        TestTrue(TEXT("Euro release marker"),FMath::IsNearlyEqual(ReleaseAt*M.T.HandleMoveTimeScale,Clock.ReleaseS,.0001f));
        TestTrue(TEXT("Euro plant opens lane"),FMath::IsNearlyEqual(Plant*M.T.HandleMoveTimeScale*Clock.LayTime/Clock.ReleaseS,Clock.LaneOpenS,.0001f));
    }
    M.A[2].P=M.A[3].P=V2(0,4);
    const V2 End=P.P+P.Lean*P.TravelM;
    for (int K=1;K<FMath::CeilToInt(P.LaySpan/Dt-.0001f);++K)
    {
        M.HandleShot(0,{},Dt);
        TestTrue(TEXT("Euro clock stays selected"),P.Lay && P.MoveClip=="OB_Euro_Step");
        TestEqual(TEXT("Lift starts after second plant"),M.Height(0)>.0001f,P.Lay>Clock.LaneOpenS+.0001f);
    }
    M.HandleShot(0,{},Dt);
    TestTrue(TEXT("Euro release at endpoint"),M.Phase==EPlay::Shot && P.P.Equals(End,.0001));
    TestTrue(TEXT("Euro follows through at authored rate"),FMath::IsNearlyEqual(P.PoseTime+Clock.ReleaseS,Clock.ClipDurationS));
    return true;
}
HOOPS_TEST(PosterContact)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    M.A[0].P=M.Rim(0)-V2(3,0);
    M.A[0].Finish=EFinish::Power;
    M.Launch(0,false);
    // This fixture checks the legacy SlamSpan hold. DunkMarkers covers each paired track.
    for (int N=0; M.DunkTrack() && N<64; ++N) M.Launch(0,false);
    if (!TestTrue(TEXT("Legacy power take"),M.DunkIndex>=0 && !M.DunkTrack())) return false;
    M.A[0].P=M.Rim(0)-V2(.25,0);
    auto& D=M.A[2];
    D.P=M.Rim(0);
    D.Face=V2(-1,0);
    D.Air=.3f;
    D.NormalJump=true;
    D.Fuel=50;
    M.A[0].Fuel=55;
    TestFalse(TEXT("Tie"),M.PosterFuel(50,50));
    TestFalse(TEXT("Below margin"),M.PosterFuel(54.99f,50));
    TestTrue(TEXT("Inclusive margin"),M.PosterFuel(55,50));
    M.Ultimate=true;
    TestFalse(TEXT("Ultimate excluded"),M.TryPoster(2));
    M.Ultimate=false;
    D.Roof=true;
    TestFalse(TEXT("Skill excluded"),M.TryPoster(2));
    D.Roof=false;
    M.Elapsed=M.Duration-.012f;
    auto Equal=M;
    Equal.A[0].Fuel=D.Fuel;
    Equal.Travel(.016f);
    TestTrue(TEXT("Equal turbo resolves the original block"),Equal.Phase==EPlay::Loose && !Equal.Posters);
    auto Protected=M;
    Protected.Grace=.4f;
    TestTrue(TEXT("Grace protects from another fall"),Protected.TryPoster(2) && !Protected.A[2].Down && !Protected.Falls);
    M.Travel(.016f);
    TestTrue(TEXT("Contact is held before slam"),M.PosterLocked && M.HoldFrame>.03f && M.HoldFrame<=.05f && M.Freeze==.30f);
    for (int I=0; I<25 && M.Phase==EPlay::Dunk; ++I) M.Step(1.f/60,{});
    TestTrue(TEXT("Guaranteed basket and one knockdown"),M.Score[0]==2 && M.Posters==1 && D.Down>0 && M.Victims==4);
    TestTrue(TEXT("Short slam timing"),!M.PosterMonster && M.PosterElapsed>=PosterPair::SlamSpan);
    return M.Flash==0 && M.Shake==0;
}
HOOPS_TEST(HighlightPriority)
{
    FMatch M;
    M.Start(-1,42);
    FPlayHighlights H;
    TestTrue(TEXT("Pin on trailing layup"),H.Block(EPlay::Shot,true,3)=="Def_Glass_Pin");
    TestTrue(TEXT("Dunk wall"),H.Block(EPlay::Dunk,false,1)=="Def_Two_Hand_Wall");
    TestTrue(TEXT("Perimeter swat"),H.Block(EPlay::Shot,false,6)=="Def_Crowd_Spike");
    TestTrue(TEXT("Clear dive"),H.Strip(1.5,true)=="Def_Dive_Poke");
    TestTrue(TEXT("Traffic strip"),H.Strip(1.5,false)=="Def_Spin_Strip");
    M.Phase=EPlay::Inbound;
    M.Resetting=true;
    M.Elapsed=0;
    M.A[0].P=V2(2,2);
    M.A[1].P=V2(3.5,2);
    H.Step(M,{},.016f,EPlay::Shot,0,true,false,false);
    TestTrue(TEXT("Paired start"),H.Beats[0].Pair() && H.Beats[1].Pair());
    M.Elapsed=.01f;
    H.Step(M,{},.016f,EPlay::Inbound,0,false,false,false);
    TestTrue(TEXT("Both cancel on inbound"),H.Beats[0].Clip.IsNone() && H.Beats[1].Clip.IsNone());
    M.Elapsed=0;
    M.A[1].P=V2(2.8,2);
    H.Step(M,{},.016f,EPlay::Shot,0,true,false,false);
    TestTrue(TEXT("Close partners bump chests"),H.Beats[0].Bump && H.Beats[1].Bump);
    FCommands C; C.Pass=true;
    H.Step(M,C,.016f,EPlay::Inbound,0,false,false,false);
    return H.Beats[0].Clip.IsNone() && H.Beats[1].Clip.IsNone();
}
HOOPS_TEST(PowerSelection)
{
    FRandomStream A(119), B(119);
    FFinishHistory History;
    FRandomStream Edge(42);
    // Future profiles may overlap either legacy endpoint.
    for (int Legacy : {6,7})
    {
        const auto& Take=PowerDunks::Takes[Legacy];
        const double Distance=Legacy==6 ? Take.FarM : Take.NearM;
        bool Found=false;
        for (int N=0; N<128 && !Found; ++N)
            Found=PowerDunks::Pick(Take.Angle,Take.Fast,Distance,{},Edge)==Legacy;
        TestTrue(TEXT("Legacy endpoint remains selectable"),Found);
        History.Record(PowerDunks::ClipName(Legacy));
        TestTrue(TEXT("Legal endpoint remains available"),PowerDunks::Pick(Take.Angle,Take.Fast,Distance,History,Edge)>=0);
    }
    TestEqual(TEXT("No window"), PowerDunks::Pick(90,0,0,{},Edge),-1);
    int PoolSize=PowerDunks::Count;
    while (PowerDunks::Timing(PoolSize)) ++PoolSize;
    AddInfo(FString::Printf(TEXT("Selector sees %d TimingV2 profiles and %d legacy takes"),PoolSize-PowerDunks::Count,PowerDunks::Count));
    TSet<int> Seen;
    for (int J=0; J<64; ++J)
        for (int K=0; K<PoolSize; ++K)
        {
            const auto* Profile=PowerDunks::Timing(K);
            const auto& T=PowerDunks::Takes[Profile?0:K];
            auto Draw = [&](FRandomStream& R) {
                return PowerDunks::Pick(T.Angle,(T.Slow+T.Fast)/2,
                    Profile ? Profile->RimM : (T.NearM+T.FarM)/2,History,R);
            };
            const int Next = Draw(A);
            if (Next != Draw(B)) return false;
            if (Next >= 0) Seen.Add(Next);
            if (Next>=0) History.Record(PowerDunks::ClipName(Next));
        }
    for (int K=0; K<PoolSize; ++K)
    {
        const auto* Profile=PowerDunks::Timing(K);
        const double Weight=Profile ? Profile->Weight : PowerDunks::Takes[K].Weight;
        TestEqual(TEXT("Reachable takes follow data weights"),Seen.Contains(K),Weight>0);
    }
    return true;
}
HOOPS_TEST(ShortDunkDrive)
{
    FMatch M;
    M.Start(-1,13);
    M.Gain(0);
    M.A[2].P=M.A[3].P=M.Rim(1);
    auto& P=M.A[0];
    P.Velocity=V2(3,0);
    FCommands C;
    C.Move=V2(1,0);
    for (bool Big:{false,true})
    {
        M.Data[0].Finish=M.Data[0].Power=Big ? 85 : 50;
        const double Edge=Big ? 2.2 : 1.45;
        P.P=M.Rim(0)-V2(Edge,0);
        TestTrue(TEXT("Free boundary"),M.Choose(0,C)==EFinish::Auto);
        P.P=M.Rim(0)-V2(Edge+.01,0);
        TestTrue(TEXT("Separate layup reach"),M.Choose(0,C)==EFinish::Lay);
    }
    P.P=M.Rim(0)-V2(3.2,0);
    TestTrue(TEXT("Preserve layup at 3.2"),M.Choose(0,C)==EFinish::Lay);
    C.Turbo=true;
    C.Move=V2(.59,.81);
    TestFalse(TEXT("Off-axis input"),M.CanPowerDunk(0,C));
    C.Move=V2(1,0);
    for (bool Forward:{false,true})
    {
        auto Trial=M;
        Trial.A[0].ForwardRig=Forward;
        Trial.A[0].P=M.Rim(0)-V2(2.4,0);
        Trial.A[0].Finish=Trial.Choose(0,C);
        Trial.Launch(0,false);
        TestTrue(TEXT("Short arc on either rig"),Trial.Phase==EPlay::Dunk && !Trial.DunkTrack());
        Trial.Travel(Trial.Duration);
        TestEqual(TEXT("Short arc scores"),Trial.Score[0],2);
    }
    return true;
}
HOOPS_TEST(LongRangeDunk)
{
    FMatch Game;
    Game.Start(-1,119);
    Game.Gain(0);
    Game.Live=1;
    const int C=PowerDunks::Count+2;
    const auto* Long=PowerDunks::Timing(C);
    if (!TestNotNull(TEXT("Long-range C"),Long)) return false;
    TestTrue(TEXT("C exclusively covers long launches"),Long->NearM==5.5 && Long->FarM==6.5);
    TestEqual(TEXT("Ordinary range"),Game.T.DunkRadius,3.5f);
    FCommands Drive;
    Drive.Move=V2(1,0);
    Drive.Turbo=Drive.Shoot=true;
    auto& P=Game.A[0];
    P.Fuel=Game.T.DunkCost;
    Game.A[2].P=Game.A[3].P=Game.Rim(1);
    P.P=Game.Rim(0)-V2(3.49,0);
    TestFalse(TEXT("No stationary launch"),Game.CanPowerDunk(0,Drive));
    P.Velocity=Drive.Move*Game.T.DriveSpeed;
    TestTrue(TEXT("Legal short drive"),Game.Choose(0,Drive)==EFinish::Power);
    for (double Range:{3.51,4.2,5.49,7.51})
    {
        P.P=Game.Rim(0)-V2(Range,0);
        TestFalse(TEXT("No ordinary extension"),Game.CanPowerDunk(0,Drive));
    }
    P.P=Game.Rim(0)-V2(6.25,0);
    Game.Data[0].Finish=Game.Data[0].Power=Game.DunkLimits.LongRating-1;
    TestFalse(TEXT("Rating required"),Game.CanPowerDunk(0,Drive));
    Game.Data[0].Finish=Game.DunkLimits.LongRating;
    TestTrue(TEXT("Finisher qualifies"),Game.CanPowerDunk(0,Drive));
    Game.Data[0].Finish=40;
    Game.Data[0].Power=Game.DunkLimits.LongRating;
    for (double Range:{5.5,6.5,7.5})
    {
        P.P=Game.Rim(0)-V2(Range,0);
        Drive.Turbo=false;
        TestFalse(TEXT("Turbo input required"),Game.CanPowerDunk(0,Drive));
        Drive.Turbo=true;
        P.Fuel=Game.T.DunkCost-1;
        TestFalse(TEXT("Full cost required"),Game.CanPowerDunk(0,Drive));
        P.Fuel=Game.T.DunkCost;
        Game.A[2].P=P.P+V2(2,0);
        TestFalse(TEXT("Defender in lane"),Game.CanPowerDunk(0,Drive));
        Game.A[2].P=P.P-V2(1.4,0);
        TestTrue(TEXT("Clear breakaway despite trail"),!Game.Open(0) && Game.CanPowerDunk(0,Drive));
        Game.A[2].P=P.P+V2(2,3);
        TestTrue(TEXT("Open lane"),Game.Open(0) && Game.CanPowerDunk(0,Drive));
        auto Live=Game;
        Live.Act(0,Drive,.01f);
        FCommands Release;
        Release.Release=true;
        Live.Act(0,Release,.2f);
        const auto* K=Live.DunkTrack();
        if (!TestTrue(TEXT("Only paid C/G"),K && Live.DunkLimits.LongClips.Contains(K->Clip) && !Live.A[0].Fuel)) return false;
        if (Range>6.5) TestEqual(TEXT("Outer band reserved"),FString(K->Clip),FString("Dunk_G"));
        auto& D=Live.A[2];
        D.NormalJump=true;
        D.Air=Live.T.Jump*.5f;
        D.Fuel=0;
        Live.A[0].Fuel=100;
        Live.Elapsed=K->Impact;
        D.P=V2(K->World(Live.DunkStart,Live.DunkDir,D.ForwardRig,K->Impact,true));
        Live.A[0].P=D.P;
        TestFalse(TEXT("No long poster"),Live.TryPoster(2,true));
        Live.Ball=D.P+D.Face*Live.T.HandOffset;
        Live.Z=Live.T.Hand+Live.AirHeight(D);
        Live.Travel(1.f/60);
        TestTrue(TEXT("Late hands can still block"),Live.Phase==EPlay::Loose && !Live.Posters);
    }
    P.P=Game.Rim(0)-V2(6.25,0);
    Game.FinishHistory.Record("Dunk_C");
    auto Copy=Game.DunkRolls;
    const int Choice=Game.PickLongDunk(0,Copy);
    if (!TestNotNull(TEXT("Long take available after C"),PowerDunks::Timing(Choice))) return false;
    P.P=Game.Rim(0)-V2(7,0);
    Game.FinishHistory.Record("Dunk_G");
    TestTrue(TEXT("Sole repeated G remains available"),Game.CanPowerDunk(0,Drive));
    TestTrue(TEXT("Planted stride is unscaled through F13"),Long->OriginWeight(Long->Takeoff)==1.);
    TestTrue(TEXT("Pair aligned at F59"),Long->OriginWeight(Long->Impact)==0.);
    TestTrue(TEXT("Nominal takeoff 5.88 m from rim"),
        FMath::IsNearlyEqual(Long->RimM-Long->Root(false,Long->Takeoff).Y,5.88,.001));
    FRandomStream Rolls(97);
    for (double Range : {3.2,4.2,5.49,6.51})
        for (int K=0;K<32;++K)
        {
            const int Index=PowerDunks::Pick(0,5,Range,{},Rolls);
            TestTrue(TEXT("Other ranges still have valid choices"),Index>=0 && Index!=C);
        }
    return true;
}
HOOPS_TEST(DunkMarkers)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    FRandomStream R(119);
    for (int K=PowerDunks::Count; ; ++K)
    {
        const auto* Track=PowerDunks::Timing(K);
        if (!Track) break;
        if (Track->Weight<=0) continue;
        for (double Distance : {Track->NearM,Track->FarM})
        {
            FFinishHistory History;
            for (int N=0;N<32;++N)
            {
                const int Next=PowerDunks::Pick(0,5,Distance,History,R);
                if (const auto* T=PowerDunks::Timing(Next))
                    TestTrue(TEXT("Eligible distance"),T->NearM<=Distance && Distance<=T->FarM);
                if (Next>=0) History.Record(PowerDunks::ClipName(Next));
            }
        }
        auto Game=M;
        Game.A[0].Fuel=Game.T.MaxTurbo;
        Game.A[0].Finish=EFinish::Power;
        // Exercise every authored marker directly, including oop-only takes.
        Game.A[0].P=Game.Rim(0)-V2(FMath::Clamp(Track->RimM,Track->NearM,3.5<Track->NearM ? Track->FarM : 3.5),0);
        Game.Launch(0,false,K);
        if (!TestTrue(TEXT("Drawn through Launch"),Game.DunkTrack()==Track)) return false;
        Game.A[0].Fuel=90;
        auto& D=Game.A[2];
        D.Fuel=10;
        D.NormalJump=true;
        D.Air=(Game.T.BlockStart+Game.T.BlockEnd)/2;
        D.P=V2(Track->World(Game.DunkStart,Game.DunkDir,D.ForwardRig,Track->Impact,true));
        Game.Elapsed=Track->Impact-.01;
        TestFalse(TEXT("No early lock"),Game.TryPoster(2));
        const bool Pair=Game.Distance<=Game.T.DunkRadius;
        if (!Pair) D.Air=0;
        Game.Travel(.01f);
        TestEqual(TEXT("Only short takes can lock"),Game.PosterLocked,Pair);
        if (Pair)
        {
            TestTrue(TEXT("Body contact locks pair"),Game.PosterLocked && D.Down>0 && Game.Posters==1);
            TestTrue(TEXT("Pair still active through slam"),D.Down>Game.Duration-Game.Elapsed);
        }
        const auto& Rig=Track->Rig[Game.A[0].ForwardRig];
        const auto& Socket=Rig.Socket[FMath::RoundToInt(Track->Impact*30)];
        const FVector AtImpact(Game.DunkStart+V2(Socket.Y,-Socket.X),Socket.Z);
        TestTrue(TEXT("Block geometry follows the paired contact socket"),
            FVector(Game.Ball,Game.Z).Equals(AtImpact,.001));
        Game.Travel(Game.Duration-Game.Elapsed-.01f);
        TestEqual(TEXT("No score before hand contact"),Game.Score[0],0);
        Game.Travel(.01f);
        if (Track->NearM>=5) TestEqual(TEXT("Long launch breaks goal"),Game.BrokenEnd,0);
        TestTrue(TEXT("Score and landing at hand contact"),Game.Score[0]==2 &&
            FMath::IsNearlyEqual(double(Game.A[0].Landing),Track->Land-Track->Contact,.0001));
    }
    return true;
}
HOOPS_TEST(Scoring)
{
    FMatch M;
    M.Start(-1, 1);
    TestEqual(TEXT("Arc inclusive"), M.Value(6, false), 2);
    TestEqual(TEXT("Beyond arc"), M.Value(6.01f, false), 3);
    TestEqual(TEXT("Deep aerial"), M.Value(7, true), 2);
    M.Gain(0);
    M.Points = 2;
    M.Basket();
    M.Gain(2);
    M.Points = 3;
    M.Basket();
    return M.Score[0] == 2 && M.Score[1] == 3;
}
HOOPS_TEST(Clocks)
{
    FMatch M;
    M.Start(0, 42);
    M.Gain(0);
    M.Clock = 4;
    M.Gain(1);
    TestEqual(TEXT("Pass"), M.Clock, 4.f);
    M.RimHit = true;
    M.Gain(0);
    TestEqual(TEXT("Offensive board"), M.Clock, 8.f);
    M.Gain(2);
    TestEqual(TEXT("Change"), M.Clock, 14.f);
    M.Clock = .01f;
    M.Step(.02f, {});
    TestEqual(TEXT("Violation"), M.Team, 0);
    float Time = M.Time;
    M.Step(.1f, {});
    TestTrue(TEXT("Inbound runs regulation"), FMath::IsNearlyEqual(M.Time, Time-.1f, .0001f));
    return true;
}
HOOPS_TEST(ThirdRail)
{
    for (int I : {0, 1, 2, 3})
    {
        FMatch M;
        M.Start(0, 42);
        M.Points = 2;
        for (int J = 0; J < 3; J++)
        {
            M.Gain(I);
            M.Basket();
        }
        TestTrue(TEXT("Streak"), M.A[I].Hot);
        M.Break(I);
        M.Gain(I ^ 1);
        M.Basket();
        TestTrue(TEXT("Miss and partner safe"), M.A[I].Hot);
        M.Gain(I ^ 2);
        M.Basket();
        TestFalse(TEXT("Opponent ends it"), M.A[I].Hot);
    }
    return true;
}
HOOPS_TEST(OneMinute)
{
    FMatch M;
    M.Start(-1, 97);
    TestEqual(TEXT("Default regulation"), M.Time, 180.f);
    M.Start(-1,97,nullptr,90);
    TestEqual(TEXT("Explicit ninety-second smoke"),M.Time,90.f);
    TestEqual(TEXT("90 second music cue"), FMusicDirector::TrackOffset(180,182,M.Time),90.f);
    M.Start(-1, 97, nullptr, 60);
    TestEqual(TEXT("Opening clock"), M.Time, 60.f);
    TestEqual(TEXT("Arena track tail"), FMusicDirector::TrackOffset(180,182,M.Time),120.f);
    TestEqual(TEXT("Track from tip"), FMusicDirector::TrackOffset(180,182,180),0.f);
    TestTrue(TEXT("Short track cannot fit requested lead-in"), FMusicDirector::TrackOffset(59,60,M.Time)<0);
    TestEqual(TEXT("Possession unchanged"), M.Clock, 14.f);
    constexpr float Tick = 1.f / 64;
    M.Step(Tick, {});
    TestEqual(TEXT("Inbound included"), M.Live, Tick);
    // Count exact binary ticks through all slow motion and dead balls.
    for (int I = 0; I < 10000 && M.Live < 60 - Tick && M.Phase != EPlay::Final && !M.OT; ++I)
        M.Step(Tick, {});
    TestEqual(TEXT("One live tick left"), M.Time, Tick);
    M.Gain(0); // No pending buzzer-beater.
    M.Score[0] = M.Score[1] + 2;
    FMatch Tied = M;
    M.Step(Tick, {});
    TestTrue(TEXT("Final at sixty"), M.Phase == EPlay::Final && M.Live == 60 && M.Time == 0);
    Tied.Score[0] = Tied.Score[1];
    Tied.Step(Tick, {});
    TestTrue(TEXT("Tie at sixty"), Tied.OT && Tied.Live == 60 && Tied.Phase == EPlay::Inbound);
    Tied.Gain(0);
    Tied.Points = 2;
    Tied.Basket();
    TestTrue(TEXT("Overtime basket restarts play"), Tied.Phase == EPlay::Inbound && Tied.Time==Tied.OvertimeSeconds);
    Tied.Gain(0);
    Tied.Time=Tick;
    Tied.Step(Tick,{});
    TestTrue(TEXT("Overtime winner at horn"), Tied.Phase==EPlay::Final);
    Tied.Start(1, 98, nullptr, 60);
    TestTrue(TEXT("Human rematch"),
             Tied.Time == 60 && !Tied.Live && !Tied.OT && !Tied.Score[0] && !Tied.Score[1]);
    return true;
}
HOOPS_TEST(Buzzer)
{
    FMatch M;
    M.Start(0, 32);
    M.Gain(0);
    M.Time = .01f;
    M.Score[1] = 2;
    M.Launch(0, false);
    M.Step(.02f, {});
    TestTrue(TEXT("Flight survives horn"), M.Phase == EPlay::Dunk);
    M.Elapsed = M.Duration;
    M.Travel(.01f);
    TestTrue(TEXT("Tie"), M.OT && M.Team != M.Opening);
    M.Gain(3);
    M.Basket();
    TestTrue(TEXT("Overtime continues after scoring"), M.Phase == EPlay::Inbound && M.Time>0);
    M.Start(1, 32);
    return !M.OT && !M.Score[0] && !M.Score[1] && M.Selected == 2;
}
HOOPS_TEST(Dunk)
{
    FMatch M;
    M.Start(0, 42);
    M.Gain(0);
    M.A[0].P = M.Rim(0) - V2(3.49, 0);
    M.A[0].Velocity=V2(3,0);
    FCommands C;
    C.Move = V2(1, 0);
    C.Turbo = C.Shoot = true;
    M.Live = 1;
    M.Act(0, C, .01f);
    FCommands Up;
    Up.Release = true;
    M.Act(0, Up, .2f);
    TestTrue(TEXT("Turbo launch"), M.Phase == EPlay::Dunk && M.A[0].Fuel == 80);
    M.Gain(0);
    M.A[0].P = M.Rim(0) - V2(7, 0);
    C.Special = true;
    M.Live = 1;
    M.Act(0, C, .01f);
    TestTrue(TEXT("Skywire"), M.Phase == EPlay::Dunk && M.Sky);
    M.A[3].P = M.Origin + V2(1.5, 0);
    M.A[3].Air = .22f;
    M.Travel(.2f);
    return M.Phase == EPlay::Loose && M.Last == 3;
}
HOOPS_TEST(Attract)
{
    FMatch M;
    M.Start(-1, 73);
    for (int I = 0; I < 30000 && M.Phase != EPlay::Final; I++)
        M.Step(1.f / 60, {});
    return M.Phase == EPlay::Final && M.Score[0] != M.Score[1];
}
HOOPS_TEST(LocalSides)
{
    for (int Side = 0; Side < 2; Side++)
    {
        FMatch M;
        M.Start(Side, 11);
        int I = Side * 2;
        M.Gain(I);
        M.A[I].P = V2(0, 0);
        M.A[I ^ 1].P = V2(0, 4);
        M.A[I ^ 2].P = V2(.8, 0);
        M.A[I ^ 3].P = V2(-.9, 0);
        FCommands C;
        C.Pass = true;
        M.Live = 1;
        M.Act(I, C, .01f);
        for (int K=0; K<10 && M.A[I].Throw.Left; ++K) M.Act(I,{},.01f);
        M.Travel(M.Duration); // Use the released pass flight, including the selected kit.
        TestEqual(TEXT("Kick out of double coverage"), M.Selected, I ^ 1);
        M.Gain(I ^ 2);
        int Prev = M.Selected;
        M.Step(.01f, C);
        TestEqual(TEXT("Switch defender"), M.Selected, Prev ^ 1);
        M.A[I].P = V2(0, -4);
        M.Steal(I);
        TestEqual(TEXT("Late reach locks actions"), M.A[I].Lock, M.T.Miss);
        M.Start(Side, 12);
        M.Gain(I);
        M.A[I].P = M.Rim(Side) - V2(Side ? -5 : 5, 0);
        M.A[I].Fuel = M.T.DunkCost - 1;
        C = {};
        C.Move = V2(Side ? -1 : 1, 0);
        C.Shoot = C.Turbo = true;
        M.Live = 1;
        M.Act(I, C, .01f);
        TestTrue(TEXT("Low fuel begins jumper"), M.A[I].Hold > 0);
        M.A[I].Hold = M.T.Perfect - .01f;
        C.Shoot = false;
        C.Release = true;
        M.Live = 1;
        M.Act(I, C, .01f);
        TestTrue(TEXT("Timed release"), M.Phase == EPlay::Shot && M.Perfect);
    }
    return true;
}
HOOPS_TEST(Signatures)
{
    FMatch M;
    M.Start(1, 3);
    M.Gain(2);
    FCommands C;
    C.Special = true;
    M.A[2].P = V2(0, 0);
    M.A[2].Caught = 1;
    M.Live = 1;
    M.Act(2, C, .01f);
    TestEqual(TEXT("Beyond eight metres is free"), M.A[2].Fuel, 100.f);
    M.A[2].P = M.Rim(1) + V2(8,0);
    M.Live = 1;
    M.Act(2, C, .01f);
    TestTrue(TEXT("Left Margin step"), M.A[2].Step == .8f && M.A[2].Used == M.Id);
    M.Gain(0);
    M.A[3].P = M.Rim(0);
    M.Live = 1;
    M.Act(3, C, .01f);
    TestTrue(TEXT("Roofline jumps vertically"), M.A[3].Roof && M.A[3].Stride.IsNearlyZero());
    M.Gain(2);
    M.A[2].P = V2(0, 0);
    M.A[1].P = V2(2.5, 0);
    M.A[1].Face = V2(-1, 0);
    M.Live = 1;
    M.Act(1, C, .01f);
    for (int I = 0; I < 36 && M.A[1].Rush; I++)
        M.Advance(1, .01f);
    TestTrue(TEXT("Needle Rush"), M.Owner == 1 && M.A[1].Used == M.Id - 1);
    return true;
}

#endif
