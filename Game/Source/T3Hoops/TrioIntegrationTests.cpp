#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace TrioIntegration
{
constexpr float Tick=1.f/60;

bool FinishInbound(FMatch& M)
{
    for (int Frame=0;Frame<600 && M.Phase==EPlay::Inbound;++Frame) M.Step(Tick,{});
    return M.Phase==EPlay::Carry && !M.Resetting;
}

// Stage the last held frame. Step must decide whether release is still legal.
void HoldJumper(FMatch& M,int Shooter,float Range)
{
    M.Gain(Shooter);
    M.LocalTeams=true;
    const V2 Axis=M.Rim(M.Team).GetSafeNormal();
    auto& P=M.A[Shooter];
    P.P=M.Rim(M.Team)-Axis*Range;
    P.Face=Axis;
    P.PressD=Range;
    P.Finish=EFinish::Jumper;
    P.Hold=M.ShotTarget(Shooter)-Tick;
    M.Script[Shooter].Release=true;
    M.Ball=P.P;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioClockFlow,"T3.Trio.Integration.Regulation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioClockFlow::RunTest(const FString&)
{
    using namespace TrioIntegration;
    FMatch M;
    M.Start(0,119,nullptr,0,false,FString(),3);
    M.ConfigureQuickMatch();
    TestEqual(TEXT("Single regulation in seconds"),M.Time,180.f);
    TestEqual(TEXT("Opening possession"),M.Clock,14.f);
    TestEqual(TEXT("Iron reset"),M.T.SecondChance,8.f);
    TestTrue(TEXT("Tip starts without crediting a trip early"),
        M.Message==TEXT("TIPOFF") && M.Phase==EPlay::Inbound && !M.Id && M.Team==M.Opening);
    const int Catcher=M.PassReceiver;
    if (!TestTrue(TEXT("Opening catch within deadline"),FinishInbound(M))) return false;
    TestTrue(TEXT("One first possession, full clock"),M.Id==1 && M.Owner==Catcher &&
        M.Team==M.Opening && M.Clock==M.T.Possession);
    M.LocalTeams=true;
    M.Live=M.Time=90;
    M.LiveResidual=M.RegulationResidual=0;
    const int Selection=M.Selected;
    M.Paused=true;
    M.Step(Tick,{});
    TestTrue(TEXT("Pause holds both clocks"),M.Time==90 && M.Clock==M.T.Possession);
    M.Paused=false;
    M.Step(Tick,{});
    TestTrue(TEXT("Continuous through 1:30"),M.Time<90 && M.Live>90 && !M.OT &&
        M.Id==1 && M.Selected==Selection && M.Owner==Catcher && M.Phase==EPlay::Carry);
    const int Next=M.First(1-M.Team)+2;
    M.NextReceiver=Next;
    for (int Frame=0;Frame<1200 && M.Phase==EPlay::Carry;++Frame) M.Step(Tick,{});
    TestTrue(TEXT("Expiry within one frame of the configured duration"),
        FMath::Abs(M.Live-90-M.T.Possession)<=Tick+.001f && M.Message==TEXT("SHOT CLOCK"));
    TestTrue(TEXT("Violation changes side once"),M.Id==2 && M.Phase==EPlay::Inbound && M.PassReceiver==Next);
    TestTrue(TEXT("Third athlete resumes on full clock"),FinishInbound(M) && M.Id==2 &&
        M.Owner==Next && M.Clock==M.T.Possession);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioTurnoverFlow,"T3.Trio.Integration.SwitchStealPass",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioTurnoverFlow::RunTest(const FString&)
{
    using namespace TrioIntegration;
    for (int Side:{0,1})
    {
        FMatch M;
        // Use manual wings so the steal cannot trigger an automatic catch finish.
        const FName Names[]={"val_kovacs","amara_okafor","dani_reyes","ishani_menon","mina_takahashi","ji_yeon_park"};
        M.Start(Side,119,Names,180,false,FString(),3);
        M.ConfigureQuickMatch();
        const int D=M.First(Side), Wing=D+2, H=M.First(1-Side)+2;
        M.Gain(H);
        M.Live=2;
        M.Clock=3;
        const int Trip=M.Id;
        M.Selected=D;
        M.A[D].P={0,0};
        M.A[D+1].P={0,-3};
        M.A[Wing].P={0,3};
        M.A[H].P={3,3};
        FCommands Switch;
        Switch.Pass=true;
        M.Step(Tick,Switch);
        TestTrue(TEXT("Defensive pass edge switches without changing trip"),
            M.Selected==Wing && M.Id==Trip && M.Owner==H);
        M.A[H].Exposed=M.T.Exposure;
        M.A[Wing].Face={1,0};
        M.A[Wing].P=M.A[H].P-M.A[Wing].Face*(M.T.StealRange*.8);
        M.A[Wing].Victim=H;
        M.Steal(Wing);
        if (!TestTrue(TEXT("Third defender strips once"),M.Owner==Wing && M.Id==Trip+1 &&
            M.A[H].Turnovers==1 && M.Clock==M.T.Possession && M.Selected==Wing)) continue;

        M.LocalTeams=true;
        for (int J:M.Opponents(Wing)) M.A[J].P={-7.,double(J)-2.};
        M.A[Wing].P={0,0};
        M.A[Wing].Face={-1,0};
        M.A[D].P={4,2};
        M.A[D+1].P={4,-2};
        M.Script[Wing].Pass=true;
        M.Script[Wing].PassTarget=D;
        M.Step(Tick,{});
        M.Script[Wing]={};
        bool Released=false;
        for (int Frame=0;Frame<120 && M.Owner==Wing;++Frame)
        {
            if (M.Phase==EPlay::Pass)
            {
                Released=true;
                if (!TestEqual(TEXT("Frozen through release"),M.PassReceiver,D)) break;
            }
            M.Step(Tick,{});
        }
        TestTrue(TEXT("Wrapped outlet follows steal without extra change"),
            Released && M.Owner==D && M.Passer==Wing && M.Selected==D && M.Id==Trip+1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioContactFlow,"T3.Trio.Integration.ContactKeepsPossession",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioContactFlow::RunTest(const FString&)
{
    using namespace TrioIntegration;
    for (int Size:{2,3})
    for (int Side:{0,1})
    for (bool Cut:{false,true})
    {
        FMatch M;
        M.Start(Side,119,nullptr,0,false,FString(),Size);
        M.ConfigureQuickMatch();
        M.LocalTeams=true;
        const int Runner=M.First(Side)+Size-1, Defender=M.First(1-Side)+Size-1;
        const int Handler=Cut ? M.First(Side) : Runner;
        M.Gain(Handler);
        for (int I:M.Players()) M.A[I].P={-6.,double(I)*2.-5.};
        const V2 Dir=M.Rim(Side).GetSafeNormal();
        auto& P=M.A[Runner];
        auto& Q=M.A[Defender];
        P.P={};
        P.Face=Dir;
        P.Velocity=Dir*6.;
        M.Data[Runner].Power=90;
        M.Data[Defender].Power=70;
        Q.P=Dir*(M.T.Gap+.01);
        Q.Face=-Dir;
        Q.Plant=M.T.PlantTime;
        M.Ball=M.A[Handler].P;
        const int Trip=M.Id;
        const float Clock=M.Clock;
        const V2 Start=Q.P;
        bool Legal=true;
        M.Script[Runner].Move=Dir;
        M.Script[Runner].Turbo=true;
        // Include recovery so a delayed whistle, loss or inbound is observable.
        for (int Frame=0;Frame<60;++Frame)
        {
            M.Step(Tick,{});
            Legal&=M.Phase==EPlay::Carry && M.Owner==Handler && M.Team==Side && M.Id==Trip &&
                !M.Resetting && !M.A[Handler].Turnovers && !P.Turnovers && !M.Violations &&
                !M.Message.Contains(TEXT("FOUL")) && !M.Message.Contains(TEXT("CHARGE")) &&
                !M.Message.Contains(TEXT("BODY BLOCK"));
            if (!Legal) break;
        }
        const FString Mode=FString::Printf(TEXT("119 size %d side %d cut %d"),Size,Side,int(Cut));
        TestTrue(Mode+TEXT(" uninterrupted possession and clock"),Legal && M.Clock<Clock &&
            FMath::IsNearlyEqual(Clock-M.Clock,1.f,.002f));
        TestTrue(Mode+TEXT(" defender displaced sideways and runner through"),
            FMath::Abs((Q.P-Start)|V2(-Dir.Y,Dir.X))>.01 && ((P.P-Start)|Dir)>0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioGlassFlow,"T3.Trio.Integration.IronAndRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioGlassFlow::RunTest(const FString&)
{
    using namespace TrioIntegration;
    for (int Side:{0,1})
    for (bool Offensive:{true,false})
    {
        FMatch M;
        M.Start(Side,119,nullptr,180,false,FString(),3);
        M.ConfigureQuickMatch();
        const int Shooter=M.First(Side), Winner=M.First(Offensive ? Side : 1-Side)+2;
        HoldJumper(M,Shooter,5);
        M.Clock=2*Tick;
        M.Step(Tick,{});
        if (!TestTrue(TEXT("In flight before violation"),M.Phase==EPlay::Shot)) continue;
        const int Trip=M.Id;
        M.Made=false;
        M.A[Winner].P=M.ReboundSpot;
        for (int Frame=0;Frame<180 && M.Phase==EPlay::Shot;++Frame) M.Step(Tick,{});
        TestTrue(TEXT("Iron protects the live board past zero"),
            M.RimHit && M.Clock==0 && M.Phase==EPlay::Loose && M.Leader==Winner && M.Reserved<0);
        for (int Frame=0;Frame<120 && M.Phase==EPlay::Loose;++Frame) M.Step(Tick,{});
        TestTrue(TEXT("Positioned third athlete secures the live rebound"),M.Owner==Winner && M.Phase==EPlay::Carry &&
            M.Reserved==-1 && !M.RimHit && !M.Score[0] && !M.Score[1]);
        TestEqual(TEXT("Trip delta at secure"),M.Id-Trip,Offensive ? 0 : 1);
        TestEqual(TEXT("Clock at secure"),M.Clock,Offensive ? 8.f : 14.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioHornFlow,"T3.Trio.Integration.ReleaseAndSuddenDeath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioHornFlow::RunTest(const FString&)
{
    using namespace TrioIntegration;
    for (int Side:{0,1})
    for (bool Early:{true,false})
    {
        FMatch M;
        M.Start(Side,119,nullptr,180,false,FString(),3);
        M.ConfigureQuickMatch();
        const int Shooter=M.First(Side)+2;
        HoldJumper(M,Shooter,M.ThreeLine()+1);
        M.Score[1-Side]=3;
        M.Time=Early ? 2*Tick : Tick*.5f;
        M.Step(Tick,{});
        if (!Early)
        {
            M.Step(Tick,{});
            TestTrue(TEXT("Late release rejected"),M.Phase==EPlay::Final && !M.Score[Side] && !M.OT);
            continue;
        }
        if (!TestTrue(TEXT("Three released one frame before horn"),M.Phase==EPlay::Shot && M.Points==3)) continue;
        M.Made=true;
        const int Trip=M.Id;
        M.Step(Tick,{});
        TestTrue(TEXT("No early results during flight"),!M.Time && M.Phase==EPlay::Shot && !M.Score[Side]);
        for (int Frame=0;Frame<180 && M.Phase==EPlay::Shot;++Frame) M.Step(Tick,{});
        TestTrue(TEXT("Tie counted just once"),M.OT && M.Score[Side]==3 && M.Team==1-M.Opening &&
            M.Id==Trip+1 && M.Phase==EPlay::Inbound);
        if (!TestTrue(TEXT("Overtime inbound"),FinishInbound(M))) continue;
        const int Winner=M.Team;
        HoldJumper(M,M.First(Winner)+2,4);
        M.Step(Tick,{});
        if (!TestTrue(TEXT("Two in overtime"),M.Phase==EPlay::Shot && M.Points==2)) continue;
        M.Made=true;
        for (int Frame=0;Frame<180 && M.Phase==EPlay::Shot;++Frame) M.Step(Tick,{});
        TestTrue(TEXT("Overtime basket restarts play"),M.Phase==EPlay::Inbound && M.Time>0 &&
            M.Score[Winner]==5 && M.Score[1-Winner]==3);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioStopFlow,"T3.Trio.Integration.BlockTipAndCounter",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioStopFlow::RunTest(const FString&)
{
    using namespace TrioIntegration;
    for (int Side:{0,1})
    {
        // Put the same rim protector in the last defensive slot on either end.
        FName Lineup[]={"val_kovacs","mina_takahashi","camille_laurent",
            "ishani_menon","sina_taufa","amara_okafor"};
        if (Side) for (int I=0;I<3;++I) Swap(Lineup[I],Lineup[I+3]);
        FMatch M;
        M.Start(1-Side,119,Lineup,180,false,FString(),3);
        M.ConfigureQuickMatch();
        const int H=M.First(Side)+2, D=M.First(1-Side)+2;
        HoldJumper(M,H,2.5f);
        M.Live=2;
        M.Selected=D;
        const int Trip=M.Id;
        auto& Guard=M.A[D];
        Guard.Face=-M.A[H].Face;
        Guard.P=M.A[H].P+V2(M.ReleaseOffset(H,EFinish::Jumper))-Guard.Face*.52;
        Guard.NormalJump=true;
        Guard.Air=M.T.Jump*.5f-.075f;
        M.Shoot();
        M.Made=true;
        if (!TestEqual(TEXT("Gather jump called at release"),M.PendingBlock.Player,D)) continue;
        // Advance the flight until the contact marker is one tick away.
        while (M.Elapsed+Tick<M.PendingBlock.ContactS)
        {
            M.Act(D,{},Tick);
            M.Travel(Tick);
            TestTrue(TEXT("No tip before contact"),M.Phase==EPlay::Shot && M.Id==Trip);
        }
        M.Time=Tick;
        M.Score[1-Side]=2;
        // Same marked contact once in live play and once across the final tick.
        FMatch LiveTip=M;
        LiveTip.Time=5;
        LiveTip.Act(D,{},Tick);
        LiveTip.Travel(Tick);
        TestTrue(TEXT("Tip has no possession or reset"),LiveTip.Phase==EPlay::Loose &&
            LiveTip.Last==D && LiveTip.BlockedAttempt && !LiveTip.RimHit &&
            LiveTip.Id==Trip && LiveTip.Clock==M.Clock);
        M.Step(Tick,{});
        TestTrue(TEXT("Already airborne hand still blocks at zero"),M.Phase==EPlay::Final &&
            M.Last==D && M.BlockedAttempt && !M.Score[Side] && M.Id==Trip);

        M.Start(1-Side,119,Lineup,180,false,FString(),3);
        M.ConfigureQuickMatch();
        HoldJumper(M,H,2.5f);
        M.Live=2;
        M.Selected=D;
        M.A[D].P=M.Rim(Side);
        M.A[D].Meter=M.ChargeCost(D,true);
        const int Before=M.Id;
        int Activations=0, Resolutions=0;
        M.OnUltimateActivated.AddLambda([&](int32 I){ if (I==D) ++Activations; });
        M.OnUltimateResolved.AddLambda([&](int32 I){ if (I==D) ++Resolutions; });
        M.Shoot();
        if (!TestTrue(TEXT("Rim counter triggered"),M.Commit(D,{}))) continue;
        TestFalse(TEXT("Repeated input rejected"),M.Commit(D,{}));
        for (int Frame=0;Frame<180 && M.LegendaryFrozen();++Frame) M.Step(Tick,{});
        for (int Frame=0;Frame<20 && M.PendingBlock.Counter;++Frame) M.Step(Tick,{});
        TestTrue(TEXT("One debit and one stop"),Activations==1 && Resolutions==1 &&
            M.Economy.Uses[D][true]==1 && M.Owner==D && M.Id==Before+1 && !M.Score[Side]);
        for (int J:M.TeamPlayers(1-Side))
            TestEqual(TEXT("No shared Ultimate cap"),M.TeamUsesLeft(J,true),MAX_int32);
        M.Time=Tick;
        M.Step(Tick,{});
        TestTrue(TEXT("No new budget in OT"),M.OT && !M.Charge(D,true));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioScoringFlow,"T3.Trio.Integration.ScoreAndRestart",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioScoringFlow::RunTest(const FString&)
{
    using namespace TrioIntegration;
    for (int Size:{2,3})
    for (int Side:{0,1})
    for (int Points:{2,3})
    {
        FMatch M;
        M.Start(1-Side,119,nullptr,0,false,FString(),Size);
        M.ConfigureQuickMatch();
        const int Shooter=M.TeamPlayers(Side).Last(), Next=M.TeamPlayers(1-Side).Last();
        HoldJumper(M,Shooter,Points==2 ? 4.f : M.ThreeLine()+1);
        M.NextReceiver=Next;
        const int Trip=M.Id;
        M.Step(Tick,{});
        if (!TestTrue(TEXT("Ordinary release"),M.Phase==EPlay::Shot && M.Points==Points)) continue;
        M.Made=true; // Fix only the shot outcome. Keep the real travel, score and dead-ball pickup.
        for (int Frame=0;Frame<180 && M.Phase==EPlay::Shot;++Frame) M.Step(Tick,{});
        if (!TestTrue(TEXT("Score becomes one protected restart"),
            M.Phase==EPlay::Inbound && M.Resetting && M.ScoredReset && M.Id==Trip+1 &&
            M.PassReceiver==Next && M.Score[Side]==Points && !M.Score[1-Side])) continue;
        TestTrue(TEXT("Ball collected and delivered to last slot"),FinishInbound(M) && M.Owner==Next &&
            M.Selected==Next && M.Id==Trip+1 && M.Score[Side]==Points && M.Clock==M.T.Possession);
    }
    return true;
}
#endif
