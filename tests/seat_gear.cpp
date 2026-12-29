#include "Match.h"
#include "fixture.h"

namespace {
constexpr float Dt=1.f/60;

void Start(FMatch& M)
{
    M.Start(0,119,nullptr,180,false);
    M.Gain(0);
    M.Live=4;
    for (int I:M.Players())
    {
        auto& P=M.A[I];
        P.Cancel();
        P.P=P.Prev={-6.,double(I)};
        P.Velocity={};
        P.Face={1,0};
    }
    M.A[0].P=M.A[0].Prev=M.Ball={};
    M.A[1].P=M.A[1].Prev={6,0};
}

void Plant(FMatch& M,bool Called)
{
    Start(M);
    auto& S=M.A[2];
    S.P={2,2};
    S.Route=ERoute::Set;
    S.RouteTime=M.T.Partner.ScreenHoldS;
    S.Stationary=1;
    auto& D=M.A[5];
    D.P=S.P+V2(0,M.T.Gap+.01);
    D.Face={0,-1};
    D.Mark=0;
    M.A[0].Mark=5;
    M.Data[2].Power=35;
    M.Data[5].Power=M.Data[5].Steal=95;
    M.Plans[2].CalledPick=Called;
    M.Plans[2].Id=M.Id;
    M.Plans[2].Owner=0;
    M.SeatRules[0].ScreenDownS=1.25f;
    M.SeatRules[0].ScreenPassBonus=.2f;
}

void Post(FMatch& M)
{
    Start(M);
    M.A[0].Post.Active=true;
    M.A[0].Post.Age=.34f;
    M.A[3].P={M.T.Gap+.01,0};
    M.SeatRules[0].PostShoveChance=1;
}
}

CORE_TEST(SeatGear,"Core.Plugins.SeatGear")
bool SeatGear::RunTest(const FString&)
{
    FMatch M;
    Start(M);
    FCommands Step;
    Step.Shoot=Step.ShootHeld=true;
    M.SeatRules[0].ShotMode=5;
    M.SeatRules[0].ShotPower=8;
    M.Act(0,Step,Dt);
    const auto Side=M.A[0].CrossShot.Side;
    const auto Width=M.A[0].CrossShot.Step.Size();
    TestTrue("Random step commits on ordinary shoot",Side!=0 && M.SeatEvents[0].Shot==1);
    Start(M);
    M.SeatRules[0].ShotMode=5;
    M.SeatRules[0].ShotPower=16;
    M.A[0].P={0,Side*(M.T.Width*.5-.15)};
    M.Act(0,Step,Dt);
    TestTrue("Same seed and side, longer step",M.A[0].CrossShot.Side==Side &&
        M.A[0].CrossShot.Step.Size()>Width);
    for (int N=0;N<24 && M.Team==0;++N) M.Act(0,{},Dt);
    TestTrue("A step over the line turns the ball over",M.Team==1 && M.BoundaryReset);
    Start(M);
    const auto Deep=M.Rim(0)-V2(9,0);
    const auto Grade=M.Grade(0,Deep,EFinish::Fade,.4f,9,false);
    M.SeatRules[0].DeepExtraM=.55f;
    const auto Hot=M.Grade(0,Deep,EFinish::Fade,.4f,9,false);
    TestTrue("Range relieves deep penalty without moving the scoring line",Hot.Deep<Grade.Deep && Hot.Points==Grade.Points);
    // Leave headroom below the open layup cap for the full bonus.
    M.Data[0].Finish=25;
    const auto Near=M.Rim(0)-V2(2,0);
    const auto Before=M.Grade(0,Near,EFinish::Lay,0,2,false);
    M.SeatRules[0].CloseBonus=16;
    TestTrue("Close bonus raises finish odds",M.Grade(0,Near,EFinish::Lay,0,2,false).Pct>Before.Pct);
    Plant(M,false);
    M.Sweep(5,{0,-.07},Dt);
    TestTrue("An automatic screen earns neither caller benefit",M.ScreenHit &&
        !M.A[5].LaidOutByScreen() && !M.ProtectedPass(0) && !M.SeatEvents[0].ScreenDown);
    Plant(M,true);
    M.SeatRules[0].ScreenDownS=0;
    M.Sweep(5,{0,-.07},Dt);
    TestFalse("A defender who slips the pick gives no protection",M.ProtectedPass(0));
    Plant(M,true);
    M.SeatRules[0].ScreenDownS=0;
    M.Data[2].Power=M.Data[5].Power=M.Data[5].Steal=70;
    M.A[5].Face={0,1};
    M.Sweep(5,{0,-.07},Dt);
    TestTrue("A successful pick alone earns a pass",M.ProtectedPass(0) && !M.SeatEvents[0].ScreenDown);
    Plant(M,true);
    M.Sweep(5,{0,-.07},Dt,true);
    TestTrue("A forecast cannot trigger contact",!M.ScreenHit && !M.ProtectedPass(0) && !M.SeatEvents[0].ScreenDown);
    M.Sweep(5,{0,-.07},Dt);
    TestTrue("A called pick overrides size on impact",M.A[5].LaidOutByScreen() &&
        M.A[5].Stun==1.25f && M.ProtectedPass(0) && !M.ProtectedPass(2));
    M.ResolveScreen(2,5);
    TestTrue("Repeated contact counts once and credits caller",M.SeatEvents[0].ScreenDown==1 &&
        M.SeatEvents[2].ScreenDown==0 && !M.SeatEvents[0].ScreenPass);
    M.A[4].P=M.A[4].Prev={1,0};
    M.A[4].Swipe=.2f;
    M.Data[4].Steal=99;
    M.BeginPass(0,false,{},1);
    TestTrue("Speed scales and scatter is disabled",M.Phase==EPlay::Pass &&
        FMath::Abs(M.PassRate-1.2f*M.DeliverySpeed(0,M.Goal,false,M.ScreenFlight))<.001f &&
        !M.ReleaseLane.ErrorChance && M.ReleaseLane.Error.IsNearlyZero());
    M.A[1].P.Y+=1.5;
    M.Elapsed=M.Duration;
    M.PassFlight(1,M.Duration);
    TestTrue("Protected throw gets past the hand to the intended runner",M.Owner==1 &&
        M.Phase==EPlay::Carry && M.SeatEvents[0].ScreenPass==1 && !M.ProtectedPass(0));
    M.Gain(0);
    TestFalse("Getting it back cannot rearm the pass",M.ProtectedPass(0));
    Plant(M,true);
    M.Sweep(5,{0,-.07},Dt);
    M.Gain(3);
    M.Gain(0);
    TestTrue("Turnover expires unused protection",!M.ProtectedPass(0) && !M.SeatEvents[0].ScreenPass);

    Start(M);
    FCommands C;
    C.Pass=true;
    C.PassTarget=1;
    TestFalse("Ordinary A stays grounded by default",M.TryJumpPass(0,C));
    M.SeatRules[0].PassMode=2;
    M.SeatRules[0].PassPower=.3f;
    C.Lob=true;
    TestFalse("Lob requests stay separate",M.TryJumpPass(0,C));
    C.Lob=false;
    TestTrue("Jump replacement has a windup",M.TryJumpPass(0,C) && !M.SeatEvents[0].Pass);
    float Slice=M.JumpPassReleaseS();
    M.AdvanceJumpPass(Slice);
    TestTrue("Only release counts and gains speed",M.Phase==EPlay::Pass && M.JumpFlight &&
        M.SeatEvents[0].Pass==1 && FMath::Abs(M.PassRate-1.3f*M.DeliverySpeed(0,M.Goal,true,M.ScreenFlight))<.001f);

    Start(M);
    M.SeatRules[0].PassMode=2;
    M.TryJumpPass(0,C);
    M.A[0].Stun=.3f;
    Slice=Dt;
    M.AdvanceJumpPass(Slice);
    TestTrue("Interrupted windup has no activation",!M.SeatEvents[0].Pass && !M.A[0].Throw.GearPass);
    Post(M);
    M.Sweep(0,{.06,0},Dt,true);
    TestEqual("Probe spends no shove draw",M.SeatEvents[0].ShoveRolls,0);
    M.Sweep(0,{.06,0},Dt);
    const double From=M.A[3].P.X;
    TestTrue("Shove starts without teleporting",M.SeatEvents[0].PostShove==1 && M.A[3].Bowl.PushLeft>0);
    for (int T=0;T<20;++T) M.BowlStep(3,Dt);
    TestTrue("One metre over recovery",FMath::Abs(M.A[3].P.X-From-1.)<.001);
    Post(M);
    M.A[4].P=M.A[3].P+V2(M.T.Body+.04,0);
    M.Sweep(0,{.06,0},Dt);
    M.Sweep(0,{.06,0},Dt);
    TestTrue("A blocked shove cannot reroll until the next beat",M.SeatEvents[0].ShoveRolls==1 &&
        !M.SeatEvents[0].PostShove && !M.A[3].Bowl.PushLeft);
    Post(M);
    M.A[3].P.X=M.T.Length*.5-.3;
    M.A[0].P.X=M.A[3].P.X-M.T.Gap-.01;
    M.Sweep(0,{.06,0},Dt);
    for (int T=0;T<20;++T) M.BowlStep(3,Dt);
    TestTrue("Shove stops at baseline",M.SeatEvents[0].PostShove==1 && !M.OffCourt(3) &&
        M.A[3].P.X>M.T.Length*.5-.01);
    Start(M);
    TestTrue("Start resets rules and counters",!M.SeatRules[0].PostShoveChance &&
        !M.SeatEvents[0].ShoveRolls && !M.ProtectedPass(0));
    return true;
}
