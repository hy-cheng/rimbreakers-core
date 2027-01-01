#include "Match.h"
#include "Scouting.h"
#include "PassBoundary.h"
#include "fixture.h"

namespace PassPressureFixture
{
static void SetUp(FMatch& M)
{
    M.Start(0,97,nullptr,180,false);
    M.Gain(0);
    M.Live=3;
    for (int I:M.Players())
    {
        auto& P=M.A[I];
        P.Cancel();
        P.P=P.Prev={-6.,double(I)};
        P.Velocity={};
        P.Face={-1,0};
    }
    M.A[0].P=M.A[0].Prev=M.Ball={};
    M.A[0].Face={1,0};
    M.A[1].P=M.A[1].Prev={6,0};
    M.Data[0].ReplacesMove="Chest:Pass";
    M.Data[4].Steal=95;
    M.A[4].P=M.A[4].Prev={1,0};
}
}

CORE_TEST(FPassTransfer, "T3.Trio.PassPressure.Transfer")
bool FPassTransfer::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (bool Manual:{false,true})
    for (int Angle:{0,50,170})
    for (int Press:{1,4,6,18})
    {
        FMatch M;
        PassPressureFixture::SetUp(M);
        M.Selected=Manual ? 0 : -1;
        M.Passer=2;
        M.A[4].P=M.A[4].Prev={-6,4};
        M.A[0].Face=V2(1,0).GetRotated(Angle);
        int Release=-1;
        for (int Tick=Press; Tick<=Press+8; ++Tick)
        {
            // The input edge is present for just one tick. Turn and secure
            // concurrently, even if the target is already straight ahead.
            M.A[0].Caught=Tick*Dt;
            FCommands C;
            C.Pass=Tick==Press;
            C.PassTarget=C.Pass ? 1 : 2;
            M.Act(0,C,Dt);
            TestEqual(TEXT("First input locks the target"),M.PassReceiver,1);
            if (M.Phase==EPlay::Pass) { Release=Tick; break; }
            TestTrue(TEXT("One uninterrupted transfer"),M.Owner==0 && M.A[0].Throw.Left>0);
        }
        TestTrue(TEXT("Catch must finish before the next release"),Release>=6);
        TestTrue(TEXT("The turn consumes the transfer time too"),Release<=Press+5);
        if (!Angle) TestEqual(TEXT("An aligned feed only waits out the catch"),Release,FMath::Max(Press,6));
    }
    // A pickup, steal, loose recovery or authored lob must not acquire
    // the ordinary teammate catch timer. Check the actual release edge.
    for (int Passer:{-1,0,2,3})
    for (bool Lob:{false,true})
    for (bool Enabled:{false,true})
    {
        FMatch M;
        PassPressureFixture::SetUp(M);
        M.Selected=0;
        M.Passer=Passer;
        M.A[0].Caught=Dt;
        M.A[4].P=M.A[4].Prev={-6,4};
        if (!Enabled) M.PassFacing.SecureS=0;
        FCommands C;
        C.Pass=true;
        C.PassTarget=1;
        C.Lob=C.PlainLob=Lob;
        M.Act(0,C,Dt);
        TestEqual(TEXT("Only a fresh teammate transfer waits"),M.Phase==EPlay::Pass,
            Passer!=2 || Lob || !Enabled);
    }
    return true;
}

CORE_TEST(FPassPressureTouch, "T3.Trio.PassPressure.Touch")
bool FPassPressureTouch::RunTest(const FString&)
{
    FMatch Base;
    PassPressureFixture::SetUp(Base);
    // Same placement stream, receiver six metres away, one stationary
    // lockdown guard at the normal .78 m depth. Mirror the outlet.
    for (int Angle:{0,15,-30,30,-45,45,90,180})
    {
        int Tips=0,Catches=0;
        for (int N=0; N<128; ++N)
        {
            FMatch Tst=Base;
            Tst.Selected=-1;
            auto& Guard=Tst.A[4];
            Guard.P=Guard.Prev={.78,0};
            Guard.GuardState.Handler=0;
            Guard.GuardState.RunTarget=-1;
            Guard.Fuel=Tst.T.MaxTurbo;
            Guard.Palm=1;
            Tst.A[1].P=Tst.A[1].Prev=V2(6,0).GetRotated(Angle);
            TestTrue(TEXT("Lock engaged"),Tst.IsLockedDown(4));
            Tst.PassRolls.Initialize(N);
            Tst.BeginPass(0,false,{},1);
            const auto& Lane=Tst.ReleaseLane;
            if (!N)
            {
                const float Reach=Tst.PickReach(0,4,false);
                TestTrue(TEXT("Committed hands still get full reach"),
                    Lane.Radius(4,Reach,true)<Reach && Lane.Radius(4,Reach,true,true)==Reach);
                TestTrue(TEXT("Outlet never guarantees perfect placement"),Lane.ErrorChance>0);
            }
            for (int K=0; K<90 && Tst.Phase==EPlay::Pass; ++K) Tst.Travel(1.f/60);
            Tips+=Guard.PassHandS>0;
            Catches+=Tst.Owner==1;
        }
        if (Angle==0 || Angle==15)
            TestTrue(TEXT("Throwing directly at the guard remains dangerous"),Tips>110);
        else
            TestTrue(TEXT("Wide outlets beat a held palm"),Tips<24 && Catches>100);

    }
    {
        const auto Lane=Base.ReadRelease(0,Base.A[1].P);
        const float Reach=Base.PickReach(0,4,false);
        TestTrue(TEXT("An idle close defender only obstructs the body lane"),
            Lane.Radius(4,Reach,false)<=.33f && Lane.Radius(4,Reach,true)==Reach);
        TestEqual(TEXT("Downcourt interception reach is preserved"),Lane.Radius(5,Reach,false),Reach);
    }
    {
        auto D=Base.A[4];
        D.Reach=Base.T.Poke;
        TestTrue(TEXT("Poke startup retains normal reach"),Base.ReadPassHand(D).Eligible && !Base.ReadPassHand(D).Active);
        D.Reach=0;
        D.Swipe=Base.SwipeStart*.5f;
        TestTrue(TEXT("Swipe startup remains eligible"),Base.ReadPassHand(D).Eligible && !Base.ReadPassHand(D).Swipe);
        HoopsAI::Project(Base,4,D,Base.SwipeStart*.6f);
        TestTrue(TEXT("Projected swipe reaches active frames"),Base.ReadPassHand(D).Swipe);
        D.Swipe=.2501f;
        TestTrue(TEXT("Last active frame inclusive"),Base.ReadPassHand(D).Swipe);
        D.Swipe=.2505f;
        TestTrue(TEXT("Tail has normal reach"),Base.ReadPassHand(D).Eligible && !Base.ReadPassHand(D).Swipe);
        HoopsAI::Project(Base,4,D,.01f);
        TestTrue(TEXT("Forecast serves the missed swipe lock"),!D.Swipe && D.Lock>0 && !Base.ReadPassHand(D).Eligible);
    }
    for (bool Forward:{false,true})
    for (int Hand:{0,1,2})
    {
        const bool Active=Hand!=0;
        FMatch M=Base;
        M.A[0].ForwardRig=Forward;
        auto& D=M.A[4];
        D.Palm=Hand==1 ? 1.f : 0.f;
        if (Hand==2) D.Reach=M.T.Poke*.4f;
        M.BeginPass(0,false,{},1);
        TestTrue(TEXT("Release clears body"),M.ReleaseLane.Close(4) && M.Origin.Size()>.3);
        M.Travel(1.f/60);
        TestTrue(TEXT("No first tick award"),M.Phase==EPlay::Pass);
        M.Travel(M.Duration-1.f/60);
        TestFalse(TEXT("Point guard cannot secure release"),M.Owner==4);
        TestEqual(TEXT("No steal credit for a touch"),M.BoxScore[4].Steals,0);
        if (Active)
        {
            if (!TestTrue(TEXT("Timed hand sends ball loose"),M.Spill.Active() && M.Phase==EPlay::Loose)) return false;
            TestTrue(TEXT("Hand pose and energy loss"),D.PassHandS>0 && M.Spill.Velocity.Size()<M.PassRate);
            TestTrue(TEXT("Poke and palm tips share the race cap"),M.Spill.Footrace && M.Spill.Velocity.Size2D()<=4.201);
            const V2 Contact=M.Ball;
            M.Travel(.04f);
            TestTrue(TEXT("Moves away before either side can claim it"),M.Phase==EPlay::Loose && M.Ball!=Contact);
        }
    }
    // First hand contact, not the defender's centre, must clear two metres.
    Base.A[4].P=Base.A[4].Prev={4,0};
    Base.BeginPass(0,false,{},1);
    Base.Travel(Base.Duration);
    TestTrue(TEXT("Lane defender still intercepts"),Base.Owner==4 && Base.BoxScore[4].Steals==1);
    return true;
}

CORE_TEST(FPassPressureErrors, "T3.Trio.PassPressure.Errors")
bool FPassPressureErrors::RunTest(const FString&)
{
    FMatch M;
    PassPressureFixture::SetUp(M);
    auto& D=M.A[4];
    D.P=D.Prev={0,1};
    D.Face={0,1};
    TestEqual(TEXT("Facing away"),M.ReadRelease(0,M.A[1].P).ErrorChance,0.f);
    D.Face={0,-1};
    const auto Single=M.ReadRelease(0,M.A[1].P);
    {
        FMatch Release=M;
        Release.A[4].Fuel=Release.T.MaxTurbo;
        Release.A[4].GuardState.Handler=0;
        Release.A[4].GuardState.RunTarget=-1;
        Release.Phase=EPlay::Dunk;
        Release.A[0].Finish=EFinish::Power;
        Release.Duration=1;
        Release.Elapsed=.3f;
        FCommands C;
        C.Pass=true;
        C.PassTarget=1;
        TestTrue(TEXT("Dunk winds up in carry"),Release.TryJumpPass(0,C) && Release.Phase==EPlay::Carry);
        const auto Expected=Release.ReadRelease(0,Release.A[1].P);
        Release.Travel(Release.JumpPassReleaseS());
        TestTrue(TEXT("Lockdown survives cancellation"),Expected.ErrorChance>Single.ErrorChance &&
            Release.ReleaseLane.ErrorChance==Expected.ErrorChance);
    }
    M.A[3].P=M.A[3].Prev={0,-1};
    M.A[3].Face={0,1};
    const auto Double=M.ReadRelease(0,M.A[1].P);
    TestTrue(TEXT("Double increases hurried misses"),Single.ErrorChance>0 && Double.ErrorChance>Single.ErrorChance);
    TestTrue(TEXT("Guard and timing affect first contact"),
        Double.Earliest(4,90,false,.4f)<Double.Earliest(4,40,false,.4f) &&
        Double.Earliest(4,90,true,.4f)<Double.Earliest(4,90,false,.4f));
    bool Reach=false, Loose=false;
    // Exercise the independent placement stream without playing any fixtures.
    for (int N=0; N<128 && !(Reach && Loose); ++N)
    {
        FMatch Trial=M;
        Trial.PassRolls.Initialize(N);
        // CPU placement errors resolve at the target. Manual catches sweep the lane.
        Trial.Selected=-1;
        Trial.BeginPass(0,false,{},1);
        if (Trial.ReleaseLane.Error.IsNearlyZero()) continue;
        Trial.Travel(Trial.Duration);
        Reach|=Trial.Owner==1 && Trial.A[1].Lock>0;
        Loose|=Trial.Phase==EPlay::Loose && Trial.Spill.Active() && Trial.Last==0;
    }
    TestTrue(TEXT("Catchable and uncatchable errors"),Reach && Loose);
    M.BeginPass(0,false,{},1);
    // Isolate the untouched overthrow from a legal earlier swipe in the double.
    for (int J:M.Opponents(0)) M.A[J].Lock=1;
    M.ReleaseLane.Error={0,1};
    M.Goal={6,M.T.Width*.5+1};
    M.Travel(M.Duration);
    TestTrue(TEXT("Overthrown sideline belongs to defense"),M.Phase==EPlay::Inbound && M.Team==1);
    return true;
}

CORE_TEST(FPassPressureSideline, "T3.Trio.PassPressure.Sideline")
bool FPassPressureSideline::RunTest(const FString&)
{
    FMatch M;
    PassPressureFixture::SetUp(M);
    const V2 Corner(M.T.Length*.5,M.T.Width*.5);
    for (V2 Outward:{V2(0,1),V2(0,-1),V2(1,0),V2(-1,0),V2(1,1)})
    {
        auto& Receiver=M.A[1];
        const V2 Line(Corner.X*Outward.X,Corner.Y*Outward.Y);
        const V2 Dir=Outward.GetSafeNormal();
        Receiver.P=Line;
        Receiver.Velocity=Dir*6.;
        const auto Lead=M.Lead(Receiver);
        int Outside=0;
        for (int K=0;K<100;++K)
        {
            const auto Aim=PassBoundary::PressureTarget(M,Lead,Dir,(K+.5f)/100);
            Outside+=Aim!=M.Bound(Aim);
        }
        TestEqual(TEXT("Only severe errors can cross the line on an outward lead"),Outside,4);

        // Force a covered receiver to drop a fast pass headed for the line.
        // With nobody collecting it, the bobble should stop short of the line.
        FMatch Drop=M;
        Drop.A[1].Velocity={};
        Drop.A[1].P=Drop.A[1].Prev=Line-Dir*3.;
        Drop.A[3].P=Drop.A[3].Prev=Drop.A[1].P+V2(-Dir.Y,Dir.X)*.75;
        Drop.A[3].Lock=1;
        Drop.A[5].P=Drop.A[5].Prev=-Line;
        Drop.A[4].Face={0,-1};
        Drop.A[4].Lock=1;
        Drop.A[0].P=Drop.Ball=Line-Dir*6.;
        Drop.A[4].P=Drop.A[4].Prev=Drop.Ball+V2(0,1);
        Drop.Selected=-1; // Isolate the CPU bobble from manual catches en route.
        Drop.BeginPass(0,false,{},1);
        TestTrue(TEXT("Passer is pressured"),Drop.ReleaseLane.ErrorChance>0);
        Drop.Goal=Line-Dir*2.;
        Drop.ReleaseLane.Error=Drop.Goal-Drop.A[1].P;
        Drop.Duration=float((Drop.Goal-Drop.Origin).Size()/17.25);
        Drop.Travel(Drop.Duration);
        if (!TestTrue(TEXT("Uncatchable ball remains live"),Drop.Spill.Active())) return false;
        const V2 DropPoint=Drop.Ball;
        Drop.Spill.Step(Drop.Ball,Drop.Z,Drop.T.FumbleGravity,3.f);
        TestTrue(TEXT("Unclaimed bobble rolls and stops in play"),Drop.Ball!=DropPoint &&
            Drop.Ball==Drop.Bound(Drop.Ball) && Drop.Spill.Velocity.IsNearlyZero());
    }
    return true;
}

CORE_TEST(FPassPressureRoll, "T3.Trio.PassPressure.Roll")
bool FPassPressureRoll::RunTest(const FString&)
{
    FMatch Base;
    PassPressureFixture::SetUp(Base);
    Base.BeginPass(0,false,{},1);
    Base.Ball={1,0};
    Base.Z=1.2f;
    Base.SpillPass(4,{-1,0},true);
    for (auto& P:Base.A) P.P={-6,-4};
    for (int J:{1,4,5})
    {
        FMatch Claim=Base;
        Claim.Travel(.25f);
        Claim.A[J].P=Claim.Ball;
        Claim.Travel(.01f);
        if (J==4)
            TestTrue(TEXT("Tipper must recover after the swipe"),Claim.Phase==EPlay::Loose);
        else
            TestTrue(TEXT("Other players can win the tip immediately"),Claim.Phase==EPlay::Carry && Claim.Owner==J);
    }
    Base.Travel(.5f);
    TestTrue(TEXT("Free rebound off floor"),Base.Spill.Bounced && Base.Z>.12f && Base.Phase==EPlay::Loose);
    for (int J:{1,4})
    {
        FMatch Claim=Base;
        Claim.A[J].P=Claim.Ball;
        Claim.Travel(.01f);
        TestTrue(TEXT("Either side may recover"),Claim.Owner==J && Claim.Phase==EPlay::Carry);
    }
    Base.Travel(1.f);
    TestTrue(TEXT("Rolling after bounces"),Base.Spill.Velocity.Z==0 && Base.Spill.Velocity.Size2D()>0);
    Base.Travel(2.f);
    TestTrue(TEXT("Friction stops rolling"),Base.Spill.Velocity.IsNearlyZero() && FMath::IsNearlyEqual(Base.Z,.12f));
    return true;
}
