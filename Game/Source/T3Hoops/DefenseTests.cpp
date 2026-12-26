#include "Match.h"
#include "ShotOpenness.h"
#include "GuardFootwork.inl"
#include "DriveSpace.h"
#include "fixture.h"

namespace LockdownFixture
{
// Handler 0 against the on-ball guard First(1), with the off-ball rival
// First(1)+1 behind the play. Size 3 casts the default athletes in those roles
// (Val handles, Mina off the ball, Camille guards, Amara behind) and parks
// the extra trio players, Ishani and Sina, out of the play. Returns the guard.
int Set(FMatch& M)
{
    static const FName Trio[]={"val_kovacs","mina_takahashi","ishani_menon","camille_laurent","amara_okafor","sina_taufa"};
    M.Start(-1,119,Trio,0,false);
    const int Guard=M.First(1);
    M.Gain(0);
    M.Live=2;
    M.A[0].P={0,0};
    M.A[0].Face={1,0};
    M.A[0].Mark=Guard;
    M.A[Guard].P={1,0};
    M.A[Guard].Face={-1,0};
    M.A[Guard].Stance=M.T.PlantTime;
    M.A[Guard+1].P={-4,0};
    M.A[2].P={-9,-5};
    M.A[Guard+2].P={-9,5};
    return Guard;
}
}

CORE_TEST(FTrapReachTest, "T3.Defense.TrapReach")
bool FTrapReachTest::RunTest(const FString&)
{
    {
        FMatch M;
        const int Lead=LockdownFixture::Set(M), Helper=Lead+1;
        auto& H=M.A[0];
        auto& D=M.A[Helper];
        H.Cancel();
        H.Shield=0;
        H.Left=false;
        M.Dribbling=true;
        M.Z=.4f;
        TestFalse(TEXT("Distant help"),M.TrapPair(Lead,Helper));
        D.P={0,1};
        D.Face={0,-1};
        FCommands Reach{};
        Reach.Reach=true;
        M.Act(Lead,Reach,1.f/60);
        TestEqual(TEXT("Lead arms trap"),M.Trap.Lead,Lead);
        TestFalse(TEXT("No simultaneous reach"),M.TrapContact(Helper));
        M.Score[0]=12;
        M.Score[1]=10;
        M.Time=30;
        M.UpdateTrap(.11f);
        TestFalse(TEXT("Still staggered late"),M.TrapContact(Helper));
        M.UpdateTrap(.02f);
        TestTrue(TEXT("Earlier AI helper in late 3v3"),M.TrapContact(Helper));
        M.Time=31;
        TestFalse(TEXT("Normal delay before the final 30"),M.TrapContact(Helper));
        M.UpdateTrap(.12f);
        TestTrue(TEXT("Exposed side"),M.TrapContact(Helper));
        H.Left=true;
        TestFalse(TEXT("Protected hand"),M.TrapContact(Helper));
        H.Left=false;
        M.Act(Helper,Reach,1.f/60);
        TestTrue(TEXT("Helper gets limited reach"),D.TrapReach);
        TestEqual(TEXT("Only one helper"),M.Trap.Helper,Helper);
        D.P={0,4};
        M.UpdateTrap(1.f/60);
        TestEqual(TEXT("Escape ends trap"),M.Trap.Handler,-1);
        M.Steal(Helper);
        TestTrue(TEXT("No fallback steal"),M.Phase==EPlay::Carry && M.Owner==0);
    }
    return true;
}

CORE_TEST(FHandlerMotionTest, "T3.Defense.HandlerMotion")
bool FHandlerMotionTest::RunTest(const FString&)
{
    FMatch M;
    const int Guard=LockdownFixture::Set(M);
    auto& P=M.A[0];
    auto& D=M.A[Guard];
    const auto& R=M.DefenseRules;
    D.P={2.92,0};
    TestFalse(TEXT("Beyond braking range"),M.HandlerReaction(0,{1,0},{4,0},.01f));
    D.P={2.6,.56};
    TestFalse(TEXT("Outside stopping lane"),M.HandlerReaction(0,{1,0},{4,0},.01f));
    D.P={2.91,0};
    TestFalse(TEXT("Not driving"),M.HandlerReaction(0,{1,0},{1,0},.01f));
    TestTrue(TEXT("Entry at arm gap plus root"),M.HandlerReaction(0,{1,0},{4,0},18.f/30));
    TestTrue(TEXT("Before handoff"),!P.Left && M.ReactionBall(0));
    M.HandlerReaction(0,{1,0},{},1.f/30);
    TestTrue(TEXT("Frame 19 changes hand"),P.Left);
    M.HandlerReaction(0,{1,0},{},1);
    TestTrue(TEXT("Single root integral"),P.P.Equals(V2(2.11,-.13),.002) && P.Left);
    TestFalse(TEXT("Latched stop"),M.HandlerReaction(0,{1,0},{4,0},.01f));

    LockdownFixture::Set(M);
    D.P={1.5,0};
    TestTrue(TEXT("Retreat at boundary"),M.HandlerReaction(0,{-1,0},{},.1f));
    TestEqual(TEXT("Right hand retreat"),M.DefenseClip(0),R.RetreatDribble);
    M.HandlerReaction(0,{-1,0},{},2);
    TestTrue(TEXT("Reset distance"),P.P.Equals(V2(-.92,-.1),.001));
    for (bool Left : {true,false})
    for (bool Probe : {true,false})
    {
        LockdownFixture::Set(M);
        P.Left=Left;
        D.P.X=1.78;
        const double Sign=Left==Probe ? -1 : 1;
        const V2 Stick(0,Sign);
        TestTrue(TEXT("Open exit"),M.HandlerReaction(0,Stick,{},.05f));
        TestEqual(TEXT("Matching hand"),M.DefenseClip(0),Probe ?
            (Left ? R.Redirect_L : R.Redirect_R_Probe) : (Left ? R.Redirect_R : R.Redirect_L_Drive));
        M.HandlerReaction(0,Stick,{},2);
        TestTrue(TEXT("Authored redirect"),P.P.Equals(V2(Probe ? -.11 : .85,Sign*(Probe ? .64 : 2.25)),.002));
    }
    LockdownFixture::Set(M);
    D.P.X=1.78;
    TestFalse(TEXT("Small shade is not a redirect"),M.HandlerReaction(0,{0,.4},{},.1f));
    TestTrue(TEXT("First redirect enters"),M.HandlerReaction(0,{0,1},{},.1f));
    M.HandlerReaction(0,{},{},2);
    const auto In=(M.Rim(0)-P.P).GetSafeNormal();
    D.P=P.P+In;
    D.Face=-In;
    M.HandlerReaction(0,{},{},.1f);
    TestFalse(TEXT("No second redirect from steering jitter"),M.HandlerReaction(0,{0,-1},{},.1f));
    TestTrue(TEXT("Brake again on approach"),M.HandlerReaction(0,In,In*4,.1f));
    TestTrue(TEXT("Late brake cannot recycle an exit"),P.GuardState.ExitHeld);
    D.P=P.P+In*5;
    M.HandlerReaction(0,{},{},2);
    D.P=P.P+In*3;
    M.HandlerReaction(0,{},{},.1f);
    TestFalse(TEXT("Separation re-arms exit"),P.GuardState.ExitHeld);
    LockdownFixture::Set(M);
    M.A[Guard+1].P={0,1};
    TestFalse(TEXT("Occupied exit"),M.HandlerReaction(0,{0,1},{},.1f));
    M.Sweep(0,{.4,0},.1f,true);
    TestTrue(TEXT("Probe cannot trigger brace"),P.GuardState.Reaction.Clip.IsNone());
    D.P={.801,0};
    M.Sweep(0,{.01,0},.1f);
    TestEqual(TEXT("Light contact protects"),M.DefenseClip(0),R.BallProtect_R);
    P.Cancel();
    TestTrue(TEXT("Loss resets reaction"),P.GuardState.Reaction.Clip.IsNone());
    D.P={.75,.16};
    M.ProtectContact(0,Guard,{1,0});
    TestTrue(TEXT("No illegal switch"),P.GuardState.Reaction.Clip.IsNone());
    P.Left=true;
    M.ProtectContact(0,Guard,{1,0});
    TestEqual(TEXT("Far hip"),M.DefenseClip(0),R.BallProtect_L);
    return true;
}
CORE_TEST(FGuardStrideTest, "T3.Defense.Stride")
bool FGuardStrideTest::RunTest(const FString&)
{
    FMatch M;
    const int Guard=LockdownFixture::Set(M);
    auto& D=M.A[Guard];
    auto& G=D.GuardState;
    const auto& R=M.DefenseRules;
    constexpr float Dt=1.f/60;
    D.P=M.LockdownSpot(Guard);
    float Peak=0;
    float PeakRate=0;
    for (int K=0;K<120;++K)
    {
        FCommands C;
        C.Turbo=true;
        C.Move={0,(K/30)%2 ? -1. : 1.};
        D.Prev=D.P;
        const float OldPhase=G.ShufflePhase, OldSpeed=G.LateralMps;
        M.AssistLockdown(Guard,C,true);
        D.Stance+=Dt;
        M.Act(Guard,C,Dt);
        M.RefreshDefense(Dt);
        const float Speed=FMath::Abs(G.LateralMps);
        Peak=FMath::Max(Peak,Speed);
        PeakRate=FMath::Max(PeakRate,G.PlaybackRate);
        TestTrue(TEXT("Real lateral step capped"),Speed<=R.ShuffleCapMps*R.LockSpeedScale+.0001f);
        TestTrue(TEXT("Playback budget"),G.PlaybackRate<=2.f);
        if (OldSpeed*G.LateralMps<0)
            TestEqual(TEXT("Double support on reversal"),G.ShufflePhase,0.f);
        else if (Speed*100>GuardFootwork::MaxCmS)
        {
            const float Cycle=G.LateralMps<0 ? GuardFootwork::StrideL : GuardFootwork::StrideR;
            TestTrue(TEXT("Match phase to actual travel"),FMath::IsNearlyEqual(
                G.ShufflePhase,FMath::Frac(OldPhase+FMath::Min(Speed,1.2f)*Dt/Cycle),.0001f));
        }
    }
    UE_LOG(LogTemp,Display,TEXT("GUARD SHADE cap=%.3f peak=%.3f peakRate=%.3f"),
        R.ShuffleCapMps,Peak,PeakRate);
    TestTrue(TEXT("Full stick reaches playback limit within cap"),
        Peak>=GuardFootwork::MaxCmS*.01f*R.ShuffleLimit && Peak<=R.ShuffleCapMps*R.LockSpeedScale+.0001f);
    for (double Sign:{-1.,1.})
        TestTrue(TEXT("Overspeed demand saturates at slide cap"),
            R.LimitSlide({1,0},{0,Sign*6})==V2(0,Sign*3));
    TestTrue(TEXT("Paid slide raises the lateral limit only"),
        R.LimitSlide({1,0},{2,6},true).Equals({2,R.ShuffleCapMps*R.LockSpeedScale},.0001));
    TestEqual(TEXT("Full-stick playback"),PeakRate,2.f);
    TestTrue(TEXT("Clamp only lateral component"),R.LimitSlide({1,0},{2,-5})==V2(2,-3));
    TestTrue(TEXT("Full shade remains in stance"),M.IsLockedDown(Guard));
    return true;
}

CORE_TEST(FShadeTest, "T3.Defense.Shade")
bool FShadeTest::RunTest(const FString&)
{
    FMatch M;
    LockdownFixture::Set(M);
    auto& H=M.A[0];
    auto& D=M.A[3];
    H.P.Y=D.P.Y=2.;
    D.P=H.P+(M.Rim(0)-H.P).GetSafeNormal();
    const V2 Out=M.AngleDirection(0);
    H.Velocity=-Out*3.;
    auto Assist=[&](V2 Stick,bool Turbo=false,bool Human=true)
    {
        FCommands C;
        C.Move=Stick;
        C.Turbo=Turbo;
        M.AssistLockdown(3,C,Human);
        return C.Move;
    };
    M.Data[3].Pace=M.Data[3].Steal=55;
    const double Weak=Assist({}).Size();
    M.Data[3].Pace=M.Data[3].Steal=90;
    const V2 Strong=Assist({});
    TestTrue(TEXT("Middle help scales and caps"),Weak>0 && Strong.Size()>Weak &&
        Strong.Size()<=M.DefenseRules.StickCap+.001 && (Strong|Out)<0);
    TestTrue(TEXT("Same passive help for CPU"),Assist({},false,false).Equals(Strong));
    TestTrue(TEXT("No opposing input"),Assist(Out*.5).Equals(Out*.5));
    const V2 Away=(D.P-H.P).GetSafeNormal();
    TestTrue(TEXT("Always leave"),Assist(Away).Equals(Away));
    H.Velocity=Out*3.;
    TestTrue(TEXT("Baseline is softer"),Assist({}).Size()<Strong.Size());
    D.Bowl.ScreenId=M.Id;
    D.Bowl.ScreenLeft=.1f;
    TestTrue(TEXT("Pick breaks follow"),Assist({},true).IsNearlyZero() && !M.IsLockedDown(3));
    D.Bowl.ScreenLeft=0;
    D.Broken=true;
    TestTrue(TEXT("No recenter while beaten"),Assist({}).IsNearlyZero());
    D.Broken=false;
    H.TargetMark=3;
    H.CrossAge=.1f;
    H.GuardState.Burst=true;
    M.Data[0].Handle=99;
    TestTrue(TEXT("Handle burst breaks attachment"),Assist({},true).IsNearlyZero());
    return true;
}

CORE_TEST(FFramePressureTest, "T3.Defense.FramePressure")
bool FFramePressureTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,true);
    M.Gain(0);
    M.Live=2;
    M.Clock=12;
    M.A[0].P={0,0};
    M.A[0].Hot=false;
    M.Data[0].Handle=M.Data[0].Range=75;
    auto& D=M.A[3];
    D.P={1,0};
    D.Mark=0;
    D.Fuel=80;
    auto& Plan=M.Plans[3];
    Plan={};
    Plan.Owner=0;
    Plan.Phase=M.Phase;
    Plan.Selected=M.Selected;
    Plan.PressureAssist=true;
    auto Press=[&](bool Forward,bool Seen)
    {
        M.A[0].ForwardRig=Forward;
        Plan.SawPlainDribble=Seen;
        return M.Steer(3,1.f/60).Turbo;
    };
    int Guards=0,Forwards=0,Extra=0;
    // Matched decision rolls only. No match clock, animation or poke advancement.
    for (int Trip=1;Trip<=512;++Trip)
    {
        Plan.Id=M.Id=Trip;
        const bool Guard=Press(false,true);
        const bool Forward=Press(true,true);
        Guards+=Guard;
        Forwards+=Forward;
        TestTrue(TEXT("No new roll or lost pressure"),(!Guard || Forward) && Forward==Press(true,true));
        TestTrue(TEXT("Wait for the observed dribble"),Guard==Press(true,false));
        if (!Guard && Forward)
        {
            ++Extra;
            Plan.Urgent=true;
            TestFalse(TEXT("Urgent plan priority unchanged"),Press(true,true));
            Plan.Urgent=false;
            D.Fuel=1;
            TestFalse(TEXT("Reserve still required"),Press(true,true));
            D.Fuel=80;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FRAMEPRESS rolls=512 guard=%d forward=%d extra=%d"),Guards,Forwards,Extra);
    TestTrue(TEXT("Small positive pressure preference"),Extra>0 && Extra<=52);
    return true;
}

CORE_TEST(FTrackingDrill, "T3.Defense.PacedTracking")
bool FTrackingDrill::RunTest(const FString&)
{
    // PadSweep/human_speed.py Pace(seed).reaction() for the six official seeds.
    constexpr int LagMs[]={241,238,216,286,240,229};
    constexpr float Dt=1.f/60;
    for (bool Pad:{false,true}) for (bool Enabled:{false,true}) for (bool RT:{false,true})
    {
        int Front=0,Held=0;
        TArray<double> Gaps;
        for (int Delay:LagMs)
        {
            FMatch M;
            M.Start(-1,119,nullptr,0,false);
            M.Gain(0);
            M.Live=2;
            auto& H=M.A[0];
            auto& D=M.A[3];
            H.P={0,2};
            H.Mark=3;
            D.Mark=0;
            D.P=M.LockdownSpot(3);
            D.Face=(H.P-D.P).GetSafeNormal();
            D.Fuel=90;
            if (!Enabled) M.DefenseRules.FollowGain=M.DefenseRules.StickCap=0;
            const int Lag=FMath::RoundToInt(Delay*.06);
            for (int K=0;K<240;++K)
            {
                // A lateral attack with a reversal each second and a pause to gather.
                auto SpeedAt=[](int Frame){return Frame<0 || Frame%60>=45 ? 0. : (Frame/60)%2 ? -2.4 : 2.4;};
                H.Velocity={0,SpeedAt(K)};
                H.P+=H.Velocity*Dt;
                M.Ball=H.P;
                FCommands C;
                C.Turbo=RT;
                C.Analog=Pad;
                // Player.steer/state interpolates analog changes over 145 ms.
                const int At=K-Lag;
                const int Change=At<0 ? 0 : At-At%60+(At%60>=45 ? 45 : 0);
                const double U=FMath::Clamp((At-Change)*Dt/.145,0.,1.);
                C.Move={0,FMath::Lerp(SpeedAt(Change-1),SpeedAt(Change),U)/M.Speed(3)};
                D.Prev=D.P;
                M.AssistLockdown(3,C,true);
                D.Stance=C.Stance ? D.Stance+Dt : 0;
                M.Act(3,C,Dt);
                M.RefreshDefense(Dt);
                const V2 In=(M.Rim(0)-H.P).GetSafeNormal(), Gap=D.P-H.P;
                Front+=(Gap|In)>0 && Gap.Size()<=M.DefenseRules.StickRangeM &&
                    FMath::Abs(Gap^In)<=M.DefenseRules.LaneM;
                Held+=M.IsContained(0);
                if (M.IsLockedDown(3)) Gaps.Add(Gap.Size());
                M.Live+=Dt;
            }
        }
        if (!Gaps.IsEmpty())
        {
            Gaps.Sort();
            UE_LOG(LogTemp,Display,TEXT("LOCKGAP pad=%d enabled=%d samples=%d p10=%.3f median=%.3f p90=%.3f"),
                Pad,Enabled,Gaps.Num(),Gaps[Gaps.Num()/10],Gaps[Gaps.Num()/2],Gaps[Gaps.Num()*9/10]);
        }
        UE_LOG(LogTemp,Display,TEXT("PADTRACK pad=%d enabled=%d rt=%d front=%d held=%d total=1440"),Pad,Enabled,RT,Front,Held);
    }
    return true;
}
