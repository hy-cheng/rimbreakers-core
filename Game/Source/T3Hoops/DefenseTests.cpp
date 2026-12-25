#include "Match.h"
#include "ShotOpenness.h"
#include "GuardFootwork.inl"
#include "DriveSpace.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace LockdownFixture
{
// Handler 0 against the on-ball guard First(1), with the off-ball rival
// First(1)+1 behind the play. Size 3 casts the default athletes in those roles
// (Val handles, Mina off the ball, Camille guards, Amara behind) and parks
// the extra trio players, Ishani and Sina, out of the play. Returns the guard.
int Set(FMatch& M,int Size=2)
{
    static const FName Trio[]={"val_kovacs","mina_takahashi","ishani_menon","camille_laurent","amara_okafor","sina_taufa"};
    M.Start(-1,119,Size==3 ? Trio : nullptr,0,false,FString(),Size);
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
    if (Size==3)
    {
        M.A[2].P={-9,-5};
        M.A[Guard+2].P={-9,5};
    }
    return Guard;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrapReachTest,"T3.Defense.TrapReach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrapReachTest::RunTest(const FString&)
{
    for (int Size:{2,3})
    {
        FMatch M;
        const int Lead=LockdownFixture::Set(M,Size), Helper=Lead+1;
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
        TestEqual(TEXT("Earlier AI helper only in late 3v3"),M.TrapContact(Helper),Size==3);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContainmentRulesTest,"T3.Defense.Containment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FContainmentRulesTest::RunTest(const FString&)
{
    FMatch M;
    LockdownFixture::Set(M);
    auto& H=M.A[0];
    auto& D=M.A[2];
    TestEqual(TEXT("Set mark"),M.ContainingDefender(0),2);
    TestFalse(TEXT("Other handler"),M.IsContained(1));
    D.Stance=0;
    TestFalse(TEXT("No stance"),M.IsContained(0));
    D.Stance=.1f;
    D.P={-1,0};
    D.Face={1,0};
    TestFalse(TEXT("Trailing"),M.IsContained(0));
    D.P={.5,.9};
    D.Face=-D.P.GetSafeNormal();
    TestFalse(TEXT("Outside drive line"),M.IsContained(0));
    D.P={1,0};
    D.Face={1,0};
    TestFalse(TEXT("Wrong facing"),M.IsContained(0));
    D.Face={-1,0};
    for (auto* Flag : {&D.Air,&D.Lock,&D.Whiff,&D.Landing,&D.Stun,&D.Down})
    {
        *Flag=.1f;
        TestFalse(TEXT("Recovering or airborne"),M.IsContained(0));
        *Flag=0;
    }
    D.Broken=true;
    TestFalse(TEXT("Beaten"),M.IsContained(0));
    D.Broken=false;
    D.Bite.Clip="Bite";
    TestFalse(TEXT("Bite"),M.IsContained(0));
    D.Bite={};
    H.Velocity={4,0};
    TestFalse(TEXT("Still driving"),M.IsContained(0));
    H.PoseTime=.1f;
    for (auto Name : {"Cutoff_Decel","BallProtect_L","BallProtect_R"})
    {
        H.Pose=Name;
        TestTrue(TEXT("Cutoff or protect"),M.IsContained(0));
    }
    H.PoseTime=0;
    H.Velocity={};
    D.P.X=1.21;
    TestFalse(TEXT("Outside entry"),M.IsContained(0));
    D.P.X=1.2;
    M.RefreshDefense(0);
    D.P.X=1.75;
    TestTrue(TEXT("Hold during withdrawal"),M.IsContained(0));
    D.P.X=1.81;
    M.RefreshDefense(0);
    TestFalse(TEXT("Back out"),M.IsContained(0));
    D.P.X=1;
    M.T.MinMake=-100;
    M.T.MaxMake=200;
    auto Grade=[&](){return M.Grade(0,H.P,EFinish::Jumper,M.ShotTarget(0),0,false,false).Pct;};
    const float Smother=Grade();
    D.Stance=0;
    // Containment folds into the graded curve as a 1.4 team contest (22 x 1.4).
    TestTrue(TEXT("Containment contest"),FMath::IsNearlyEqual(Grade()-Smother,ShotOpenness::ContestPct*ShotOpenness::ContainedTeam,.001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDefenseMoveTest,"T3.Defense.BlowBy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDefenseMoveTest::RunTest(const FString&)
{
    FMatch M;
    LockdownFixture::Set(M);
    auto& H=M.A[0];
    H.Fuel=20;
    TestTrue(TEXT("Exact price accepted"),M.CanBlowBy(0));
    for (int Fuel : {19,20,21})
    {
        auto Trial=M;
        auto& P=Trial.A[0];
        Trial.A[2].Fuel=Fuel;
        FCommands C;
        C.Turbo=true;
        C.Flick={0,1};
        Trial.Act(0,C,1.f/60);
        TestEqual(TEXT("Paid once"),P.Fuel,0.f);
        TestFalse(TEXT("Escaped"),Trial.IsContained(0));
        TestEqual(TEXT("Standard handling"),Trial.FumbleMultiplier(0),1.f);
        TestEqual(TEXT("Standard exposure"),Trial.PokeMultiplier(0),1.f);
        TestEqual(TEXT("Strict pre-payment comparison"),P.Read.Resolved,Fuel>20);
        const auto& Track=Trial.MoveTiming(P.MoveClip);
        const auto End=Track.FumbleS+Trial.DefenseRules.BurstS;
        auto Delta=Trial.HandleDelta(P,Track.FumbleS,End);
        P.GuardState.Burst=false;
        TestTrue(TEXT("Short exit burst"),(Delta-Trial.HandleDelta(P,Track.FumbleS,End)).Size()>.5);
        Trial.Basics=true;
        Trial.Odds=100;
        TestEqual(TEXT("Normal bite resolver unless attached"),Trial.ResolveRead(0),Fuel<=20);
    }
    for (int8 Spin : {-1,1})
    {
        auto Trial=M;
        Trial.StartCross(0,{},false,false,Spin,true);
        auto& P=Trial.A[0];
        const auto& Rules=Trial.DefenseRules;
        const float Pivot=(Spin>0 ? Rules.SpinPlantCW : Rules.SpinPlantCCW)*Trial.T.HandleMoveTimeScale/Rules.SpinHz;
        const V2 Planted=Trial.HandleDelta(P,0,Pivot);
        const V2 Exit=Trial.HandleDelta(P,Pivot,Pivot+Rules.BurstS);
        P.GuardState.Burst=false;
        TestTrue(TEXT("Spin keeps pivot planted"),Planted.Equals(Trial.HandleDelta(P,0,Pivot)));
        TestTrue(TEXT("Spin bursts after pivot"),(Exit-Trial.HandleDelta(P,Pivot,Pivot+Rules.BurstS)).Size()>.5);
    }
    H.Fuel=19;
    M.StartCross(0,{0,1},false,false,0,true);
    TestEqual(TEXT("No partial debit"),H.Fuel,19.f);
    TestEqual(TEXT("Pressure fumble"),M.FumbleMultiplier(0),2.5f);
    TestEqual(TEXT("Pressure exposure"),M.PokeMultiplier(0),1.5f);
    H.MoveClip="OB_Quick_L";
    const auto& Profile=M.MoveTiming(H.MoveClip);
    H.CrossAge=Profile.FirstExposureSEnd+.25f*(Profile.FirstExposureSEnd-Profile.FirstExposureSStart);
    TestTrue(TEXT("Wider contact window"),M.Window(0));
    H.Repeat=true;
    H.CrossAge=Profile.RepeatExposureSEnd+.25f*(Profile.RepeatExposureSEnd-Profile.RepeatExposureSStart);
    TestTrue(TEXT("Wider repeat window"),M.Wide(0));
    // Force a draw between the base and multiplied chance without changing the RNG stream.
    auto Normal=M;
    Normal.A[0].GuardState.Pressured=false;
    auto Pressured=M;
    auto Draw=M.HandleRolls;
    const float BasePct=Draw.FRand()*60.f;
    for (auto* Trial : {&Normal,&Pressured})
        for (auto& Band:Trial->T.HandleBands) Band.StartPct=Band.EndPct=BasePct;
    TestFalse(TEXT("Standard roll survives"),Normal.RollHandle(0,0,Profile.FumbleS));
    TestTrue(TEXT("Same roll fumbles under pressure"),Pressured.RollHandle(0,0,Profile.FumbleS));
    H.CurtainChain=true;
    TestFalse(TEXT("Chain poke immunity"),M.Window(0));
    TestEqual(TEXT("No extra chain risk"),M.FumbleMultiplier(0),1.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockdownControlTest,"T3.Defense.Lockdown",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLockdownControlTest::RunTest(const FString&)
{
    FMatch M;
    LockdownFixture::Set(M);
    int Starts=0,Ends=0,Locks=0,Unlocks=0;
    M.OnContainmentStarted.AddLambda([&](int,int){++Starts;});
    M.OnContainmentEnded.AddLambda([&](int,int){++Ends;});
    M.OnLockdownStarted.AddLambda([&](int,int){++Locks;});
    M.OnLockdownEnded.AddLambda([&](int,int){++Unlocks;});
    auto& D=M.A[2];
    D.Fuel=30;
    auto Input=[&](V2 Stick,bool Turbo=true)
    {
        FCommands C;
        C.Move=Stick;
        C.Turbo=Turbo;
        C.Jump=C.Reach=true;
        M.AssistLockdown(2,C,true);
        D.Stance=C.Stance ? .1f : 0;
        return C;
    };
    D.P.X=2.51;
    TestTrue(TEXT("Out of range sprint"),Input({-1,0}).Turbo && !M.IsLockedDown(2));
    D.P.X=2.5;
    auto C=Input({});
    TestTrue(TEXT("Lock at range boundary on first frame and keep actions"),M.IsLockedDown(2) && C.Stance && C.Move.X<0 &&
        C.Reach && C.Jump && D.Face.X<0);
    Input({});
    TestEqual(TEXT("Closeout once"),D.Fuel,24.f);
    D.P.X=1;
    TestTrue(TEXT("Shade"),Input({0,1}).Move.Y>Input({0,-1}).Move.Y);
    TestTrue(TEXT("Drop off"),Input({.6,0}).Move.X>0);
    Input({1,0});
    TestFalse(TEXT("Hard away"),M.IsLockedDown(2));
    Input({});
    Input({},false);
    TestFalse(TEXT("Button up"),M.IsLockedDown(2));
    Input({});
    M.RefreshDefense(.5f);
    TestEqual(TEXT("8 per second"),D.Fuel,20.f);
    auto Copy=M;
    Copy.A[2].Broken=true;
    Copy.RefreshDefense(0);
    TestFalse(TEXT("Beat releases lock"),Copy.IsLockedDown(2));
    D.Fuel=1;
    M.RefreshDefense(.25f);
    TestTrue(TEXT("Empty release"),!D.Fuel && !M.IsContained(0) && !M.IsLockedDown(2));
    TestTrue(TEXT("Cushion"),Input({}).Move.X>0);
    TestTrue(TEXT("Once per edge, forecasts silent"),Starts==1 && Ends==1 && Locks==3 && Unlocks==3);
    for (double Sign : {-1.,1.})
    {
        M.A[0].P={0,Sign*3};
        TestTrue(TEXT("Near sideline"),M.AngleDirection(0).Y*Sign>0);
        M.A[0].P={M.Rim(0).X-1,Sign*2};
        TestTrue(TEXT("Near baseline"),M.AngleDirection(0).X>0);
    }
    LockdownFixture::Set(M);
    FCommands AI;
    AI.Stance=AI.Turbo=true;
    M.AssistLockdown(2,AI,false);
    TestTrue(TEXT("Shared assist and redirection"),M.IsLockedDown(2) && M.AngleDrive(0,{4,0}).Y>0);
    TestEqual(TEXT("Stance take"),M.DefenseClip(2),M.DefenseRules.Def_Stance_Idle);
    D.GuardState.Shade=1;
    D.Velocity=D.Face;
    TestTrue(TEXT("Follow retreat without holding both feet"),M.DefenseClip(2).IsNone());
    D.Velocity={};
    TestEqual(TEXT("Show after settling"),M.DefenseClip(2),M.DefenseRules.Def_AngleShow_R);
    M.A[0].Velocity={4,0};
    D.P.X=2.9;
    M.HandlerReaction(0,{1,0},M.A[0].Velocity,1.f/60);
    TestEqual(TEXT("Handler take"),M.DefenseClip(0),M.DefenseRules.Cutoff_Decel);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHandlerMotionTest,"T3.Defense.HandlerMotion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHandlerMotionTest::RunTest(const FString&)
{
    FMatch M;
    const int Guard=LockdownFixture::Set(M,3);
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

    LockdownFixture::Set(M,3);
    D.P={1.5,0};
    TestTrue(TEXT("Retreat at boundary"),M.HandlerReaction(0,{-1,0},{},.1f));
    TestEqual(TEXT("Right hand retreat"),M.DefenseClip(0),R.RetreatDribble);
    M.HandlerReaction(0,{-1,0},{},2);
    TestTrue(TEXT("Reset distance"),P.P.Equals(V2(-.92,-.1),.001));
    for (bool Left : {true,false})
    for (bool Probe : {true,false})
    {
        LockdownFixture::Set(M,3);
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
    LockdownFixture::Set(M,3);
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
    LockdownFixture::Set(M,3);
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardStrideTest,"T3.Defense.Stride",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGuardStrideTest::RunTest(const FString&)
{
    FMatch M;
    const int Guard=LockdownFixture::Set(M,3);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTurnRunTest,"T3.Defense.TurnAndRun",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTurnRunTest::RunTest(const FString&)
{
    FMatch M;
    LockdownFixture::Set(M);
    auto& D=M.A[2];
    auto& H=M.A[0];
    auto& G=D.GuardState;
    constexpr float Dt=1.f/60;
    auto Input=[&]()
    {
        FCommands C;
        C.Turbo=true;
        C.Stance=true;
        M.AssistLockdown(2,C,false);
        D.Stance=C.Stance ? D.Stance+Dt : 0;
        return C;
    };
    Input();
    M.RefreshDefense(0);
    TestTrue(TEXT("Start attached"),M.IsLockedDown(2) && M.IsContained(0));
    H.Fuel=30;
    D.Fuel=40;
    M.StartCross(0,{0,1},false,false,0,true);
    TestTrue(TEXT("Higher-turbo read survives blow-by"),H.Read.Resolved && !M.IsContained(0));
    TestEqual(TEXT("Winning the jam requires recovery"),D.Lock,M.BowlRules.JamRecoveryS);
    // This drill advances only the guard input, so expire the match clock's recovery first.
    DefensiveContact::Tick(M,D.Lock);
    D.Lock=0;
    H.P.Y+=.25;
    TestTrue(TEXT("Stay in stance for reachable shade"),Input().Stance);
    H.P.Y+=1.3;
    auto Run=Input();
    TestTrue(TEXT("Excess lag opens real window"),G.RunTarget==0 && !Run.Stance &&
        !D.Stance && !M.IsLockedDown(2) && !M.IsContained(0));
    H.Cancel();
    D.P=H.P+V2(-.25,0);
    TestFalse(TEXT("Behind cannot re-stance even at low speed"),Input().Stance);
    D.P=M.LockdownSpot(2);
    D.Velocity={0,4};
    TestFalse(TEXT("Brake before re-stance"),Input().Stance);
    D.Velocity={};
    TestTrue(TEXT("No timer once back in front"),Input().Stance && M.IsLockedDown(2) && M.IsContained(0));
    D.P=H.P+V2(-.5,1);
    bool Ran=false;
    for (int K=0;K<120;++K)
    {
        D.Prev=D.P;
        // Match::Step turns the hips toward the pursuit velocity before AssistLockdown.
        if (G.RunTarget==0 && !D.Velocity.IsNearlyZero()) M.Turn(D,D.P+D.Velocity,Dt);
        const auto C=Input();
        if (C.Stance) break;
        TestFalse(TEXT("Pursuit never contains"),M.IsContained(0) || M.IsLockedDown(2));
        M.Act(2,C,Dt);
        Ran|=D.Sprinting && D.Velocity.Size()>M.DefenseRules.ShuffleCapMps;
        M.RefreshDefense(Dt);
    }
    TestTrue(TEXT("Run locomotion catches and re-sets"),Ran && G.RunTarget<0 && M.IsLockedDown(2));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShadeTest,"T3.Defense.Shade",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FShadeTest::RunTest(const FString&)
{
    FMatch M;
    LockdownFixture::Set(M);
    auto& H=M.A[0];
    auto& D=M.A[2];
    H.P.Y=D.P.Y=2.;
    D.P=H.P+(M.Rim(0)-H.P).GetSafeNormal();
    const V2 Out=M.AngleDirection(0);
    H.Velocity=-Out*3.;
    auto Assist=[&](V2 Stick,bool Turbo=false,bool Human=true)
    {
        FCommands C;
        C.Move=Stick;
        C.Turbo=Turbo;
        M.AssistLockdown(2,C,Human);
        return C.Move;
    };
    M.Data[2].Pace=M.Data[2].Steal=55;
    const double Weak=Assist({}).Size();
    M.Data[2].Pace=M.Data[2].Steal=90;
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
    TestTrue(TEXT("Pick breaks follow"),Assist({},true).IsNearlyZero() && !M.IsLockedDown(2));
    D.Bowl.ScreenLeft=0;
    D.Broken=true;
    TestTrue(TEXT("No recenter while beaten"),Assist({}).IsNearlyZero());
    D.Broken=false;
    H.TargetMark=2;
    H.CrossAge=.1f;
    H.GuardState.Burst=true;
    M.Data[0].Handle=99;
    TestTrue(TEXT("Handle burst breaks attachment"),Assist({},true).IsNearlyZero());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDriveSpaceTest,"T3.Defense.DriveSpace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDriveSpaceTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,true,FString(),3);
    M.Gain(0);
    M.Live=10;
    M.Transition=-100;
    M.LocalTeams=true;
    M.Cpu[0]=true;
    M.A[0].P={};
    auto& N=M.Plans[0];
    N={};
    N.Id=M.Id;
    N.Phase=M.Phase;
    N.Selected=M.Selected;
    N.Owner=0;
    N.Urgent=true;
    N.AdvantageUntil=M.Live+1;
    for (auto& Q:N.Seen) Q.P={-4,0};
    auto& Mark=N.Seen[0];
    const V2 Step(4,0);
    auto Brake=[&](){ return HoopsAI::DriveNeedsBrake(M,0,Step); };
    Mark.P={M.T.Gap+.1,0};
    TestTrue(TEXT("Brake for a slow helper on the catch"),Brake());
    Mark.Velocity={0,2};
    Mark.P.Y=-2*M.T.Decision.PerceptionS;
    TestFalse(TEXT("No speculative stop against a runner"),Brake());
    Mark.Stance=M.T.PlantTime;
    TestTrue(TEXT("A sliding stance can seal an advantage drive"),Brake());
    Mark.Broken=true;
    TestFalse(TEXT("Beat remains live"),Brake());
    Mark.Broken=false;
    M.Cpu[0]=false;
    TestFalse(TEXT("Manual drive untouched"),Brake());
    M.Cpu[0]=true;
    M.Transition=M.Live;
    TestFalse(TEXT("Transition outlet retains urgency"),Brake());
    M.Transition=-100;
    Mark.P.Y+=2*M.T.Gap;
    TestFalse(TEXT("Keep an open shoulder"),Brake());
    Mark.P={-M.T.Gap,0};
    TestFalse(TEXT("No brake for a trail"),Brake());
    Mark.P={M.T.Gap+.1,0};
    Mark.Velocity={};
    N.Id=-1;
    TestFalse(TEXT("Ignore a stale assignment"),Brake());

    auto& Spacer=M.A[1];
    Spacer.P={0,2};
    Spacer.Hot=false;
    Spacer.Fuel=1;
    Spacer.Route=ERoute::Space;
    auto& Route=M.Plans[1];
    Route={};
    Route.Id=M.Id;
    Route.Owner=M.Owner;
    Route.Phase=M.Phase;
    Route.Selected=M.Selected;
    Route.Run=true;
    Route.Target={5,2};
    TestFalse(TEXT("Space without burning the last refill"),M.Steer(1,1.f/60).Turbo);
    Route.Urgent=true;
    Spacer.Route=ERoute::Backdoor;
    TestTrue(TEXT("An urgent cut still sprints"),M.Steer(1,1.f/60).Turbo);
    Route.Urgent=false;
    Spacer.Route=ERoute::Space;
    const auto& Rules=M.DefenseRules;
    Spacer.Fuel=Rules.CloseoutCost+Rules.LockReserveS*Rules.DrainPerS;
    TestFalse(TEXT("Routine spacing preserves a paid pickup"),M.Steer(1,1.f/60).Turbo);

    Spacer.P={6,2};
    Route.Target={0,2};
    Spacer.Fuel=Rules.CloseoutCost+Rules.LockBankS*Rules.DrainPerS+1;
    TestFalse(TEXT("A deep spacer saves the return sprint"),M.Steer(1,1.f/60).Turbo);
    // The on-ball stopper steps up only after a second defender has the rim.
    for (int Side:{0,1})
    {
        M.Start(-1,119,nullptr,180,true,FString(),3);
        const int H=M.First(Side), D=M.First(1-Side);
        M.Gain(H);
        M.Live=12;
        M.Clock=12;
        auto& Call=M.Audit.Trio;
        Call.Id=M.Id;
        Call.Handler=H;
        Call.Stopper=D;
        Call.Protector=D+1;
        Call.Retreating=true;
        const V2 Rim=M.Rim(Side), In=Rim.GetSafeNormal();
        const double Arc=M.ThreeLine();
        M.A[H].P=Rim-In*(Arc+M.DefenseRules.EngageM+1.);
        auto& Guard=M.A[D];
        Guard.Mark=H;
        Guard.Meter=0;
        Guard.P=Rim-In*M.DunkLimits.RimAttackM;
        auto& Plan=M.Plans[D];
        auto Read=[&]()
        {
            Plan={};
            Plan.Id=M.Id;
            Plan.Owner=H;
            Plan.Selected=M.Selected;
            Plan.Phase=M.Phase;
            HoopsAI::Guard(M,HoopsAI::FPlanRead(M,D),1.f/60);
            return V2::Distance(Plan.Target,Rim);
        };
        M.A[D+1].P=M.A[H].P;
        const double Deep=Read();
        M.A[D+1].P=Rim-In*(.5*M.DunkLimits.RimAttackM);
        Guard.Fuel=0;
        const double Pickup=Read();
        TestTrue(TEXT("Protected stopper meets the advance at the arc"),
            Deep<Pickup && FMath::IsNearlyEqual(Pickup,Arc,.001));
        Guard.Fuel=M.T.MaxTurbo;
        const double High=Read();
        TestTrue(TEXT("Funded point meets the ball at scoring range behind rim cover"),
            High>Pickup && FMath::IsNearlyEqual(High,double(M.DefenseRules.ScoringRangeM),.001));
        const V2 At=M.A[H].P;
        M.A[H].P=Rim-In*(Rim.Size()+M.DefenseRules.EngageM+1.);
        const double Meet=Read();
        const auto Approach=M.Steer(D,1.f/60);
        TestTrue(TEXT("Covered stopper walks up to half court with a funded press"),
            FMath::IsNearlyEqual(Meet,Rim.Size(),.001) && !Approach.Turbo && (Approach.Move|In)<0);
        Call.SprintSeenAt=M.Live-1;
        TestTrue(TEXT("Visible transition sprint still matched"),M.Steer(D,1.f/60).Turbo);
        Call.SprintSeenAt=-1;
        Guard.Fuel=M.DefenseRules.CloseoutCost+M.DefenseRules.DrainPerS*M.DefenseRules.LockReserveS;
        TestTrue(TEXT("Partial bank meets at scoring range"),FMath::IsNearlyEqual(Read(),High,.001));
        Guard.Fuel=M.T.MaxTurbo;
        M.A[H].P=At;
        M.A[D+1].Stun=1;
        TestTrue(TEXT("An unavailable anchor cancels the step up"),FMath::IsNearlyEqual(Read(),Deep,.001));
        M.A[D+1].Stun=0;
        Guard.P=M.A[H].P-In;
        TestTrue(TEXT("Lost hip still requires recovery"),FMath::IsNearlyEqual(Read(),Deep,.001));
        Guard.P=M.A[H].P+In;
        Guard.Face=In;
        Guard.Fuel=M.T.MaxTurbo;
        M.DefenseRules.LockBaseChance=1;
        Read();
        auto C=M.Steer(D,1.f/60);
        TestTrue(TEXT("Protected pickup asks for ordinary paid pressure"),C.Turbo && C.Stance);
        const float Before=Guard.Fuel;
        M.AssistLockdown(D,C,false);
        M.RefreshDefense(1.f/60);
        TestTrue(TEXT("Actual lock drains turbo"),M.IsLockedDown(D) && Guard.Fuel<Before);
        UE_LOG(LogTemp,Display,TEXT("LOCKPICKUP size=3 side=%d deep=%.3f arc=%.3f debit=%.3f"),
            Side,Deep,Pickup,Before-Guard.Fuel);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFramePressureTest,"T3.Defense.FramePressure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFramePressureTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,true,FString(),3);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockMotorTest,"T3.Defense.LockMotor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLockMotorTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    double Peak[2]={},First[2]={};
    for (int Paid:{0,1})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,true,FString(),3);
        M.Gain(0);
        M.Live=2;
        M.A[0].P={0,0};
        M.A[0].Mark=3;
        auto& D=M.A[3];
        D.P={1,0};
        D.Face={-1,0};
        D.Mark=0;
        D.Fuel=80;
        FCommands C;
        if (Paid)
        {
            C.Stance=C.Turbo=true;
            M.AssistLockdown(3,C,false);
            auto& Plan=M.Plans[3];
            Plan={};
            Plan.Id=M.Id;
            Plan.Owner=0;
            Plan.Phase=M.Phase;
            Plan.Selected=M.Selected;
            D.Fuel=1;
            TestTrue(TEXT("RT survives an ordinary replan"),M.Steer(3,Dt).Turbo);
            D.GuardState.Handler=-1;
            M.DefenseRules.LockBaseChance=1;
            Plan.PressureAssist=true;
            TestFalse(TEXT("Do not buy a new lock on a fractional refill"),M.Steer(3,Dt).Turbo);
            D.Rest=0;
            D.Hot=false;
            const float Reserve=M.DefenseRules.LockReserveS*M.DefenseRules.DrainPerS;
            FCommands Manual;
            Manual.Stance=true;
            M.AssistLockdown(3,Manual,true);
            TestTrue(TEXT("Manual stance remains available"),Manual.Stance);
            for (int Frame=0; Frame<60 && D.Fuel<Reserve; ++Frame)
            {
                C=M.Steer(3,Dt);
                M.AssistLockdown(3,C,false);
                D.Stance=C.Stance ? Dt : 0;
                M.RefreshDefense(Dt);
                M.RecoverTurbo(D,Dt);
            }
            TestTrue(TEXT("Passive containment cannot recycle fractional refills"),D.Fuel>=Reserve && !D.Rest);
            C=M.Steer(3,Dt);
            M.AssistLockdown(3,C,false);
            TestTrue(TEXT("Recharged guard can press again"),M.IsLockedDown(3));
            D.Fuel=80;
        }
        // Identical full lateral motor demand, after input mapping. The
        // handler tracks parallel so neither trial can hit a collision.
        C={};
        C.Stance=true;
        C.Move={0,1};
        for (int K=0;K<60;++K)
        {
            M.A[0].P.Y=D.P.Y;
            D.Prev=D.P;
            D.Face={-1,0};
            D.Stance+=Dt;
            M.Act(3,C,Dt);
            if (!K) First[Paid]=D.Velocity.Y/Dt;
            Peak[Paid]=FMath::Max(Peak[Paid],D.Velocity.Y);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("LOCKMOTOR manual=%.3f paid=%.3f accel=%.3f paidAccel=%.3f"),
        Peak[0],Peak[1],First[0],First[1]);
    TestTrue(TEXT("Paid speed boost"),Peak[1]>=Peak[0]*1.15 && Peak[1]<=Peak[0]*1.25);
    TestTrue(TEXT("Paid acceleration boost"),First[1]>=First[0]*1.15 && First[1]<=First[0]*1.25);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrackingDrill,"T3.Defense.PacedTracking",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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
            M.Start(-1,119,nullptr,0,false,FString(),3);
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
#endif
