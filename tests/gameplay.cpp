#include "roster/roster.h"
#include "fixture.h"
#include <string_view>
#include "LooseRace.h"
#include "AICourt.h"
#include "ShotOpenness.h"
#include "RimProtection.h"
#include "TrioPlay.h"

static void RetreatStart(FMatch& m,int i,FName guard="kira",double gap=4)
{
    FName slots[]={"kira","defne_aksoy","ari","amara_okafor","kai","tala_dizon"};
    slots[0]=slots[i];
    slots[i]=guard;
    m.Start(i/3,119,slots,300,false);
    RimBridge::ConfigureMatch(m,false);
    RimBridge::ConfigureLive(m);
    m.Live=3;
    m.Gain(i);
    m.Selected=i;
    const V2 in=m.Rim(m.Team).GetSafeNormal(), at=m.Rim(m.Team)-in*6;
    for (int k:m.Players())
    {
        auto& p=m.A[k];
        p.P=p.Prev=at+in*(k==i ? 0 : k==3-i ? gap : k/3+1)+V2(0,k%3==0 ? 0 : k%3==1 ? 5 : -5);
        p.Face=m.TeamOf(k)==m.Team ? in : -in;
    }
    m.Ball=at;
}

static FCommands RetreatInput(const FMatch& m,int i,int t)
{
    FCommands c;
    if (!t)
    {
        c.ScoreMove=c.Pick=true;
        c.Take=SigMoves::ETake::DirectQuick;
    }
    if (t>=16)
    {
        c.Move=-m.Rim(i/3).GetSafeNormal();
        c.Shoot=t==16;
        c.ShootHeld=true;
    }
    return c;
}

CORE_TEST(BetweenRetreat,"Core.BetweenRetreat")
bool BetweenRetreat::RunTest(const FString&)
{
    for (int i:{0,3})
    for (bool left:{false,true})
    {
        FMatch m;
        RetreatStart(m,i);
        auto& p=m.A[i];
        p.Left=left;
        FMatch quick=m,manual=m;
        int release=-1;
        for (int t=0;t<=110;++t)
        {
            auto c=RetreatInput(m,i,t);
            if (t==16) TestTrue("Buffered retreat preview",m.Preview(i,c)=="STEP-BACK");
            m.Step(1.f/60,c);
            c.ScoreMove=false;
            quick.Step(1.f/60,c);
            c.ScoreMove=!t;
            c.Shoot=t==27;
            c.ShootHeld=t>=27;
            manual.Step(1.f/60,c);
            const auto& q=manual.A[i];
            TestTrue("Same as manual shot at exit",p.P==q.P && p.Hold==q.Hold &&
                p.MoveClip==q.MoveClip && m.Phase==manual.Phase && m.Ball==manual.Ball &&
                (p.Hold || m.Z==manual.Z));
            if (p.Hold) {
                TestEqual("Same lift as manual",m.Height(i),manual.Height(i),.0001);
                const auto* step=m.T.StepBacks.Find(p.MoveClip);
                if (!TestTrue("Tracked shooting step",step!=nullptr)) break;
                const float reach=m.Z-m.Height(i);
                TestTrue("Held hand stays within reach",reach>=1.179f && reach<=2.15f);
                if (p.Hold<=step->LandS) TestEqual("Low hand before plant",reach,1.18f,.001);
                if (t==63) TestTrue("Hand below release while planted",m.Z<1.3f && manual.Z>3);
            }
            if (!t) TestTrue("T0 direct selection",p.MoveClip==(left ? "OB_Between_R" : "OB_Between_L") &&
                quick.A[i].MoveClip==(left ? "OB_Quick_R" : "OB_Quick_L"));
            if (t==12 || t==13)
                TestTrue("Support switches at T13",m.DribbleBeat.From==(t==12 ? left : !left));
            if (t==13) TestEqual("Live phase",m.HandleBeat.Seconds()/.4f,.502222,1e-5);
            if (t<=26) TestTrue("Transfer before gather",!p.Hold && bool(p.CrossAge)==(t<26));
            if (t==27) TestTrue("Shooting step",p.Hold && p.Finish==EFinish::StepBack && !p.CardHopActive);
            if (m.Phase==EPlay::Shot) { release=t; break; }
            TestTrue("Only modified path tagged",p.ScoreStyle==EScoreStyle::BetweenRetreat &&
                quick.A[i].ScoreStyle==EScoreStyle::Ordinary && !quick.A[i].Hold);
        }
        TestEqual("Release tick",release,104);
    }
    return passed;
}

// Full tip-to-rebound replay. Seed 1 opens left, seed 7 opens right.
// 60 Hz Kenzo control: analog drive 110, Between 260, shoot 276, edge 365.
CORE_TEST(StepRecovery,"Core.StepRecovery")
bool StepRecovery::RunTest(const FString&)
{
    enum Path { Between, StockStep, Jumper };
    for (int hz:{60}) for (int side:{0,1}) for (auto path:{Between,StockStep,Jumper})
    {
        const int i=side*3, scale=hz/60, press=(path==Between ? 276 : 260)*scale;
        const float dt=1.f/hz;
        FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if (side) for (int k=0;k<3;++k) Swap(six[k],six[k+3]);
        FMatch m;
        m.Start(side,side ? 7 : 1,six,180,false);
        // This recorded input sequence depends on the original paid defender approach.
        m.DefenseRules.TurboLockdown=true;
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        auto& p=m.A[i];
        int release=-1,miss=-1;
        for (int t=0;t<530*scale;++t)
        {
            FCommands c;
            c.Analog=true;
            // The stock step uses a backward flick released into the shot.
            // Holding backward selects a fade. Keep the split recording intact.
            const float axis=path==StockStep && t>=press-11*scale ?
                (t>=press-10*scale && t<press-2*scale ? -1.f : 0.f) :
                t>=press ? (path==Jumper ? 0.f : -1.f) :
                t>=110*scale && t<260*scale ? .8f : 0.f;
            c.Move=V2(side ? -axis : axis,0);
            c.Pick=c.ScoreMove=path==Between && t==260*scale;
            if (c.Pick) c.Take=SigMoves::ETake::DirectQuick;
            c.Shoot=t==press;
            c.ShootHeld=t>=press && t<press+89*scale;
            c.Release=t==press+89*scale;
            const float before=m.Height(i);
            m.Step(dt,c);
            if (t==press && path==Between)
                TestTrue("Live transfer",p.ScoreStyle==EScoreStyle::BetweenRetreat);
            if (release<0 && m.Phase==EPlay::Shot && m.Owner==i)
            {
                release=t;
                TestTrue("Expected finish",p.Finish==(path==Jumper ? EFinish::Jumper : EFinish::StepBack));
            }
            if (release<0) continue;
            if (path==Between && !side && hz==60 && t==401)
                TestTrue("Landed by 401",m.Height(i)==0);
            if (miss<0 && m.Phase==EPlay::Loose)
            {
                miss=t;
                TestTrue("Live missed attempt",m.ReboundAvailable && m.BoxScore[i].Attempts==1);
                if (path!=Jumper && m.BlockedAttempt)
                    TestTrue("Continue descent on block",before>0 && m.Height(i)>0 &&
                        FMath::Abs(m.Height(i)-before)<.12f && p.Pose=="Jumper");
                if (path!=Jumper && m.RimHit)
                {
                    TestTrue("No new takeoff",before==0 && !p.Air && m.Height(i)==0);
                    FMatch jump=m;
                    jump.BeginJump(i,{},dt,false);
                    TestTrue("Real board jump owns lift",jump.A[i].Air>0 &&
                        jump.Height(i)==jump.AirHeight(jump.A[i]) && jump.Height(i)>0);
                }
            }
            if (p.Pose=="Frustrated_Miss" && !p.Air)
                TestEqual("Reaction stays down",m.Height(i),0.f,.0001f);
            if (miss>=0 && m.Phase==EPlay::Carry) break;
        }
        TestTrue("Miss and recovery",release>0 && miss>release);
        if (!side && hz==60 && path==Between)
            TestTrue("Recorded Kenzo shot and board",release==372 && miss==427 &&
                m.Phase==EPlay::Carry && m.BoxScore[m.Owner].Rebounds==1);
    }
    return passed;
}

CORE_TEST(RetreatAlignment,"Core.RetreatAlignment")
bool RetreatAlignment::RunTest(const FString&)
{
    for (int i:{0,3})
    {
        FMatch start;
        RetreatStart(start,i);
        for (int hz:{60})
        for (bool modifier:{false,true})
        for (int lag=0;lag<=hz/30+1;++lag)
        {
            FMatch m=start, aligned=start;
            const int press=hz/5;
            const bool legal=lag<=hz/30;
            int hop=-1, release=-1;
            for (int t=0;t<=2*hz;++t)
            {
                auto c=RetreatInput(m,i,!t ? 0 : t<press ? 1 : 16+t-press);
                c.ScoreMove=!t || modifier;
                aligned.Step(1.f/hz,c);
                if (t<press+lag) c.Move={};
                m.Step(1.f/hz,c);
                const auto& p=m.A[i];
                const auto& q=aligned.A[i];
                if (p.Hold && hop<0) hop=t;
                if (m.Phase==EPlay::Shot) release=t;
                if (legal)
                {
                    if (!TestTrue("No change to handoff, gather or release",p.P==q.P && p.Hold==q.Hold &&
                        p.CrossAge==q.CrossAge && p.Extra==q.Extra && p.MoveClip==q.MoveClip &&
                        p.ScoreStyle==q.ScoreStyle && m.Ball==aligned.Ball && m.Z==aligned.Z && m.Phase==aligned.Phase))
                        break;
                    if (t>=press && t<press+lag) TestFalse("Neutral has not committed",p.RetreatHeld);
                    if (p.Hold) TestTrue("Real shooting step",p.Finish==EFinish::StepBack &&
                        p.ScoreStyle==EScoreStyle::BetweenRetreat && !p.CardHopActive);
                }
                else if (t>press+lag+hz/2) break;
                if (release>=0) break;
            }
            TestTrue(FString::Printf(TEXT("Alignment at %d Hz lag %d"),hz,lag),
                legal ? hop>press && release>hop : hop<0 && release<0);
        }

        enum Case { Cancel, Lift, Release, Repress, Side, Forward, Weak, Conflict, Pause, Stop,
                    Switch, Loss, Restart, Late, Bounce, HeldOnly, EdgeOnly, Ordinary, Last, Beyond };
        for (auto mode:{Cancel,Lift,Release,Repress,Side,Forward,Weak,Conflict,Pause,Stop,
                        Switch,Loss,Restart,Late,Bounce,HeldOnly,EdgeOnly,Ordinary,Last,Beyond})
        {
            FMatch m=start;
            auto& p=m.A[i];
            const int press=mode==Last ? 24 : mode==Beyond ? 25 : 16;
            for (int t=0;t<=42;++t)
            {
                auto c=RetreatInput(m,i,!t ? 0 : t<press ? 1 : 16+t-press);
                if (mode==Ordinary) c.ScoreMove=false;
                if (mode==HeldOnly) c.Shoot=false;
                if (mode==EdgeOnly && t==press) c.ShootHeld=false;
                if (t<press+2) c.Move={};
                if (t==press+1)
                {
                    if (mode==Cancel) p.Cancel();
                    if (mode==Lift) c.ShootHeld=false;
                    if (mode==Release || mode==Repress) c.Release=true;
                    if (mode==Side) c.Move={0,1};
                    if (mode==Forward) c.Move=m.Rim(i/3).GetSafeNormal();
                    if (mode==Weak) c.Move=-m.Rim(i/3).GetSafeNormal()*.5;
                    if (mode==Conflict) c.CallScreen=true;
                    if (mode==Pause) m.Paused=true;
                    if (mode==Stop) m.HoldFrame=.01f;
                    if (mode==Switch) m.Selected=i+1;
                    if (mode==Loss) m.Gain(3-i);
                    if (mode==Restart) RetreatStart(m,i);
                    if (mode==Late) c.Shoot=true;
                }
                if (mode==Late && t==press+2) c.Move={};
                if (mode==Repress && t==press+2) c.Shoot=true;
                if (mode==Switch && t==press+2) m.Selected=i;
                if (mode==Bounce && t==press+3) c.Move={};
                m.Step(1.f/60,c);
                m.Paused=false;
                if (t==press) TestEqual("Only fresh tagged press may wait",p.RetreatWaitS>=0,
                    mode!=Ordinary && mode!=HeldOnly && mode!=EdgeOnly);
                if (t==press+1 && mode!=Last && mode!=Bounce && mode!=Late)
                    TestTrue("Interrupt or transfer exit clears pending state",p.RetreatWaitS<0);
                if (mode==Late && t==press+2) TestTrue("Repeated edge cannot renew timeout",p.RetreatWaitS<0);
                if (mode==Last && t==27) TestTrue("Aligned on last transfer tick",p.Hold && p.Finish==EFinish::StepBack);
                if (mode!=Last && t>=press+3)
                    TestTrue("Invalid or expired input never fires",!p.Hold && !p.RetreatHeld && p.RetreatWaitS<0 && m.Phase!=EPlay::Shot);
            }
        }
    }
    // Public jerseys 6,13,20,11,21,24. The stock defender bites on this entry.
    FName slots[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
    FMatch won;
    won.Start(0,1,slots,300,false);
    RimBridge::ConfigureMatch(won,false);
    RimBridge::ConfigureLive(won);
    won.Live=3;
    won.Gain(0);
    won.Selected=0;
    const V2 in=won.Rim(0).GetSafeNormal(), at=won.Rim(0)-in*6;
    for (int k:won.Players())
    {
        auto& p=won.A[k];
        p.P=p.Prev=at+in*(k==0 ? 0 : k==3 ? 1.3 : k/3+1)+V2(0,k%3==0 ? 0 : k%3==1 ? 5 : -5);
        p.Face=k<3 ? in : -in;
    }
    won.Ball=at;
    for (int t=0;t<13;++t) won.Step(1.f/60,{});
    for (int press:{16,32,33})
    for (int lift:{-1,35,70})
    {
        FMatch m=won, manual=won;
        const bool legal=press<=32 && lift!=35;
        int release=-1;
        for (int t=0;t<=112;++t)
        {
            auto c=RetreatInput(m,0,!t ? 0 : t<press ? 1 : 16+t-press);
            if (t<press+2) c.Move={};
            if (t==lift || (lift==70 && t==71)) c.Release=true;
            if (lift==70 && t>=70) c.ShootHeld=false;
            m.Step(1.f/60,c);
            c.Shoot=legal && t==35;
            c.ShootHeld=legal && t>=35 && (lift!=70 || t<70);
            c.Release=legal && lift==70 && t==70;
            manual.Step(1.f/60,c);
            const auto& p=m.A[0];
            const auto& q=manual.A[0];
            if (t==26) TestTrue("Earned full stride",p.Read.Won && p.Extra==m.T.BonusStepS);
            if (t==34) TestTrue("Normal exit",!p.Extra && !p.Hold);
            if (t==35) TestEqual("No late or released command",bool(p.Hold),legal);
            if (!TestTrue("Same stride and shot as manual control",p.P==q.P && p.Extra==q.Extra &&
                p.Hold==q.Hold && p.StepButtonS==q.StepButtonS && p.MoveClip==q.MoveClip &&
                m.Ball==manual.Ball && m.Phase==manual.Phase)) break;
            if (m.Phase==EPlay::Shot) { release=t; break; }
            if (!legal && t==42) break;
        }
        TestEqual("Bonus release",release,legal ? 112 : -1);
    }
    return passed;
}

CORE_TEST(RetreatLimits,"Core.RetreatLimits")
bool RetreatLimits::RunTest(const FString&)
{
    for (int i:{0,3})
    {
        for (int handle:{79,80})
        {
            FMatch edge;
            RetreatStart(edge,i);
            edge.Data[i].Handle=handle;
            edge.Step(1.f/60,RetreatInput(edge,i,0));
            TestEqual("Effective Handle boundary",edge.A[i].ScoreStyle==EScoreStyle::BetweenRetreat,handle==80);
        }
        enum Case { Malik, Pickup, Cooldown, Context, OffBall, Held, Release, Turn, Stance, Switch, Loss, Restart };
        for (Case mode:{Malik,Pickup,Cooldown,Context,OffBall,Held,Release,Turn,Stance,Switch,Loss,Restart})
        {
            FMatch m;
            RetreatStart(m,i,mode==Malik ? "malik" : "kira");
            auto& p=m.A[i];
            if (mode==Pickup) p.DeadDribble=true;
            if (mode==Cooldown) p.LastCross=m.Live;
            if (mode==OffBall) m.Selected=i+1;
            FMatch base=m;
            for (int t=0;t<=36;++t)
            {
                auto c=RetreatInput(m,i,t);
                if (mode==Context) c.Take=SigMoves::ETake::Auto;
                if (mode==Held) c.Shoot=false;
                if (t==19)
                {
                    if (mode==Release) c.Release=true;
                    if (mode==Turn) c.Move=-c.Move;
                    if (mode==Stance) c.Stance=true;
                    if (mode==Switch) m.Selected=i+1;
                    if (mode==Loss) m.Gain(3-i);
                    if (mode==Restart) RetreatStart(m,i);
                }
                if (mode==Switch && t==20) m.Selected=i;
                m.Step(1.f/60,c);
                if (mode<=OffBall)
                {
                    c.ScoreMove=false;
                    base.Step(1.f/60,c);
                    TestTrue("Fallback parity",p.MoveClip==base.A[i].MoveClip && p.P==base.A[i].P &&
                        m.Ball==base.Ball && p.ScoreStyle==EScoreStyle::Ordinary);
                }
                else
                {
                    if (t==18) TestEqual("Fresh edge only",p.RetreatHeld,mode!=Held);
                    if (t>=19) TestTrue("No stale shot",!p.RetreatHeld && !p.Hold);
                }
            }
        }
        FMatch m;
        RetreatStart(m,i,"kira",1.1);
        auto& p=m.A[i];
        FMatch control=m;
        for (int t=0;t<=25;++t)
        {
            auto c=RetreatInput(m,i,t);
            m.Step(1.f/60,c);
            c.Shoot=c.ShootHeld=false;
            control.Step(1.f/60,c);
            if (!t) TestTrue("Close pressure",m.NearestOpponent(i)==3-i &&
                V2::Distance(p.P,m.A[3-i].P)<1.3 && p.ScoreStyle==EScoreStyle::BetweenRetreat);
            TestTrue("Pressure unchanged",m.Owner==control.Owner && p.P==control.A[i].P &&
                p.Read.Won==control.A[i].Read.Won && m.Ball==control.Ball && !p.Hold);
        }
    }
    return passed;
}

CORE_TEST(SharedGameplay, "Core.SharedGameplay")
bool SharedGameplay::RunTest(const FString&) {
    constexpr float Dt=1.f/60;
    const FName six[]={"val_kovacs","mina_takahashi","dani_reyes","camille_laurent","amara_okafor","soraia_vance"};
    for (int side : {0,1}) for (bool cpu : {false,true}) {
        FMatch match;
        match.Start(cpu ? -1 : side,1622068365,six,180,cpu);
        RimBridge::ConfigureMatch(match,false);
        TestTrue("All 3v3 games start with the same AI and burst",
            match.FirstStepEnabled && match.PlayThroughScreens && match.LateClockFades);
        const int slot=match.First(side);
        match.Live=3;
        match.Gain(slot);
        match.Selected=slot;
        const auto forward=match.Rim(side).GetSafeNormal();
        for (int i:match.Players()) {
            auto& p=match.A[i];
            p.P=p.Prev=i==slot ? V2{} : V2(-6,2*i-5);
            p.Velocity={};
            p.Face=forward;
            p.Caught=2;
        }
        match.Ball=match.A[slot].P;
        FMatch league=match, disabled=match;
        RimBridge::ConfigureLive(league);
        TestTrue("Broadcast startup preserves shared decisions",
            league.FirstStepEnabled && league.PlayThroughScreens && league.LateClockFades);
        disabled.FirstStepEnabled=false;
        TestTrue("The forecast includes the burst",
            match.Acceleration(slot,true)>disabled.Acceleration(slot,true));
        FCommands run;
        run.Move=forward;
        run.Turbo=true;
        for (int tick=0;tick<15;++tick) {
            for (auto *game:{&match,&league,&disabled}) {
                game->Act(slot,run,Dt);
                game->Live+=Dt;
            }
            const auto& actual=match.A[slot];
            const auto& other=league.A[slot];
            TestTrue("Launch, motion and fuel agree on each frame",
                actual.LaunchAt==other.LaunchAt && actual.P==other.P &&
                actual.Velocity==other.Velocity && actual.Fuel==other.Fuel);
        }
        TestTrue("First Step buys more speed with extra fuel",
            match.A[slot].Velocity.Size()>disabled.A[slot].Velocity.Size() &&
            match.A[slot].Fuel<disabled.A[slot].Fuel);
        disabled.Start(-1,1622068365,six,180,true);
        TestTrue("Replay opt-out does not persist across restarts",disabled.FirstStepEnabled);
    }
    return passed;
}

CORE_TEST(BaselineRebound, "Core.BaselineRebound")
bool BaselineRebound::RunTest(const FString&) {
    FMatch Base;
    Base.Start(-1,119,nullptr,180,false);
    Base.Gain(0);
    Base.Live=3;
    for (auto& P:Base.ActiveAthletes()) P.Lock=10;
    for (int Sign : {-1,1})
    for (auto Finish : {EPlay::Shot,EPlay::Dunk})
    for (int Saver : {-1,1,3})
    {
        FMatch M=Base;
        M.Phase=Finish;
        const V2 Line(Sign*M.T.Length*.5,1.8);
        M.A[0].P=Line+V2(Sign*.5,0);
        M.A[0].Lock=0;
        M.Ball=Line-V2(Sign*.04,0);
        M.Z=1.2f;
        M.ReboundSpot=Line;
        M.Loose(0,true);
        LooseRace::Launch(M,FVector(Sign*1.5,0,0));
        M.Travel(.08f);
        TestTrue(TEXT("Airborne rebound stays live past the baseline, scorer cannot recover outside"),
            M.Phase==EPlay::Loose && M.OffCourt(0) && M.Ball!=M.Bound(M.Ball));
        if (Saver>=0)
        {
            M.A[Saver].P=Line-V2(Sign*.1,0);
            M.A[Saver].Lock=0;
            M.Travel(.01f);
            TestTrue(TEXT("Inbounds rebounder can rescue the ball"),M.Phase==EPlay::Carry && M.Owner==Saver);
        }
        else
        {
            for (int Tick=0;Tick<60 && M.Phase==EPlay::Loose;++Tick) M.Travel(1.f/60);
            TestTrue(TEXT("Landing beyond the line gives the other team possession"),M.Phase==EPlay::Inbound && M.Team==1);
        }
    }
    // A bounce just inside may cross the plane on its way back up.
    FMatch M=Base;
    M.Phase=EPlay::Shot;
    M.Ball={M.T.Length*.5-.025,1.8};
    M.Z=.13f;
    M.Loose(0,true);
    LooseRace::Launch(M,FVector(1,0,-2));
    M.Travel(.05f);
    TestTrue(TEXT("Inbounds bounce remains playable in the air"),
        M.Spill.Bounced && M.Phase==EPlay::Loose && M.Ball!=M.Bound(M.Ball));
    M.Travel(.4f);
    TestTrue(TEXT("Next floor contact is out"),M.Phase==EPlay::Inbound);
    return passed;
}

CORE_TEST(RecoverySteering,"Core.RecoverySteering")
bool RecoverySteering::RunTest(const FString&) {
    const FName six[]={"val_kovacs","mina_takahashi","dani_reyes","camille_laurent","amara_okafor","soraia_vance"};
    FMatch m;
    m.Start(-1,6,six,300,false);
    m.Gain(2);
    m.SetBite(5,{0,1},false,false);
    auto& p=m.A[5];
    const auto* track=m.T.DefenderReads.Profiles.Find(p.Bite.Clip);
    if (!track) return false;
    const float dt=1.f/60;
    const double speed=p.Bite.Speed;
    const double rate=p.Bite.Rate;
    auto straight=p;
    int t=0;
    while (!p.Bite.Clip.IsNone() && t<180) {
        const auto before=p.Velocity;
        m.BiteDelta(p,dt,t%2 ? V2(-1,0) : V2(1,0));
        m.BiteDelta(straight,dt,{1,0});
        TestTrue("No full-speed recovery reversal",(p.Velocity-before).Size()<speed*.5);
        TestTrue("Steering preserves recovery timing",p.Bite.Clip==straight.Bite.Clip);
        ++t;
    }
    TestTrue("Full recovery on schedule",p.Bite.Clip.IsNone() &&
        FMath::Abs(t*dt*rate-track->RecoverEnd)<dt*rate+.0001 && straight.Velocity.Equals({speed,0},.001));
    return true;
}

CORE_TEST(BlockMomentum,"Core.BlockMomentum")
bool BlockMomentum::RunTest(const FString&) {
    // Change only Block on one body. It must never buy more elevation or a longer plant.
    FMatch sample;
    sample.Start(0,119,nullptr,180,false);
    auto& guard=sample.A[0];
    auto& row=sample.Data[0];
    guard.Cancel();
    guard.Fuel=sample.T.MaxTurbo;
    guard.NormalJump=true;
    guard.Air=sample.T.Jump*.5f;
    guard.P=sample.Rim(0)-V2(3,0);
    guard.Velocity={6,0};
    sample.Team=0;
    for(int rating:{50,55,95,99}){
        row.Vertical=rating;
        guard.VerticalM=row.VerticalBonusM();
        row.Block=35;
        const float lift=sample.AirHeight(guard),reach=sample.OrdinaryReach(0);
        const double plant=sample.VerticalPlant(0);
        TestEqual("Rated jump apex",lift,.95+(rating-50)*.45/49,.0001);
        row.Block=95;
        TestTrue("Skill changes reach only",sample.OrdinaryReach(0)>reach &&
            sample.AirHeight(guard)==lift && sample.VerticalPlant(0)==plant);
    }
    // Keep the same low target relative to the palm at each contact age.
    row.Block=35;
    guard.Face={1,0};
    auto fold=[&](int vertical,int ticksFromPeak) {
        row.Vertical=vertical;
        guard.VerticalM=row.VerticalBonusM();
        guard.Air=sample.T.Jump*.5f+ticksFromPeak/60.f;
        FBlockContact hand;
        hand.Player=0;
        const auto target=hand.Palm(sample,guard)-FVector(0,0,.50);
        hand.FitPalm(sample,guard,target);
        return -hand.PalmOffsetM;
    };
    const float timed=fold(95,0);
    TestTrue("High jump can meet a low finish at the apex",
        timed>.45f && timed>fold(55,0) && timed>fold(95,-1) && timed>fold(95,1));
    TestTrue("Timing credit expires on both sides of the peak",
        fold(95,-3)<.01f && fold(95,3)<.01f);
    {
        const FName six[]={"val_kovacs","nour_el_sayed","dani_reyes","kai","freya_lindqvist","mina_takahashi"};
        FMatch m;
        m.Start(-1,119,six,300,true);
        m.Live=3;
        m.Gain(0);
        auto& guard=m.A[3];
        guard.Cancel();
        guard.Fuel=m.T.MaxTurbo;
        m.Data[3].Vertical=95;
        guard.VerticalM=m.Data[3].VerticalBonusM();
        m.Data[3].Block=95;
        TestEqual("No reduced lift before a gather",m.BlockTrim(3),0.f,.0001);
        m.A[0].Lay=.15f;
        m.A[0].MoveClip="OB_Floater";
        m.Data[3].Block=35;
        TestEqual("Bounce alone does not confer control",m.BlockTrim(3),0.f,.0001);
        m.Data[3].Block=95;
        m.BeginJump(3,{},1.f/60,false);
        guard.Air=m.T.Jump*.5f;
        TestTrue("Skilled defender trims a low scoop",guard.BlockTrimM>0);
        TestEqual("Controlled apex",m.AirHeight(guard),m.T.JumpLift,.0001);
        m.A[0].Lay=0;
        m.Phase=EPlay::Dunk;
        TestEqual("In-flight effort stays locked",m.AirHeight(guard),m.T.JumpLift,.0001);
        TestEqual("Dunk attempt retains full reach",m.BlockTrim(3),0.f,.0001);
    }
    for(int hz:{60}) for(int side:{0,1}) for(bool cpu:{false,true}) for(V2 v:{V2(0,0),V2(1,0),V2(-3,0),V2(0,-2),V2(3,4),V2(8,0)}) {
        const FName six[]={"mina_takahashi","val_kovacs","ari","malik","kai","tala_dizon"};
        const int i=side*3;
        const float dt=1.f/hz;
        FMatch m;
        m.Start(side,119,six,180,cpu);
        m.Live=3;
        m.Gain(3-i);
        m.Selected=cpu ? -1 : i;
        TestTrue("Controller setup",m.HumanControlled(i)!=cpu);
        auto& p=m.A[i];
        p.Cancel();p.P=p.Prev={};p.Velocity=v;
        FCommands c;
        c.Jump=true;c.Move=V2(-1,0);
        FMatch replay=m;
        auto advance=[&](FCommands cmd){
            replay.A[i].Prev=replay.A[i].P;
            replay.Act(i,cmd,dt);
            m.Act(i,cmd,dt);
            const auto& q=replay.A[i];
            TestTrue("Exact replay through plant, flight and brake",p.P.Equals(q.P,0) &&
                p.Velocity.Equals(q.Velocity,0) && p.Air==q.Air && p.Lock==q.Lock);
        };
        advance(c);
        const V2 expected=v*.70;
        TestTrue("Plant uses approach, independent of stick",p.NormalJump && p.Stride.Equals(expected,.0001));
        for(int k=0;k<hz && p.Air;++k){
            p.Prev=p.P;
            advance({});
            TestTrue("70 percent approach speed on each flight tick",p.P.Equals(p.Prev+expected*dt,.0001));
        }
        // The plant consumes one tick. A sprint can outlast the landing lock.
        TestTrue("Landing within one stride tick",!p.Air && p.P.Equals(expected*m.T.Jump,expected.Size()*dt+.0001));
        const double stop=m.StopTime(i,expected.Size());
        for(int k=0;k*dt<stop+dt;++k){
            const double speed=p.Velocity.Size();
            replay.A[i].Lock=p.Lock=FMath::Max(0.f,p.Lock-dt);
            p.Prev=p.P;
            advance({});
            TestTrue("No acceleration after landing",p.Velocity.Size()<=speed+.001);
        }
        TestTrue("Stop within normal braking time",p.Velocity.IsNearlyZero());
    }
    return true;
}

CORE_TEST(HookCarry,"Core.HookCarry")
bool HookCarry::RunTest(const FString&) {
    enum Case { Run, Diagonal, Low, Standing, Post, Wall, NearRim, LateWall, Help };
    int releases=0, moving=0, contested=0, made=0;
    for (int hz : {60}) for (int team : {0,1}) for (int lane : {-1,1})
    for (Case mode : {Run,Diagonal,Low,Standing,Post,Wall,NearRim,LateWall,Help}) {
        const int i=team*3, j=3-i, rate=hz/60, release=28*rate, land=38*rate;
        const float dt=1.f/hz;
        const FName six[]={team?"kai":"val_kovacs","defne_aksoy","ari",
                          team?"val_kovacs":"kai","amara_okafor","tala_dizon"};
        FMatch m;
        m.Start(team,119,six,180,false);
        m.Live=3;
        m.Gain(i);
        m.Selected=i;
        m.Dribbling=true;
        for (int k:m.Players()) {
            auto& q=m.A[k];
            q.Cancel();
            q.P=q.Prev={0.,double(k)*2-5};
            q.Velocity={};
        }
        auto& p=m.A[i];
        const V2 rim=m.Rim(team), f=rim.GetSafeNormal(), side(-f.Y,f.X);
        const V2 start=mode==NearRim ? rim-f*(m.PostRules.StopM+.06) : rim-f*1.9+side*(lane*.7);
        const V2 drive=mode==Diagonal ? (rim-start).GetSafeNormal() : f;
        p.P=p.Prev=m.Ball=start;
        p.Face=drive;
        p.Velocity=drive*(mode==Standing ? 0. : mode==Low ? .5 : 6.);
        p.Post.Active=mode==Post;
        auto& q=m.A[j];
        if (mode==Wall || mode==Help) {
            q.P=q.Prev=start+f*(m.T.Gap+(mode==Wall ? .02 : .97));
            q.Face=-f;
            q.Lock=1;
        }
        FCommands c;
        c.Post=c.Turbo=c.Shoot=c.ShootHeld=true;
        c.Move=drive;
        c.OopHeld=lane<0;
        c.SigHeld=lane>0;
        const bool movingPress=mode!=Standing && mode!=Low && mode!=Post;
        const bool clear=mode==Run || mode==Diagonal || mode==Help;
        V2 origin{};
        double push=0, launch=0, stroke=0, tail=0;
        for (int tick=0; tick<=land+1; ++tick) {
            if (mode==LateWall && tick==release+1) {
                q.P=q.Prev=p.P+f*(m.T.Gap+.015);
                q.Face=-f;
                q.Lock=1;
            }
            const V2 before=p.P;
            m.Step(dt,tick ? FCommands{} : c);
            const double speed=p.Velocity.Size();
            if (tick==0) {
                TestTrue("Only running presses travel",(p.ScoreStyle==EScoreStyle::RunningHook)==movingPress);
                moving+=p.ScoreStyle==EScoreStyle::RunningHook;
            }
            TestTrue("Court and rim clearance",!m.OffCourt(i) && V2::Distance(p.P,rim)>=m.PostRules.StopM-.0001);
            if (tick<release) TestTrue("Unchanged live clock",p.Post.Hook && std::abs(p.Post.Age-tick*dt)<.0001);
            if (!movingPress) TestTrue("Stationary control",p.P==start);
            if (tick==14*rate) push=(p.P-start)|drive;
            if (tick==18*rate) launch=(p.P-start)|drive;
            if (clear && tick>=14*rate && tick<land) {
                TestTrue("Continuous projected motion",((p.P-before)|drive)>0 && speed>0);
                TestTrue("No hidden root step",V2::Distance(p.P-before,p.Velocity*dt)<.0001);
            }
            if (tick==release) {
                origin=m.Origin;
                stroke=(origin-start)|drive;
                TestTrue("Real stroke",m.Phase==EPlay::Shot && m.Scoop && origin==p.P &&
                    !p.Post.Active && p.ScoreStyle==EScoreStyle::Ordinary && std::abs(p.Lock-.18f)<.0001);
                TestTrue("Follow only on the moving release",(p.HookCarryS>0)==(clear || mode==LateWall));
                if (mode==Run) {
                    FMatch interrupted=m;
                    auto& h=interrupted.A[i];
                    h.Cancel();
                    interrupted.Step(dt,{});
                    TestTrue("Cancel drops the tangent",!h.HookCarryS && h.P==origin);
                    interrupted=m;
                    h.Stun=.1f;
                    interrupted.Step(dt,{});
                    TestTrue("Stun stops the follow",!h.HookCarryS && h.P==origin);
                }
                releases+=m.Phase==EPlay::Shot;
                contested+=m.Contested;
                made+=m.Made;
                if (mode==Wall) TestTrue("No drive through set feet",m.Contested && stroke<.04 && q.P==q.Prev);
                if (clear) TestTrue("Load and rise",launch>push+.035 && stroke>launch+.11 && stroke<.95 &&
                    speed>.6 && speed<1.3 && p.Left==(lane<0));
            }
            if (tick>release && tick<=land) {
                TestTrue("Fixed shot origin",m.Origin==origin && m.Phase==EPlay::Shot &&
                    V2::Distance(m.Ball,V2(m.ShotPoint(m.Elapsed/m.Duration)))<.0001);
                if (mode==LateWall) TestTrue("No post-release penetration",V2::Distance(q.P,p.P)>=m.T.Gap-.0001);
            }
            if (tick==land) {
                TestTrue("No residual carry",!p.HookCarryS && p.Velocity.IsNearlyZero());
                if (clear) TestTrue("Inward support opposite outside palm",((p.P-origin)|side)*lane<-.01);
                tail=(p.P-origin)|drive;
                if (clear) TestTrue("Land inside original lock",tail>.065 && tail<.16 && p.Lock>0);
                if (mode==LateWall) TestTrue("Stopped at late help",tail<.03);
                std::printf("carry %d %d %d %d %.5f %.5f %.5f %.5f %.5f %.3f %d %d\n",
                    hz,team,lane,int(mode),push,launch,stroke,tail,V2::Distance(origin,rim),m.ChancePct,m.Contested,m.Made);
            }
        }
    }
    for (int team:{0,1}) for (int lane:{-1,1}) for (int hz:{60}) {
        FMatch m;
        m.Start(team,119,nullptr,180,false);
        const int i=team*3;
        m.Live=3;
        m.Gain(i);
        m.Selected=i;
        for (auto& q:m.ActiveAthletes()) q.P=q.Prev={};
        auto& p=m.A[i];
        const double sign=team ? -1. : 1.;
        p.P=p.Prev=m.Ball={sign*(m.T.Length*.5-.001),lane*1.64};
        p.Face=V2(sign*.02,-lane).GetSafeNormal();
        p.Velocity=p.Face*6;
        FCommands c;
        c.Move=p.Face;
        c.Turbo=c.Post=c.Shoot=c.ShootHeld=true;
        m.Act(i,c,1.f/hz);
        TestTrue("Legal baseline approach",p.ScoreStyle==EScoreStyle::RunningHook);
        for (int tick=1; tick<=38*hz/60; ++tick) {
            m.Act(i,{},1.f/hz);
            TestTrue("Baseline clips the stride",!m.OffCourt(i));
        }
    }
    std::printf("hook releases %d moving %d contested %d made %d\n",releases,moving,contested,made);
    // At 60 Hz each end and lane runs nine cases, six with a moving press.
    TestTrue("Every paired stroke accounted for",releases==2*2*9 && moving==2*2*6);
    return passed;
}

CORE_TEST(RunningHook, "Core.RunningHook")
bool RunningHook::RunTest(const FString&) {
    constexpr float dt=1.f/60;
    for (int team : {0,1}) for (int lane : {-1,1}) {
        FMatch base;
        base.Start(team,119,nullptr,300,false);
        const int i=3*team, j=3-i;
        base.Live=3;
        base.Gain(i);
        base.Selected=i;
        for (int k : base.Players()) {
            auto& q=base.A[k];
            q.Cancel();
            q.P=q.Prev={0.,double(k)*2-5};
            q.Velocity={};
            std::printf(" %s",*base.Data[k].JerseyNumber);
        }
        const V2 rim=base.Rim(team), f=rim.GetSafeNormal(), side(-f.Y,f.X);
        const V2 start=rim-f*1.9+side*(lane*.7);
        auto& a=base.A[i];
        a.P=a.Prev=base.Ball=start;
        a.Face=f;
        a.Left=lane>0;
        a.Velocity=f*4;
        FCommands press;
        press.Move=f;
        press.Post=press.Turbo=press.Shoot=press.ShootHeld=true;
        FMatch raw=base;
        const auto label=raw.Preview(i,press);
        raw.Step(dt,press);
        TestTrue("Raw post, turbo and shoot",label=="LAYUP" && raw.A[i].ScoreStyle==EScoreStyle::RunningHook);
        press.OopHeld=lane<0;
        press.SigHeld=lane>0;
        for (bool run : {false,true}) {
            FMatch m=base;
            auto& p=m.A[i];
            auto c=press;
            c.Turbo=run;
            if (!run) c.ScoreMove=false;
            const auto seed=m.Rand.GetCurrentSeed(), lay=m.LayRolls.GetCurrentSeed();
            const auto preview=m.Preview(i,c);
            TestTrue("Only the running hook overrides the picker",preview==(run ? "LAYUP" : "POWER DUNK"));
            c.Shoot=false;
            TestTrue("Held alone keeps the picker",m.Preview(i,c)=="POWER DUNK");
            c.Shoot=true;
            TestTrue("Repeat preview leaves the press intact",preview==m.Preview(i,c) &&
                !p.Post.Hook && !p.Committed && p.P==start && p.Velocity==f*4 && m.Ball==start &&
                m.Rand.GetCurrentSeed()==seed && m.LayRolls.GetCurrentSeed()==lay);
            double speed=4;
            for (int tick=0; tick<=28; ++tick) {
                const V2 before=p.P;
                m.Step(dt,tick ? FCommands{} : c);
                if (!tick || tick==27 || tick==28)
                    std::printf(" team%d lane%d turbo%d tick%d hook%d style%d age%.4f dx%.4f v%.4f left%d h%.4f z%.4f\n",
                        team,lane,run,tick,p.Post.Hook,int(p.ScoreStyle),p.Post.Age,(p.P-start)|f,
                        p.Velocity.Size(),p.Left,m.Height(i),m.Z);
                if (tick==28) break;
                TestTrue("Same live hook clock",p.Post.Hook && p.Committed && std::abs(p.Post.Age-tick*dt)<.0001);
                TestTrue("Style only on downhill chord",(p.ScoreStyle==EScoreStyle::RunningHook)==run);
                if (run) TestTrue("Active hook uses committed finish",p.Finish==EFinish::Lay && m.Preview(i,{})=="LAYUP");
                TestTrue("Brake before lift",p.Velocity.Size()<=speed+.001);
                TestTrue("Only running hooks lift after the plant",(m.Height(i)>0)==(run && tick>=17));
                speed=p.Velocity.Size();
                TestTrue("Measured stride",V2::Distance(p.P-before,p.Velocity*dt)<.0001);
                if (run) {
                    TestTrue("Outside palm",p.Left==(lane<0) && (p.Face^(m.Ball-p.P))*lane>0);
                    if (!tick) {
                        TestTrue("Moving on press",speed>0 && speed<4);
                        TestTrue("No facing reversal",(p.Face|f)>.95);
                    }
                    if (tick>=14) TestTrue("Loaded stride through rise",speed>.45 && speed<.7);
                } else TestTrue("Ordinary seal",p.P==start && speed<.001);
            }
            TestTrue("Hook release",m.Phase==EPlay::Shot && m.Scoop && p.Pose=="Hook_Left" &&
                p.ScoreStyle==EScoreStyle::Ordinary && !p.Post.Active && m.Origin==p.P && m.Z>2 &&
                (run ? m.Height(i)>.24f && m.Height(i)<=.25f : m.Height(i)==0));
            if (run) TestTrue("Hand survives release",((p.P-start)|side)*lane<-.01 && p.Left==(lane<0) && ((p.P-start)|f)>.1);
        }
        auto reject=[&](auto setup) {
            FMatch m=base;
            auto c=press;
            setup(m,m.A[i],c);
            auto ordinary=c;
            ordinary.Shoot=false;
            TestTrue("Rejected hook keeps picker",m.Preview(i,c)==m.Preview(i,ordinary));
            m.Act(i,c,dt);
            TestTrue("No running gather",m.A[i].ScoreStyle==EScoreStyle::Ordinary);
        };
        reject([](auto&,auto&,auto& c){ c.Pause=true; });
        reject([](auto& m,auto&,auto&){ m.HoldFrame=.1f; });
        reject([](auto&,auto& p,auto&){ p.FinishClip="OB_Reverse"; });
        reject([](auto&,auto& p,auto&){ p.Velocity={}; });
        reject([&](auto&,auto& p,auto&){ p.Velocity=f*.5; });
        reject([&](auto&,auto& p,auto&){ p.Velocity=-f*4; });
        reject([&](auto&,auto&,auto& c){ c.Move=side; });
        reject([](auto&,auto&,auto& c){ c.Shoot=false; });
        reject([](auto&,auto&,auto& c){ c.Post=false; });
        reject([](auto&,auto& p,auto&){ p.Post.Active=true; });
        reject([](auto&,auto& p,auto&){ p.DeadDribble=true; });
        reject([](auto&,auto&,auto& c){ c.Pick=true; });
        reject([](auto&,auto&,auto& c){ c.Jump=true; });
        reject([](auto&,auto&,auto& c){ c.Spin=1; });
        reject([](auto&,auto&,auto& c){ c.Pass=true; });
        reject([](auto&,auto& p,auto&){ p.Lock=.2f; });
        reject([&](auto&,auto& p,auto&){ p.P-=f; });
        reject([&](auto& m,auto&,auto&){ m.Selected=i+1; });
        reject([&](auto& m,auto&,auto&){ m.Gain(j); });
        using Family=SigMoves::EFamily;
        for (auto family : {Family::PowerLay,Family::PowerDribble,Family::ShoulderBump,Family::PumpFake})
            reject([&](auto&,auto&,auto& c){ c.ContextFamily=family; });
        FMatch wall=base;
        wall.A[j].P=wall.A[j].Prev=start+f*(wall.T.Gap+.02);
        wall.A[j].Face=-f;
        TestTrue("Hook preview under pressure",wall.Preview(i,press)=="LAYUP");
        for (int tick=0; tick<=28; ++tick) wall.Act(i,tick ? FCommands{} : press,dt);
        TestTrue("Contested release",wall.Contested && wall.Scoop &&
            wall.A[j].P==wall.A[j].Prev && ((wall.Origin-start)|f)<.04);
        base.Act(i,press,dt);
        TestTrue("Live before cancellation",a.ScoreStyle==EScoreStyle::RunningHook);
        a.Cancel();
        TestTrue("Cancel clears gather",!a.Post.Hook && a.ScoreStyle==EScoreStyle::Ordinary);
        base.Act(i,press,dt);
        TestTrue("Reactivated before restart",a.ScoreStyle==EScoreStyle::RunningHook);
        base.Start(team,119,nullptr,300,false);
        for (int k : base.Players()) TestTrue("Clean restart",base.A[k].ScoreStyle==EScoreStyle::Ordinary);
    }
    return passed;
}

CORE_TEST(ReachByInch, "Core.ReachByInch")
bool ReachByInch::RunTest(const FString&) {
    for (int team : {0,1}) {
        FMatch m;
        m.Start(0,119,nullptr,300,false);
        const int i=3*team, j=3-i;
        m.Gain(i);
        m.Phase=EPlay::Dunk;
        auto& q=m.A[j];
        q.Face=m.Rim(team).GetSafeNormal()*-1.;
        q.P={0.,0.};
        q.NormalJump=true;
        q.Air=m.T.Jump*.5f;
        m.A[i].P=q.P+q.Face;
        auto& d=m.Data[j];
        d.Block=85;
        d.Hidden.CourtInches=0;
        d.HeightInches=0;
        const auto unknown=RimProtection::Protection(m,j);
        TestTrue("Unknown measurements grant no assignment credit",
            !RimProtection::InteriorMatch(d,d) && !d.InchesOver(m.Data[i]));
        d.HeightInches=72;
        d.Hidden.CourtInches=77;
        TestEqual("Measured overrides take precedence",d.CourtInches(),77);
        d.Hidden.CourtInches=0;
        double prev=0;
        for (int h=66;h<=86;++h) {
            d.HeightInches=h;
            TestEqual("Roster inches survive the fallback",d.CourtInches(),h);
            const double top=RimProtection::HighPoint(m,j,q);
            TestTrue("Every measured inch raises the peak",top>prev);
            TestTrue("Unknown height cannot outrank a measured defender",unknown<RimProtection::Protection(m,j));
            prev=top;
            for (bool forward : {false,true}) {
                q.ForwardRig=forward;
                FBlockContact hit;
                const FVector high(q.P,top+.001), low(q.P,top-.001);
                TestFalse("No rig can block above the forecast",hit.Sweep(m,j,high,high));
                TestTrue("Both rigs can reach the predicted height",hit.Sweep(m,j,low,low));
            }
        }
    }
    return passed;
}

CORE_TEST(InKeyProtection, "Core.InKeyProtection")
bool InKeyProtection::RunTest(const FString&) {
    const FName six[]={"val_kovacs","camille_laurent","sina_taufa",
                       "dani_reyes","amara_okafor","mina_takahashi"};
    for (int team : {0,1}) {
        FMatch m;
        m.Start(-1,119,six,180,true);
        m.ConfigureQuickMatch();
        const int h=m.First(team), d=m.First(1-team);
        m.Gain(h);
        m.Live=5;
        m.Clock=m.T.Possession-3;
        m.Phase=EPlay::Carry;
        const auto rim=m.Rim(team), in=rim.GetSafeNormal();
        for (int k=0;k<3;++k) {
            m.A[h+k].Cancel();
            m.A[d+k].Cancel();
            m.A[d+k].Mark=h+k;
            m.A[h+k].Mark=d+k;
            m.A[d+k].Face=in*-1.;
            m.A[h+k].P=rim-in*6.+V2(0,k*2.-1.);
            m.A[d+k].P=m.A[h+k].P+in;
            m.Data[d+k].Hidden.RimHelp=60; // no designated paint anchor
            m.Data[d+k].Block=k==2 ? 99 : 70;
            m.Data[d+k].Hidden.CourtInches=k==2 ? 85 : 76;
        }
        m.Ball=m.A[h].P=rim-in*2.6;
        m.A[d+1].P=rim-in*1.9;
        TestTrue("Higher-ranked help is outside",RimProtection::Protection(m,d+2)>RimProtection::Protection(m,d+1));
        HoopsAI::PlanTeam(m,m);
        TestEqual("Local help protects the rim",m.Audit.Trio.PaintGuard,d+1);
        m.A[d+1].Stun=.2f;
        HoopsAI::PlanTeam(m,m);
        TestEqual("Stunned help is unavailable",m.Audit.Trio.PaintGuard,-1);
    }
    return passed;
}

CORE_TEST(PostSize, "Core.PostSize")
bool PostSize::RunTest(const FString&) {
    for (int team : {0,1}) {
        auto station = [&](int height, int guard, int power, bool blocked=false) {
            FMatch m;
            m.Start(0, 1, nullptr, 300, false);
            const int i = team * 3, j = 3 - i;
            m.Live = 3;
            m.Gain(i);
            const V2 in = m.Rim(team).GetSafeNormal();
            for (int k : m.Players()) m.A[k].P = {0, double(k)};
            auto& p = m.A[i];
            p.P = p.Prev = m.Ball = m.Rim(team) - in * 3.6;
            p.Face = -in;
            p.Mark = j;
            const V2 start = m.A[j].P = p.P + in * m.T.Gap;
            if (blocked) m.A[j+1].P = start + in * m.T.Body;
            m.Data[i].Hidden.CourtInches = height;
            m.Data[j].Hidden.CourtInches = guard;
            m.Data[i].Power = power;
            m.Data[j].Power = 70;
            FCommands c;
            c.Post = true;
            for (int tick=0; tick<72; ++tick)
                TestTrue("Hold for two bumps", m.PostUp(i,c,1.f/60));
            TestTrue("Still in contact", p.Post.Contact == j);
            return (m.A[j].P - start) | in;
        };
        const double big=station(81,70,70), same=station(76,76,70), small=station(70,81,70);
        const double strong=station(70,81,85), weak=station(81,70,55), wall=station(81,70,85,true);
        std::printf("Post team %d, two bumps (m): big %.4f same %.4f small %.4f strong %.4f weak %.4f wall %.4f\n",
                    team,big,same,small,strong,weak,wall);
        TestTrue("Size affects actual displacement", big > same && same > small && small > 0);
        TestTrue("Post force follows measured height", station(80,84,70)<same && station(72,69,70)>same);
        TestTrue("One inch of leverage is independent of absolute heights",
            station(73,72,70)==station(80,79,70) && station(73,72,70)>same);
        TestTrue("Equal leverage within and across old boundaries",station(79,84,70)==station(70,75,70));
        const double medium=station(79,84,70);
        TestTrue("An intermediate mismatch yields less",small<medium && medium<same);
        TestTrue("Power dominates size", strong > big && weak == 0);
        TestTrue("Cannot push through another player", wall == 0);
    }
    return passed;
}

namespace {
constexpr float scoreDt=1.f/60;
void scoreStart(FMatch& m,int team,int lane,double range) {
    const FName six[]={"kira","defne_aksoy","ari","kai","amara_okafor","tala_dizon"};
    m.Start(team,119,six,180,false);
    RimBridge::ConfigureMatch(m,false);
    RimBridge::ConfigureLive(m);
    const int i=team*3;
    m.Live=3;
    m.Gain(i);
    m.Selected=i;
    m.Dribbling=true;
    for(int j:m.Players()){
        auto& q=m.A[j];
        q.Cancel();
        q.P=q.Prev={0.,double(j)-3};
        q.Velocity={};
        if(j!=i)q.Lock=6;
    }
    auto& p=m.A[i];
    p.Face=V2(1,.2*lane).GetSafeNormal()*(team?-1.:1.);
    p.P=p.Prev=m.Ball=m.Rim(team)-p.Face*range;
    p.Velocity=p.Face*4;
    // Half court help outside the lane, not a breakaway.
    auto& help=m.A[3-i];
    help.P=help.Prev=p.P+p.Face*.5+V2(-p.Face.Y,p.Face.X)*2.2;
}
}

CORE_TEST(PostClock,"Core.PostClock")
bool PostClock::RunTest(const FString&)
{
    for (int hz:{60}) for (int team:{0,1})
    // Negative budget is the same-range ordinary fade without a backdown.
    for (float budget:{-.32f,.21f,.32f,.48f,.63f,.72f,.79f,2.f})
    {
        FMatch m;
        scoreStart(m,team,1,3.6);
        const int i=3*team;
        auto& p=m.A[i];
        p.Face=-p.Face;
        p.Velocity={};
        const float dt=1.f/hz;
        const bool turn=budget>0;
        m.Clock=FMath::Abs(budget)+dt;
        FCommands post;
        post.Post=turn;
        m.Step(dt,post);
        TestTrue("Backing before press",p.Post.Backing()==turn);
        float edge=0, target=0, launch=0;
        int shots=0, release=-1;
        const auto bound=ShotOpenness::OnRelease.AddLambda([&](const FMatch& game,int who,
            const FShotGrade& grade,const ShotOpenness::FRead& open)
        {
            if (&game!=&m) return;
            ++shots;
            TestTrue("Turn retained",who==i && (p.PostTurnS>0)==turn && p.Finish==EFinish::Fade &&
                p.ScoreStyle==EScoreStyle::Ordinary);
            launch=m.Height(i);
            TestTrue("First edge graded",grade.Band==FShotGrade::EBand::Early &&
                FMath::Abs(open.OffsetS+open.Release.TargetS-edge)<.0001f);
        });
        float peak=0, maxStep=0;
        for (int t=0;t<2*hz;++t)
        {
            FCommands c;
            c.Post=release<0;
            c.Shoot=t==0;
            c.ShootHeld=t<9*hz/60;
            c.Release=t==9*hz/60 || t==11*hz/60;
            const float h=m.Height(i), z=m.Z;
            if (t==9*hz/60) edge=p.Hold+dt;
            m.Step(dt,c);
            if (!t) target=m.ShotTarget(i);
            const float lift=m.Height(i);
            if (turn) maxStep=FMath::Max(maxStep,FMath::Abs(lift-h));
            if (release<0 && shots)
            {
                release=t;
                std::printf("post %d %d %.2f tick %d target %.3f root %.4f %.4f ball %.4f %.4f edge %.3f pct %.2f made %d lock %.3f\n",
                    hz,team,budget,t,target,h,lift,z,m.Z,edge,m.ChancePct,int(m.Made),p.Lock);
                const int due=FMath::Min(FMath::CeilToInt((target-.0001f)*hz),
                    FMath::CeilToInt((budget-.0001f)*hz)-2);
                TestEqual("Deadline or target",t,turn ? due : 9*hz/60);
                TestTrue("Fade flight",m.Phase==EPlay::Shot && p.Pose=="Fadeaway" &&
                    FMath::Abs(m.ShotPoint(m.Elapsed/m.Duration).Z-m.Z)<.001f);
                TestEqual("Recovery unchanged",p.Lock,28.f/60,.001);
                TestEqual("Only established turns retain this post landing",p.PostReleaseLift>=0,turn);
                TestEqual("Clock runs",m.Clock,FMath::Abs(budget)-(t+1)*dt,.0001);
                if (turn)
                {
                    TestEqual("Release from current lift",lift,launch,.001);
                    if (!team && hz==60 && budget==.63f)
                        TestEqual("Preserve rushed block window",lift,.235556,.001);
                    TestEqual("Guard socket relative to feet",m.ShotPoint(0).Z-lift,1.949579,.001);
                    TestTrue("Hand follows through",FMath::Abs(m.ShotPoint(0).Z-z)<12*dt);
                }
                else TestEqual("Ordinary fade unchanged",lift,1.28,.001);
            }
            if (release>=0)
            {
                peak=FMath::Max(peak,lift);
                if (t-release==hz/2)
                {
                    TestTrue("Landed",lift==0);
                    TestTrue("Within authored apex",peak<=1.281f);
                    TestTrue("Continuous rise and fall",maxStep<12*dt);
                    if (turn && budget<.5f) TestTrue("No second takeoff",peak<.1f);
                    if (turn && budget==.63f) TestTrue("Keep rising",peak>launch);
                }
                if (t-release>=hz/2 && m.BoxScore[i].Attempts) break;
            }
        }
        TestEqual("One attempt",m.BoxScore[i].Attempts,1);
        TestEqual("Credit shooter",m.Score[team],m.BoxScore[i].Points);
        ShotOpenness::OnRelease.Remove(bound);
        TestEqual("One release",shots,1);
    }
    return passed;
}

CORE_TEST(PostDeadlineContest,"Core.PostDeadlineContest")
bool PostDeadlineContest::RunTest(const FString&)
{
    bool airborneBlock[2]={};
    for (int hz:{60}) for (int team:{0,1}) for (bool forward:{false,true})
    for (float budget:{.32f,.63f})
    {
        FName slots[]={"kira","defne_aksoy","ari","amara_okafor","kai","tala_dizon"};
        const int i=team*3, j=3-i;
        if (forward!=(team==1)) {
            const FName temp=slots[0];
            slots[0]=slots[3];
            slots[3]=temp;
        }
        FMatch m;
        m.Start(team,119,slots,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        m.Live=3;
        m.Gain(i);
        m.Selected=i;
        m.Dribbling=true;
        const float dt=1.f/hz;
        const int due=FMath::CeilToInt((budget-.0001f)*hz)-2;
        const V2 in=m.Rim(team).GetSafeNormal();
        auto& p=m.A[i];
        auto& q=m.A[j];
        for (int k:m.Players()) {
            auto& a=m.A[k];
            a.Cancel();
            a.P=a.Prev={0.,double(k)-3};
            a.Velocity={};
            if (k!=i) a.Lock=6;
        }
        p.P=p.Prev=m.Ball=m.Rim(team)-in*3.6;
        p.Face=q.Face=-in;
        q.P=q.Prev=p.P+in*.75;
        m.Clock=budget+dt;
        FCommands c;
        c.Post=true;
        m.Step(dt,c);
        TestTrue("Established backdown",p.Post.Backing());
        int shots=0;
        const auto hook=ShotOpenness::OnRelease.AddLambda([&](const FMatch& game,int who,
            const FShotGrade& grade,const ShotOpenness::FRead& open) {
            if (&game!=&m) return;
            ++shots;
            TestTrue("Grade first edge before the deadline",who==i && p.PostTurnS>0 &&
                grade.Band==FShotGrade::EBand::Early && FMath::Abs(open.OffsetS+open.Release.TargetS-.15f)<.0001f);
        });
        float maxStep=0;
        for (int t=0;t<2*hz;++t) {
            c.Post=t<=due;
            c.Shoot=!t;
            c.ShootHeld=t<9*hz/60;
            c.Release=t==9*hz/60;
            if (t==due-hz/6) {
                q.Lock=0;
                m.BeginJump(j,-in,dt,false,-in*4.3);
            }
            const float before=m.Height(i);
            m.Step(dt,c);
            maxStep=FMath::Max(maxStep,FMath::Abs(m.Height(i)-before));
            if (t<due) TestTrue("No premature attempt",!shots && m.Phase==EPlay::Carry);
            if (t==due) {
                std::printf("contest %d %d %d %.2f t%d shots%d contested%d air%.3f pct%.5f made%d z%.4f h%.4f\n",
                    hz,team,int(forward),budget,t,shots,int(m.Contested),q.Air,m.ChancePct,int(m.Made),m.ShotPoint(0).Z,m.Height(i));
                TestTrue("Live contested fade",shots==1 && m.Phase==EPlay::Shot && m.Contested && q.Air>0 &&
                    m.Clock>0 && m.Clock<=dt+.0001f && m.Fading);
                TestTrue("Lower release has an ascending arc",m.ShotPoint(0).Z<m.T.Hand+m.ReleaseOffset(i,EFinish::Fade).Z &&
                    m.ShotPoint(.1f).Z>m.ShotPoint(0).Z);
            }
            if (m.BoxScore[i].Attempts) break;
        }
        ShotOpenness::OnRelease.Remove(hook);
        TestTrue("Exactly one field goal attempt",shots==1 && m.BoxScore[i].Attempts==1);
        if (m.BlockedAttempt && m.Height(i)>0) {
            airborneBlock[team]=true;
            TestTrue("Block preserves airborne recovery",p.Pose=="Fadeaway" && p.PostReleaseLift>=0);
        }
        std::printf("result blocked%d step%.5f lift%.5f\n",int(m.BlockedAttempt),maxStep,m.Height(i));
        TestTrue("Continuous through contest",maxStep<12*dt);
        auto cancelled=p;
        cancelled.Cancel();
        TestTrue("Cancel clears release",cancelled.PostReleaseLift<0 && !cancelled.PostReleaseSpeed && !cancelled.JumperButtonS);
        m.Start(team,119,slots,180,false);
        for (const auto& a:m.ActiveAthletes())
            TestTrue("Clean rematch",a.PostReleaseLift<0 && !a.PostReleaseSpeed && !a.RetreatHeld &&
                a.RetreatWaitS<0 && a.ScoreStyle==EScoreStyle::Ordinary);
    }
    TestTrue("Airborne rushed shots can be blocked in both directions",airborneBlock[0] && airborneBlock[1]);
    return passed;
}

CORE_TEST(ScoreInterruptions,"Core.ScoreInterruptions")
bool ScoreInterruptions::RunTest(const FString&)
{
    for (int i:{0,3})
    {
        // A baseline scoop and a replayed rim press can use the same clip without the style.
        for (bool replay:{false,true})
        {
            FMatch m;
            scoreStart(m,i/3,1,2.25);
            auto& p=m.A[i];
            const V2 in(0,i ? -1. : 1.);
            p.Face=in;
            p.P=p.Prev=m.Ball=m.Rim(i/3)-in*(replay ? 2.25 : 1.25);
            p.Velocity=in*4;
            m.A[3-i].P=m.A[3-i].Prev={0,5};
            FCommands c;
            c.Move=in;
            c.ShootHeld=true;
            c.Shoot=!replay;
            c.ScoreMove=replay;
            if (replay) p.RimPress=.001f;
            m.Act(i,c,scoreDt);
            TestTrue("Ordinary reverse stays untagged",p.Lay && p.MoveClip=="OB_Reverse" &&
                p.ScoreStyle==EScoreStyle::Ordinary);
        }
        for (bool established:{false,true})
        {
            FMatch m;
            scoreStart(m,i/3,1,3.6);
            auto& p=m.A[i];
            p.Face=-p.Face;
            p.Velocity={};
            FCommands c;
            c.Post=true;
            if (established) TestTrue("Enter backdown",m.PostUp(i,c,scoreDt) && p.Post.Backing());
            c.Shoot=c.ShootHeld=c.ScoreMove=true;
            m.Act(i,c,scoreDt);
            TestTrue("Only established post turns",p.Finish==EFinish::Fade && (p.PostTurnS>0)==established &&
                p.ScoreStyle==EScoreStyle::Ordinary);
        }
        enum Case { Pause, PauseEdge, Stop, Cancel, Lift, Screen, Reach, Special, LostEdge, HeldOnly, Again };
        for (auto mode:{Pause,PauseEdge,Stop,Cancel,Lift,Screen,Reach,Special,LostEdge,HeldOnly,Again})
        {
            FMatch m;
            RetreatStart(m,i);
            auto& p=m.A[i];
            for (int t=0;t<=32;++t)
            {
                auto c=RetreatInput(m,i,t);
                if (mode==HeldOnly) c.Shoot=false;
                if (mode==LostEdge && t==15) c.Release=true;
                if (t==19)
                {
                    if (mode==Pause) m.Paused=true;
                    if (mode==PauseEdge) c.Pause=true;
                    if (mode==Stop) m.HoldFrame=.01f;
                    if (mode==Cancel) p.Cancel();
                    if (mode==Lift) c.ShootHeld=false;
                    if (mode==Screen) c.CallScreen=true;
                    if (mode==Reach) c.Reach=true;
                    if (mode==Special) c.Ultimate=true;
                    if (mode==Again) c.Release=true;
                }
                if (mode==Again && t==21) c.Shoot=true;
                m.Step(scoreDt,c);
                m.Paused=false;
                if (t==18 && mode!=LostEdge && mode!=HeldOnly)
                    TestTrue("Fresh press buffered",p.RetreatHeld);
                if (t==19) TestTrue(FString::Printf(TEXT("Interruption %d clears pending shot"),int(mode)),!p.RetreatHeld);
            }
            TestTrue(FString::Printf(TEXT("No delayed gather after interruption %d"),int(mode)),!p.Hold && p.ScoreStyle==EScoreStyle::Ordinary);
        }
        for (bool fade:{false,true})
        {
            FMatch m;
            scoreStart(m,i/3,1,fade ? 5.5 : 2.25);
            auto& p=m.A[i];
            FCommands c;
            c.Move=fade ? -p.Face : p.Face;
            c.ScoreMove=c.ShootHeld=true;
            m.Step(scoreDt,c);
            TestTrue("Held level alone cannot select a finish",!p.Hold && !p.Lay && p.ScoreStyle==EScoreStyle::Ordinary);
            c.Shoot=c.Pause=true;
            m.Step(scoreDt,c);
            TestTrue("Pause edge disallows style selection",p.ScoreStyle==EScoreStyle::Ordinary);
        }
    }
    return passed;
}

CORE_TEST(ScoreMovePair, "Core.ScoreMovePair")
bool ScoreMovePair::RunTest(const FString&) {
    for (int team : {0,1}) for (int lane : {-1,1}) {
        FMatch m;
        scoreStart(m,team,lane,5.5);
        const int i=team*3;
        auto& p=m.A[i];
        auto& guard=m.A[3-i];
        guard.P=guard.Prev=p.P+p.Face*1.2;
        FCommands c;
        c.Move=-p.Face;
        c.ShootHeld=c.ScoreMove=true;
        TestTrue("Held alone stays ordinary",m.Preview(i,c)=="STEP-BACK");
        c.Shoot=true;
        m.HoldFrame=.1f;
        TestTrue("Stop blocks fade",m.Preview(i,c)=="STEP-BACK");
        m.HoldFrame=0;
        const auto seed=m.Rand.GetCurrentSeed();
        for (bool modified : {false,true,false}) {
            c.ScoreMove=modified;
            const auto preview=m.Preview(i,c);
            TestTrue("Preview preserves state",m.Rand.GetCurrentSeed()==seed && !p.Hold &&
                p.ScoreStyle==EScoreStyle::Ordinary && p.P==p.Prev && m.Ball==p.P);
            FMatch actual=m;
            actual.Step(scoreDt,c);
            const auto& shot=actual.A[i];
            TestTrue("Press under pressure",shot.Hold && shot.ScoreStyle==
                (modified ? EScoreStyle::OneLegFade : EScoreStyle::Ordinary));
            TestTrue("Retreat preview follows the press",preview=="FADEAWAY" && shot.DirectionLocked==!modified &&
                preview==actual.Preview(i,{}));
        }
    }
    for(int team:{0,1}) for(int lane:{-1,1}) for(bool fade:{false,true})
    for(int mode:{0,1,2}){
        FMatch m;
        scoreStart(m,team,lane,fade?5.5:2.25);
        const int i=team*3;
        auto& p=m.A[i];
        const auto start=p.P,in=p.Face;
        const bool on=mode==2;
        const auto style=!on?EScoreStyle::Ordinary:fade?EScoreStyle::OneLegFade:EScoreStyle::SpinLayup;
        // Ordinary lay timing is .38 s. The spin reserves its .62 s support.
        const int release=fade?(on?36:77):(on?37:22);
        // The ordinary step is a released backward flick, not a held fade.
        if (fade && !on) p.ShotStick={in,-in,0,.15f};
        int lift=-1;
        double speed=0;
        for(int t=0;t<=release;t++){
            FCommands c;
            c.Move=fade?(on?-in:V2()):in;
            c.Shoot=t==0;
            c.ShootHeld=t<36;
            c.Release=t==36;
            if(mode)c.ScoreMove=on && t==0;
            if (!t) {
                const auto preview=m.Preview(i,c);
                TestTrue("Press preview",fade ? preview==(on ? "FADEAWAY" : "STEP-BACK") :
                    preview=="LAYUP  / TURBO + DRIVE");
            }
            m.Step(scoreDt,c);
            TestTrue("Owner and release",m.Owner==i && m.Phase==(t<release?EPlay::Carry:EPlay::Shot));
            TestTrue("Latch through last held sample",p.ScoreStyle==(t<release?style:EScoreStyle::Ordinary));
            if(!t){
                if(on && fade) TestTrue("Grounded fade entry",m.Height(i)==0);
                if(fade) TestTrue("Retreat picker",p.Finish==(on?EFinish::Fade:EFinish::StepBack) && !p.PostTurnS);
                else TestTrue("Physical lay and lane",p.Lay && p.Left==(lane>0) &&
                    p.MoveClip==(on?"OB_Reverse":"OB_Finger_Roll") && m.Height(i)==0);
            }
            if(lift<0 && m.Height(i)>.0001f)lift=t;
            if(on && !fade && t>=12){
                if(t==12)speed=p.Velocity|in;
                TestTrue("Airborne carry",speed>1 && FMath::Abs((p.Velocity|in)-speed)<.002);
            }
        }
        if(on)TestTrue("Lift after support",lift==(fade?17:11));
        // A native lay spends the unused fraction of the release tick in flight.
        const double follow=!fade && !on ? (23*scoreDt-.38)*(p.Velocity|in) : 0.;
        TestEqual("Travel",(p.P-start)|in,fade?(on?-.75:-1.17):1.65+follow,.002);
    }
    return passed;
}

CORE_TEST(ScoreMoveGuards, "Core.ScoreMoveGuards")
bool ScoreMoveGuards::RunTest(const FString&) {
    for(int team:{0,1}){
        FMatch m;
        scoreStart(m,team,-1,4.5);
        auto& p=m.A[team*3];
        m.A[3-team*3].P=m.A[3-team*3].Prev={0,5};
        p.Velocity={};
        FCommands c;
        c.Move=p.Face;
        for(int t=0;t<90 && (m.Rim(team)-p.P).Size()>2.24;t++)m.Step(scoreDt,c);
        c.Shoot=c.ShootHeld=c.ScoreMove=true;
        m.Step(scoreDt,c);
        TestTrue("Drive from rest",p.ScoreStyle==EScoreStyle::SpinLayup);
    }
    enum Case { OpenLane, Help, Slow, Still, Tap, Lost, Restart, Late, Post, Sig, Down, Lock, NoPress, Cpu };
    for(int team:{0,1}) for(auto mode:{OpenLane,Help,Slow,Still,Tap,Lost,Restart,Late,Post,Sig,Down,Lock,NoPress,Cpu}){
        FMatch m;
        const bool fade=mode==Still || mode==Tap || mode==Late || mode==Lost;
        scoreStart(m,team,1,fade?5.5:mode==Help?2.8:2.25);
        const int i=team*3;
        auto& p=m.A[i];
        auto& q=m.A[3-i];
        const auto in=p.Face;
        if(mode==OpenLane)q.P=q.Prev={0,5};
        if(mode==Help)q.P=q.Prev=p.P+in*.9+V2(-in.Y,in.X)*1.13;
        if(mode==Slow)p.Velocity=in*2;
        if(mode==Still)p.Velocity={};
        if(mode==Down)p.Down=.4f;
        if(mode==Lock)p.Lock=.4f;
        FCommands c;
        c.Shoot=c.ShootHeld=mode!=NoPress;
        c.ScoreMove=mode!=Late;
        c.Move=fade?-in:in;
        c.Post=mode==Post;
        c.SigHeld=mode==Sig;
        if(mode==Cpu){
            m.Selected=i+1;
            m.Act(i,c,scoreDt);
        }else m.Step(scoreDt,c);
        if(mode==OpenLane || mode==Restart)
            TestTrue("Legal spin",p.ScoreStyle==EScoreStyle::SpinLayup && p.MoveClip=="OB_Reverse");
        else if(mode==Tap || mode==Lost)
            TestTrue("Legal fade",p.ScoreStyle==EScoreStyle::OneLegFade);
        else TestTrue("No false selection",p.ScoreStyle==EScoreStyle::Ordinary);
        if(mode==Help)TestTrue("Euro owns help",p.MoveClip=="OB_Euro_Step");
        if(mode==Tap || mode==Late){
            c.Shoot=false;
            c.ScoreMove=true;
            c.Release=mode==Tap;
            c.ShootHeld=!c.Release;
            m.Step(scoreDt,c);
            TestTrue("Tap or late modifier",mode==Tap?p.Pose=="PumpFake":p.Finish==EFinish::Fade && p.DirectionLocked && p.ScoreStyle==EScoreStyle::Ordinary);
        }
        if(mode==Lost)m.Gain(3-i);
        if(mode==Restart)scoreStart(m,team,-1,2.25);
        if(mode!=OpenLane)TestTrue("No stale style",m.A[i].ScoreStyle==EScoreStyle::Ordinary);
    }
    return passed;
}

namespace {
void flightStart(FMatch& m,int team,int lane,double range,double speed,bool hook=false) {
    const FName six[]={"kai","nour_el_sayed","dani_reyes","freya_lindqvist","mina_takahashi","val_kovacs"};
    FName slots[6];
    for(int j=0;j<6;j++)slots[j]=six[(j+3*team)%6];
    if (hook) { slots[team*3]="val_kovacs"; slots[5-team*3]="kai"; }
    m.Start(team,1,slots,180,false);
    RimBridge::ConfigureMatch(m,false);
    RimBridge::ConfigureLive(m);
    const int i=team*3;
    m.Live=274.f/60;
    m.Gain(i);
    m.Selected=i;
    m.Dribbling=true;
    for(int j:m.Players()){
        auto& q=m.A[j];
        q.Cancel();
        q.P=q.Prev={0.,double(j)-3};
        q.Velocity={};
        if(j!=i)q.Lock=6;
    }
    auto& p=m.A[i];
    p.Face=V2(1,.35*lane).GetSafeNormal()*(team?-1.:1.);
    p.P=p.Prev=m.Ball=m.Rim(team)-p.Face*range;
    p.Velocity=p.Face*speed;
    auto& help=m.A[3-i];
    help.P=help.Prev=p.P+p.Face*.5+V2(-p.Face.Y,p.Face.X)*2.3;
}
}

CORE_TEST(SpinLanding, "Core.SpinLanding")
bool SpinLanding::RunTest(const FString&) {
    enum Case { Clear, Short, NoSpeed, Helper, Traffic, Cancel, Change, Down, Reverse, Finger };
    for(int hz:{60}) for(int team:{0,1}) for(int lane:{-1,1})
    for(auto mode:{Clear,Short,NoSpeed,Helper,Traffic,Cancel,Change,Down,Reverse,Finger}){
        const float dt=1.f/hz;
        const int i=team*3;
        const bool spin=mode!=Reverse && mode!=Finger;
        FMatch m;
        flightStart(m,team,mode==Reverse?10*lane:lane,mode==Short?1.85:2.25,mode==Short?6.5:4.);
        auto& p=m.A[i];
        const V2 in=p.Face;
        const int edge=mode==Short?1:hz*3/5;
        const int release=(spin?37:22)*(hz/60);
        for(int t=0;t<=release;t++){
            if(t==hz/3 && (mode==Helper || mode==Traffic)){
                auto& q=m.A[mode==Helper?3-i:i+1];
                q.P=q.Prev=m.Rim(team)+in*.23;
            }
            FCommands c;
            c.Move=in;
            c.Shoot=t==0;
            c.ShootHeld=t<edge;
            c.Release=t==edge;
            c.ScoreMove=spin && !t;
            m.Step(dt,c);
            if(!t)TestTrue("Picker",p.MoveClip==(mode==Finger?"OB_Finger_Roll":"OB_Reverse") &&
                p.ScoreStyle==(spin?EScoreStyle::SpinLayup:EScoreStyle::Ordinary));
            if(t<release)TestTrue("Carry",m.Phase==EPlay::Carry);
        }
        TestTrue("One legal release",m.Phase==EPlay::Shot && m.Scoop &&
            p.P.Equals(m.Origin+p.Velocity*(spin?0.:23*dt-.38),.0001) &&
            p.SpinFollow==spin && p.ScoreStyle==EScoreStyle::Ordinary);
        const V2 at=p.P,origin=m.Origin;
        const double speed=p.Velocity|in;
        const float lock=p.Lock;
        if(spin) TestTrue("Earned exit",speed>1.);
        // Identical shot state with only the follow-through disabled.
        FMatch control=m;
        control.A[i].SpinFollow=false;
        if(mode==Cancel)p.Cancel();
        if(mode==Change){m.Gain(3-i); control.Gain(3-i);}
        if(mode==NoSpeed)p.Velocity={};
        if(mode==Down)p.Down=.15f;
        const bool carry=mode==Clear || mode==Short || !spin;
        for(int t=1;t<=int(lock*hz)+1;t++){
            // A full-speed finger roll can meet the baseline braking
            // limit just before landing. Spin still has clear floor.
            const V2 next=p.P+HoopsAI::CourtVelocity(m,i,p.Velocity,dt)*dt;
            FCommands c;
            m.Step(dt,c);
            control.Step(dt,c);
            TestTrue("No extra lock or runout",p.Lock==control.A[i].Lock &&
                m.Runout[i].Kind==FMatch::FRunout::None && !m.OffCourt(i));
            if(mode==Down)TestTrue("Knockdown discards spin",!p.SpinFollow && p.Velocity.IsNearlyZero());
            if(mode!=Change)TestTrue("Independent flight",m.Ball==control.Ball &&
                m.Z==control.Z && m.Origin==origin && m.Made==control.Made &&
                m.ChancePct==control.ChancePct && m.Phase==control.Phase);
            if(carry && m.Height(i)>0) {
                if(spin) TestEqual("Ballistic carry",(p.P-at)|in,speed*t*dt,.001);
                else TestTrue("Ordinary flight preserves its own bounded stride",p.P.Equals(next,.0001));
            }
            if(mode==Traffic || mode==Helper){
                const auto& q=m.A[mode==Helper?3-i:i+1];
                TestTrue("No crossing",((q.P-p.P)|in)>=m.T.Body-.001);
            }
            if(!carry && mode!=Traffic && mode!=Helper && p.Lock)
                TestTrue("No borrowed momentum",p.P==at);
        }
        if(carry)TestTrue("Brake on contact",m.Height(i)==0 && p.Velocity.Size()<speed);
        TestTrue("Control restored",!p.Lock && !p.SpinFollow);
    }
    return passed;
}


CORE_TEST(ScoringRecovery,"Core.ScoringRecovery")
bool ScoringRecovery::RunTest(const FString&) {
    for (int hz:{60}) for (int team:{0,1}) for (bool hook:{false,true}) {
        const int i=team*3, j=3-i, rate=hz/60, release=(hook ? 28 : 37)*rate;
        const float dt=1.f/hz;
        FMatch base;
        flightStart(base,team,1,hook ? 2. : 2.25,hook ? 6. : 4.,hook);
        const auto in=base.A[i].Face;
        const auto start=base.A[i].P;
        for (int t=0;t<=release;++t) {
            FCommands c;
            c.Move=in;
            c.Post=c.Turbo=hook && !t;
            c.Shoot=!t;
            c.ShootHeld=hook ? !t : t<36*rate;
            c.Release=!hook && t==36*rate;
            c.ScoreMove=!hook && !t;
            const FVector old(base.Ball,base.Z);
            base.Step(dt,c);
            if (!t) TestTrue("Distinct gather",base.A[i].ScoreStyle==
                (hook ? EScoreStyle::RunningHook : EScoreStyle::SpinLayup));
            if (t==release) {
                const auto& p=base.A[i];
                TestTrue("Single follow",base.Phase==EPlay::Shot && p.SpinFollow==!hook &&
                    (p.HookCarryS>0)==hook && p.ScoreStyle==EScoreStyle::Ordinary);
                TestTrue("Continuous release",FVector::Distance(old,FVector(base.Ball,base.Z))<12*dt);
                TestTrue("Flight starts on the shot path",
                    FVector::Distance(base.ShotPoint(base.Elapsed/base.Duration),FVector(base.Ball,base.Z))<.0001);
            }
        }
        for (int mode=0;mode<4;++mode) {
            FMatch m=base;
            auto& p=m.A[i];
            const V2 at=p.P;
            if (mode==0) p.Down=.15f;
            if (mode==1) m.Knock(1<<i,.15f);
            if (mode==2) p.Stun=.12f;
            if (mode==3) m.Gain(j);
            for (int t=1;t<=6*rate;++t) {
                m.Step(dt,{});
                TestTrue("Interruption discards both recoveries",!p.SpinFollow && !p.HookCarryS &&
                    p.Velocity.IsNearlyZero() && p.P==at);
            }
        }
        auto& p=base.A[i];
        const V2 origin=base.Origin;
        int landed=-1;
        for (int t=1;t<=hz/2;++t) {
            base.Step(dt,{});
            if (landed<0 && (hook ? !p.HookCarryS : !base.Height(i))) {
                landed=release+t;
                std::printf("follow %d %d %d release %d land %d approach %.5f travel %.5f\n",
                    hz,team,int(hook),release,landed,(origin-start)|in,(p.P-origin)|in);
                TestTrue("Advances into landing",((p.P-origin)|in)>.06);
            }
            if (base.Phase==EPlay::Shot)
                TestTrue("Fixed release point",base.Origin==origin);
        }
        TestTrue("Movement restored",landed>release && !p.HookCarryS && !p.SpinFollow && !p.Lock);
    }
    return passed;
}

CORE_TEST(UserPutback,"Core.UserPutback")
bool UserPutback::RunTest(const FString&) {
    for (int i:{0,3}) for (int scenario=0;scenario<5;++scenario)
    {
        FMatch m;
        RetreatStart(m,i);
        m.Human=m.Selected=-1;
        auto& p=m.A[i];
        const V2 rim=m.Rim(m.Team), in=rim.GetSafeNormal();
        p.P=p.Prev=m.Ball=rim-in*.8;
        m.Data[i].Finish=scenario==1 ? 95 : 42;
        m.Data[i].Power=90;
        m.Data[i].Style.Dunk=0;
        for (int j:m.Opponents(i)) m.A[j].P=m.A[j].Prev=-rim;
        for (int j:m.Teammates(i)) m.A[j].Down=1;
        auto& mark=m.A[3-i];
        mark.P=mark.Prev=rim;
        mark.Face=-in;
        mark.Fuel=m.T.MaxTurbo;
        if (scenario==0) mark.P=mark.Prev=-rim;
        if (scenario==3) {
            auto& wing=m.A[i+1];
            wing.Down=0;
            wing.P=wing.Prev=rim-in*(m.ThreeLine()+.2);
            m.Data[i+1].Range=98;
        }
        m.Phase=EPlay::Loose;
        m.RimHit=true;
        m.Secure(i);
        if (scenario==4) m.Clock=.45f;
        m.Decide(i,m,1.f/60,nullptr);
        const auto c=m.Plans[i].Edge;
        if (scenario==3) TestTrue("Safe kick to open shooter",c.Pass && c.PassTarget==i+1);
        else if (scenario==2) TestTrue("Weak finisher sells a fake",c.BoardAction==EBoardAction::Fake);
        else TestTrue("Open, powerful or urgent finish",c.BoardAction==EBoardAction::Lay);
        m.Act(i,c,1.f/60);
        TestTrue("Choice is consumed once",!p.ReadBoard);
        if (scenario==2) TestTrue("Fake avoids automatic layup",p.Pose=="PumpFake" && !p.Lay);
    }
    for (int i:{0,3}) for (int scenario=0;scenario<7;++scenario)
    {
        FMatch m;
        RetreatStart(m,i);
        auto& p=m.A[i];
        const V2 rim=m.Rim(m.Team), in=rim.GetSafeNormal();
        for (int j:m.Opponents(i)) m.A[j].P=m.A[j].Prev=-rim;
        m.Data[i].Style.Dunk=scenario==0 ? 0 : 100;
        m.Data[i].Finish=95;
        m.Phase=EPlay::Loose;
        m.RimHit=true;
        m.Selected=i+1;
        p.P=p.Prev=m.Ball=rim-in*(scenario==1 ? 1.8 : .8);
        if (scenario==2) m.A[3-i].P=rim;
        if (scenario==3 || scenario==4) p.Air=.15f;
        if (scenario==5) m.Human=m.Selected=-1;
        m.Secure(i);
        if (scenario==5) {
            TestTrue("CPU waits for the second effort read",!m.Put && !p.Lay && p.ReadBoard);
            m.Decide(i,m,1.f/60,nullptr);
            m.Act(i,m.Plans[i].Edge,1.f/60);
            TestTrue("CPU dunks the open board",m.Put && m.Phase==EPlay::Dunk);
            continue;
        }
        TestTrue("Control follows the rebound without a forced layup",m.Selected==i && !p.Lay);
        if (scenario==3) m.A[3-i].P=rim;
        for (int t=0;t<90 && m.Phase==EPlay::Carry;++t) {
            FCommands c;
            if (scenario==6 && !t) { c.Pass=true; c.PassTarget=i+1; }
            p.Lock=FMath::Max(0.f,p.Lock-1.f/60);
            m.Act(i,c,1.f/60);
            if (p.Air) TestTrue("Land before dunking",m.Phase!=EPlay::Dunk);
        }
        if (scenario==4) TestTrue("Open board becomes a real dunk",m.Phase==EPlay::Dunk && m.Put);
        else if (scenario==6) TestTrue("Explicit outlet wins",p.Throw.Left || m.Phase==EPlay::Pass);
        else TestTrue("Keep the ball",m.Owner==i && m.Phase==EPlay::Carry && !p.Committed && !p.Lay && !m.Put);
    }
    return true;
}

CORE_TEST(ScoringRebound,"Core.ScoringRebound")
bool ScoringRebound::RunTest(const FString&) {
    // The carom passes above the center's reach at tick four, then
    // drops into his hands if the guard misses that window.
    for (int team:{0,1}) for (int late:{0,9}) for (bool wide:{false,true}) {
        FMatch m;
        m.Start(-1,119,nullptr,180,false);
        const int guard=team*3+1, center=(1-team)*3;
        m.Gain(team*3);
        m.Live=3;
        m.Phase=EPlay::Shot;
        m.Ball=m.Rim(team)*.8;
        m.Z=3.67f;
        m.Loose(m.Owner,true);
        LooseRace::Launch(m,FVector(0,0,-2.4));
        m.Leader=m.Selected=center;
        for (auto& p:m.ActiveAthletes()) p.Lock=10;
        for (int i:{guard,center}) {
            auto& p=m.A[i];
            auto& row=m.Data[i];
            row.HeightInches=78;
            row.Hidden.CourtInches=i==guard ? 72 : 84;
            row.Vertical=i==guard ? 99 : 50;
            p.VerticalM=row.VerticalBonusM();
            p.P=m.Ball+V2(0,i==center ? -.35 : wide ? .65 : .35);
            p.Lock=0;
        }
        const float peak=m.T.JumpLift+m.A[guard].VerticalM;
        TestTrue("Equal lift favors size",m.BoardReach(center,peak)>m.BoardReach(guard,peak));
        TestTrue("Reaching sideways spends extension",m.BoardReach(guard,peak,.65f)<m.BoardReach(guard,peak,.35f));
        for (int t=0;t<16 && m.Phase==EPlay::Loose;++t) {
            for (int i:{guard,center})
                m.A[i].Air=.5f*m.T.Jump+(t-3-(i==guard ? late : 0))/60.f;
            m.Travel(1.f/60);
            if (t==3) TestTrue("Only the aligned guard at peak can touch the high board",
                (m.Phase==EPlay::Carry)==(!late && !wide));
        }
        const int winner=late || wide ? center : guard;
        TestTrue("Jump timing and position decide the actual rebound",
            m.Phase==EPlay::Carry && m.Owner==winner && m.BoxScore[winner].Rebounds==1);
    }
    for (int hz:{60}) for (int team:{0,1}) for (bool hook:{false,true}) {
        const int i=team*3, j=3-i, rate=hz/60, release=(hook ? 28 : 37)*rate;
        const float dt=1.f/hz;
        FMatch m;
        flightStart(m,team,1,hook ? 2. : 2.25,hook ? 6. : 4.,hook);
        auto& p=m.A[i];
        auto& q=m.A[j];
        const auto in=p.Face;
        int block=-1;
        for (int t=0;t<=release+hz/2;++t) {
            FCommands c;
            c.Move=in;
            c.Post=c.Turbo=hook && !t;
            c.Shoot=!t;
            c.ShootHeld=hook ? !t : t<36*rate;
            c.Release=!hook && t==36*rate;
            c.ScoreMove=!hook && !t;
            if (t==release-19*rate) {
                q.P=q.Prev=m.Rim(team)+in*(hook ? -.44 : .18);
                q.Face=-in;
            }
            if (t==release-(hook ? 0 : 7*rate)) {
                q.Lock=0;
                m.BeginJump(j,{},dt,false);
            }
            m.Step(dt,c);
            if (t==release) TestTrue("Live stroke under challenge",m.Phase==EPlay::Shot &&
                m.Scoop && m.Origin==p.P && q.Air>0 && (hook ? p.HookCarryS>0 : p.SpinFollow));
            if (m.BlockedAttempt) { block=t; break; }
        }
        TestTrue("One airborne block",block>release && m.Phase==EPlay::Loose &&
            m.ReboundAvailable && m.BoxScore[i].Attempts==1 && m.BoxScore[j].Blocks==1);
        TestTrue("Block respects the recovery",!p.HookCarryS && (hook ?
            !p.SpinFollow && p.Velocity.IsNearlyZero() : p.SpinFollow && m.Height(i)>0));
        for (int k:m.Players()) if (k!=i) m.A[k].Lock=0;
        for (int t=0;t<3*hz && m.Phase==EPlay::Loose;++t) m.Step(dt,{});
        TestTrue("Real rebound resolves the possession",m.Phase==EPlay::Carry &&
            !m.ReboundAvailable && m.BoxScore[m.Owner].Rebounds==1 &&
            !p.SpinFollow && !p.HookCarryS && p.ScoreStyle==EScoreStyle::Ordinary);
        std::printf("rebound %d %d %d block %d board %d\n",hz,team,int(hook),block,m.Owner);
    }
    return passed;
}

CORE_TEST(ScoreRecovery, "Core.ScoreRecovery")
bool ScoreRecovery::RunTest(const FString&) {
    for (int team:{0,1}) {
        const int i=team*3;
        enum Path { Fade, Spin, Between, Hook };
        for (auto path:{Fade,Spin,Between,Hook}) {
            FMatch m;
            if (path==Between) RetreatStart(m,i);
            else scoreStart(m,team,1,path==Fade ? 5.5 : path==Hook ? 1.9 : 2.25);
            auto& p=m.A[i];
            p.Pose="Layup_L";
            p.LayReleaseLift=FHooper::LayPeakM;
            p.LayFollowSpan=p.PoseTime=.5f;
            TestTrue("Free during airborne recovery",p.Free() && !p.Landing && m.Height(i)==.62f);
            FCommands c;
            if (path==Between) c=RetreatInput(m,i,0);
            else {
                c.Move=path==Fade ? -p.Face : p.Face;
                c.Shoot=c.ShootHeld=c.ScoreMove=true;
                c.Post=c.Turbo=path==Hook;
            }
            auto cold=c;
            cold.Shoot=false;
            TestTrue("Recovery keeps picker",m.Preview(i,c)==m.Preview(i,cold));
            FMatch stock=m;
            m.Act(i,c,scoreDt);
            c.ScoreMove=false;
            stock.Act(i,c,scoreDt);
            const auto& q=stock.A[i];
            TestTrue(FString::Printf(TEXT("Recovery rejects variant %d"),int(path)),
                p.ScoreStyle==EScoreStyle::Ordinary && !p.RetreatHeld);
            TestTrue("Recovery retains ordinary action",p.Finish==q.Finish && p.MoveClip==q.MoveClip &&
                p.P==q.P && p.Hold==q.Hold && m.Height(i)==stock.Height(i));
        }
        // Keeping the modifier down through the pass must not turn the queued step into a fade.
        FMatch held;
        RetreatStart(held,i);
        FMatch edge=held;
        for (int t=0;t<=27;++t) {
            auto c=RetreatInput(edge,i,t);
            edge.Step(scoreDt,c);
            c.ScoreMove=true;
            held.Step(scoreDt,c);
            const auto& p=held.A[i];
            const auto& q=edge.A[i];
            TestTrue("Held modifier preserves transfer",p.ScoreStyle==EScoreStyle::BetweenRetreat &&
                p.P==q.P && p.Hold==q.Hold && p.MoveClip==q.MoveClip && held.Ball==edge.Ball);
            if (t==27) TestTrue("Shooting step on exit",p.Hold && p.Finish==EFinish::StepBack);
        }
        FMatch post;
        scoreStart(post,team,1,3.6);
        auto& a=post.A[i];
        a.Face=-a.Face;
        a.Velocity={};
        FCommands c;
        c.Post=true;
        post.PostUp(i,c,scoreDt);
        c.Shoot=c.ShootHeld=c.ScoreMove=true;
        post.Act(i,c,scoreDt);
        TestTrue("Established turn",a.PostTurnS>0 && a.ScoreStyle==EScoreStyle::Ordinary);
        c.Shoot=false;
        for (int t=1;t<12;++t) post.Act(i,c,scoreDt);
        post.Clock=scoreDt;
        c.ShootHeld=false;
        c.Release=true;
        post.Act(i,c,scoreDt);
        TestTrue("Post keeps rushed release",post.Phase==EPlay::Shot);
    }
    return passed;
}

CORE_TEST(OneLegRelease, "Core.OneLegRelease")
bool OneLegRelease::RunTest(const FString&) {
    enum Path { OneLeg, StockFade, Step, Spin };
    for(int team:{0,1}) for(auto path:{OneLeg,StockFade,Step,Spin})
    for(int edge=1;edge<=61;edge++){
        FMatch m;
        scoreStart(m,team,team?-1:1,path==Spin?2.25:5.5);
        const int i=team*3;
        const auto& p=m.A[i];
        const auto dir=p.Face;
        // Directional shots latch even an early edge. Only the unlocked
        // one-leg request may still cancel into a pump.
        if (path==Step) m.A[i].ShotStick={dir,-dir,0,.15f};
        const bool tap=path==OneLeg && edge<9;
        const int last=tap?edge:path==Spin?37:path==Step?77:
            FMath::Clamp(edge,36,60);
        float offset=0,stepRelease=0;
        int shots=0;
        const auto hook=ShotOpenness::OnRelease.AddLambda([&](const FMatch& game,int who,
            const FShotGrade&,const ShotOpenness::FRead& read){
            if(&game==&m && who==i){offset=read.OffsetS; ++shots;}
        });
        for(int t=0;t<=last;t++){
            FCommands c;
            c.Move=path==Step?V2():path==Spin?dir:-dir;
            c.Stance=path==StockFade;
            c.Shoot=t==0;
            c.ScoreMove=!t && (path==OneLeg || path==Spin);
            c.ShootHeld=t<edge;
            c.Release=t==edge;
            const float h=m.Height(i),z=m.Z;
            m.Step(scoreDt,c);
            if(path==Step && !t)
            {
                const auto* profile=m.T.StepBacks.Find(p.MoveClip);
                if(!TestTrue("Step release profile",profile!=nullptr)) return false;
                stepRelease=profile->ShotReleaseS;
            }
            if(team==0 && edge==12 && (t==0 || t==12 || t==22 || t==36))
                std::printf("lift path=%d t=%d shot=%d h=%.4f z=%.4f edge=%.4f offset=%.4f\n",
                    int(path),t,int(m.Phase==EPlay::Shot),m.Height(i),m.Z,p.JumperButtonS,offset);
            if(t<last)TestTrue("Ball retained",m.Owner==i && m.Phase==EPlay::Carry && !shots);
            if(path==OneLeg && !tap){
                TestTrue("Continuous gather and socket",FMath::Abs(m.Height(i)-h)<.18f &&
                    (!t || FMath::Abs(m.Z-z)<.2f));
                if(t<=16)TestTrue("Grounded plant",m.Height(i)<.0001f);
                if(t==17)TestTrue("Rise from support",m.Height(i)>0 && m.Height(i)<.02f);
            }
            if(path==Spin && t<=11)TestTrue("Spin support",t<11?m.Height(i)==0:m.Height(i)>0);
        }
        ShotOpenness::OnRelease.Remove(hook);
        TestTrue("Release or tap",tap?(!shots && p.Pose=="PumpFake"):
            (shots==1 && m.Phase==EPlay::Shot));
        if(path==Step)
            TestEqual("First edge graded against step clip",offset,edge*scoreDt-stepRelease,.0002f);
        else if(!tap && path!=Spin)
            TestEqual("First edge graded",offset,FMath::Min(edge,60)*scoreDt-.6f,.0002f);
        TestTrue("Latch cleared",!p.JumperButtonS && p.ScoreStyle==EScoreStyle::Ordinary);
    }
    return passed;
}

CORE_TEST(FadeRhythm,"Core.FadeRhythm")
bool FadeRhythm::RunTest(const FString&)
{
    for (int hz:{60}) for (int team:{0,1}) for (bool post:{false,true})
    for (int late:{0,12,24})
    {
        const int i=3*team, scale=hz/60;
        const float dt=1.f/hz;
        FMatch m;
        scoreStart(m,team,team?-1:1,post?3.6:5.5);
        auto& p=m.A[i];
        const auto in=p.Face;
        if (post) {
            p.Face=-in;
            p.Velocity={};
            FCommands enter;
            enter.Post=true;
            m.Step(dt,enter);
        }
        int apex=-1, due=-1;
        float previous=0, before=0;
        for (int t=0;t<3*hz;++t) {
            FCommands c;
            c.Post=post;
            if (!post) c.Move=-in;
            c.Shoot=!t;
            c.ScoreMove=!post && !t;
            c.ShootHeld=!t || t<due;
            c.Release=t==due;
            m.Step(dt,c);
            if (!t) {
                TestTrue("Real fade",p.Finish==EFinish::Fade &&
                    (post ? p.PostTurnS>0 : p.ScoreStyle==EScoreStyle::OneLegFade));
                apex=FMath::CeilToInt((m.ShotTarget(i)-.0001f)*hz);
                due=apex+late*scale;
            }
            const float h=m.Height(i);
            TestTrue("Bounded stride",h<=1.2801f && FMath::Abs(h-previous)<8*dt);
            if (t<due) TestTrue("No automatic shot before edge",m.Phase==EPlay::Carry);
            if (t==apex) {
                TestEqual("Authored apex",h,1.28,.0001);
                FMatch lost=m;
                lost.Gain(3-i);
                TestTrue("No lingering gather",!lost.A[i].Hold && !lost.A[i].PostTurnS &&
                    lost.A[i].ScoreStyle==EScoreStyle::Ordinary && lost.A[i].PostReleaseLift<0);
                const float ball=m.Z;
                m.Paused=true;
                m.Step(dt,FCommands{});
                m.Paused=false;
                TestTrue("Pause freezes flight",m.Height(i)==h && m.Z==ball);
            }
            if (t>apex && t<=due && h>0) TestTrue("No held apex",h<previous);
            if (t==due) {
                TestTrue("Release at edge",m.Phase==EPlay::Shot && p.PostReleaseLift>=0);
                TestEqual("Release follows hand",m.ShotPoint(0).Z-h,1.949579,.001);
                TestEqual("Recovery lock",p.Lock,28.f/60,.001);
            }
            if (t==due+1) {
                // The ascent and fall have different accelerations. Compare
                // the release tangents after removing each half-tick bias.
                const float gravity=2*1.28f/FMath::Square(28.f/60);
                const float up=late ? gravity : 2*1.28f/((20.f/60)*(16.f/60));
                const float incoming=(previous-before)/dt-.5f*up*dt;
                const float outgoing=(h-previous)/dt+.5f*gravity*dt;
                TestEqual("Continuous vertical speed",incoming,outgoing,.002);
                TestEqual("Actual release tangent",outgoing,-gravity*late/60,.002);
            }
            if (t==due+28*scale) {
                TestTrue("Touchdown within lock",h<.0001f);
                break;
            }
            before=previous;
            previous=h;
        }
    }
    return passed;
}

CORE_TEST(FadeLateContest,"Core.FadeLateContest")
bool FadeLateContest::RunTest(const FString&)
{
    for (int hz:{60}) for (int team:{0,1})
    {
        const int i=team*3,j=3-i,scale=hz/60;
        const float dt=1.f/hz;
        FMatch m;
        scoreStart(m,team,1,5.5);
        auto& p=m.A[i];
        auto& q=m.A[j];
        const auto in=p.Face;
        for (int t=0;t<=hz+20*scale;++t)
        {
            FCommands c;
            c.Move=-in;
            c.ScoreMove=c.Shoot=!t;
            c.ShootHeld=t<hz;
            c.Release=t==hz;
            if (t==52*scale)
            {
                // Let either clock expire during the descent, before any edge.
                for (bool game:{false,true})
                {
                    FMatch expired=m;
                    if (game) { expired.Time=2*dt; expired.Score[0]=1; }
                    else expired.Clock=2*dt;
                    for (int k=0;k<12*scale;++k)
                    {
                        FCommands hold=c;
                        hold.Release=k==8*scale;
                        hold.ShootHeld=k<8*scale;
                        expired.Step(dt,hold);
                        TestTrue("No late attempt after expiry",expired.Phase!=EPlay::Shot &&
                            !expired.BoxScore[i].Attempts && !expired.HornAttempt);
                    }
                    TestTrue("Clock ends gather",game ? expired.Phase==EPlay::Final :
                        expired.Phase!=EPlay::Carry || expired.Owner!=i);
                }
                q.P=q.Prev=p.P+in*1.25;
                q.Face=-in;
                q.Lock=0;
                m.BeginJump(j,-in,dt,false);
            }
            m.Step(dt,c);
            if (t==hz) TestTrue("Late shot leaves a descending hand",m.Phase==EPlay::Shot &&
                m.Contested && q.Air>0 && p.PostReleaseSpeed<0 && m.ShotPoint(0).Z<2.30 &&
                m.ShotPoint(.1f).Z>m.ShotPoint(0).Z);
            if (m.BlockedAttempt) break;
        }
        TestTrue("One real block",m.Phase==EPlay::Loose && m.BlockedAttempt &&
            m.ReboundAvailable && m.BoxScore[i].Attempts==1 && m.BoxScore[j].Blocks==1);
        for (int k:m.Players()) if (k!=i) m.A[k].Lock=0;
        for (int t=0;t<3*hz && m.Phase==EPlay::Loose;++t) m.Step(dt,{});
        TestTrue("Playable rebound",m.Phase==EPlay::Carry && !m.ReboundAvailable &&
            m.BoxScore[m.Owner].Rebounds==1);
    }
    return passed;
}

CORE_TEST(OneLegInterrupt, "Core.OneLegInterrupt")
bool OneLegInterrupt::RunTest(const FString&) {
    enum Case { Lost, Expired, Repeat, Block, GameExpired };
    for(int team:{0,1}) for(auto mode:{Lost,Expired,Repeat,Block,GameExpired}){
        FMatch m;
        scoreStart(m,team,1,5.5);
        const int i=team*3;
        const auto& p=m.A[i];
        const auto dir=p.Face;
        auto& q=m.A[3-i];
        if(mode==Expired)m.Clock=.35f;
        if(mode==GameExpired){m.Time=.35f; m.Score[0]=1;}
        if(mode==Block){
            auto& defender=m.Data[3-i];
            defender.Block=95;
            defender.Vertical=85;
            q.VerticalM=defender.VerticalBonusM();
            q.P=q.Prev=p.P+dir*.72; q.Face=-dir;
        }
        for(int t=0;t<=40;t++){
            FCommands c;
            c.Move=-dir;
            c.ScoreMove=t==0;
            c.Shoot=!t || (mode==Repeat && t==16);
            c.ShootHeld=t<12 || (mode==Repeat && t>=16 && t<36);
            c.Release=t==12 || (mode==Repeat && t==36);
            if(t==16 && mode==Lost)m.Gain(3-i);
            if(t==26 && mode==Block){q.Lock=0; m.BeginJump(3-i,-dir,scoreDt,false,-dir*4.3);}
            m.Step(scoreDt,c);
            if(t==12)TestTrue("Committed input",p.ScoreStyle==EScoreStyle::OneLegFade &&
                FMath::Abs(p.JumperButtonS-.2f)<.0001f);
            if(mode==Lost || mode==Expired || mode==GameExpired){
                TestTrue("No phantom shot",m.Phase!=EPlay::Shot);
                if(m.Owner!=i || m.Phase!=EPlay::Carry)break;
            }else if(t>=12 && t<36)TestEqual("Keep first edge",p.JumperButtonS,.2f,.0001f);
            else if(t==36)TestTrue("Real shot",m.Phase==EPlay::Shot && !m.Perfect);
        }
        if(mode==GameExpired)TestTrue("No shot after final horn",m.Phase==EPlay::Final && !m.HornAttempt);
        if(mode==Block)TestTrue("Timed contest can block",m.BlockedAttempt);
        TestTrue("No stale latch",!p.JumperButtonS && p.ScoreStyle==EScoreStyle::Ordinary);
    }
    return passed;
}

CORE_TEST(EuroCarry, "Core.EuroCarry")
bool EuroCarry::RunTest(const FString&)
{
    for (int rate:{1}) for (int team:{0,1}) for (int lane:{-1,1}) for (bool lead:{false,true})
    {
        const float dt=scoreDt/rate;
        FMatch m;
        const int i=team*3;
        scoreStart(m,team,lane,lead ? 5.8 : 2.8);
        auto& p=m.A[i];
        const V2 in=p.Face, side(-in.Y,in.X), start=p.P;
        auto& help=m.A[3-i];
        help.P=help.Prev=start+(lead ? -in*.2+side*1.3 : in*.9+side*1.13);
        double last=0, flight=0;
        float span=0;
        bool sell=false, transfer=false, landed=false;
        int release=0;
        for (int t=1;t<=120*rate;++t)
        {
            FCommands c;
            c.Move=in;
            c.Shoot=t==1;
            c.ScoreMove=!lead;
            c.ShootHeld=t<30*rate;
            c.Turbo=lead && c.ShootHeld;
            c.Release=t==30*rate;
            const V2 before=p.P;
            m.Step(dt,c);
            if (t==1 && !TestTrue("Selected Euro",p.MoveClip=="OB_Euro_Step" && p.Lay)) break;
            if (t==1) span=p.LaySpan;
            const double speed=((p.P-before)|in)/dt;
            if (p.Lay)
            {
                const double across=((p.P-start)|side)*lane;
                if (across>.05) sell=true;
                if (sell && across<0) transfer=true;
                if (last>0) TestTrue("Loaded stride",speed>0 && last-speed<2*m.Braking(i)*dt);
            }
            if (m.Height(i)>0)
            {
                if (!flight) flight=speed;
                TestTrue("Carry through apex",speed>0 && FMath::Abs(speed-flight)<.05);
            }
            if (!release && m.Phase==EPlay::Shot)
            {
                release=t;
                TestTrue("Original meter and origin",t*dt>=span && (t-1)*dt<span &&
                    FMath::Abs((m.Rim(team)-m.Origin).Size()-.6)<.001);
                TestTrue("Euro only",!p.SpinFollow && !p.HookCarryS && m.Scoop && p.MoveClip=="OB_Euro_Step");
                std::printf("euro %d %d %d %d tick %d grade %.5f perfect %d made %d\n",
                    rate*60,team,lane,int(lead),t,m.ChancePct,m.Perfect,m.Made);
                FMatch stopped=m;
                stopped.A[i].Stun=.2f;
                TestTrue("No carry through stun",!stopped.ContinueRun(i,dt));
            }
            if (release && m.Height(i)<=0)
            {
                landed=speed>=0 && speed<last;
                break;
            }
            last=speed;
        }
        TestTrue("Both cuts, release and landing",sell && transfer && release && landed);
    }
    return passed;
}

CORE_TEST(EuroBlock, "Core.EuroBlock")
bool EuroBlock::RunTest(const FString&)
{
    const FName six[]={"val_kovacs","nour_el_sayed","dani_reyes","kai","freya_lindqvist","mina_takahashi"};
    for (int rate:{1}) for (int team:{0,1}) for (int lane:{-1,1})
    {
        const float dt=scoreDt/rate;
        const int i=team*3,j=3-i;
        FName slots[6];
        for (int k=0;k<6;++k) slots[k]=six[(k+i)%6];
        FMatch m;
        m.Start(team,1,slots,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        m.Live=287.f/60;
        m.Gain(i);
        m.Selected=i;
        m.Dribbling=true;
        for (int k:m.Players())
        {
            auto& q=m.A[k];
            q.Cancel();
            q.P=q.Prev={0.,double(k)-3};
            q.Velocity={};
            if (k!=i) q.Lock=6;
        }
        auto& p=m.A[i];
        auto& help=m.A[j];
        const V2 in=V2(1,.2*lane).GetSafeNormal()*(team?-1.:1.),side(-in.Y,in.X);
        p.Face=in;
        p.P=p.Prev=m.Ball=m.Rim(team)-in*5.8;
        p.Velocity=in*4;
        help.P=help.Prev=p.P-in*.2+side*1.3;
        const int due=rate==1 ? 79 : 157;
        for (int t=1;t<=due+20*rate && !m.BlockedAttempt;++t)
        {
            FCommands c;
            c.Move=in;
            c.Shoot=t==1;
            c.Turbo=c.ShootHeld=t<30*rate;
            c.Release=t==30*rate;
            if (t==due-19*rate)
            {
                help.P=help.Prev=m.Rim(team)-in*.02;
                help.Face=-in;
            }
            if (t==due-2*rate)
            {
                help.Lock=0;
                m.BeginJump(j,{},dt,false);
            }
            m.Step(dt,c);
            if (t==due) TestTrue("Live Euro under challenge",p.MoveClip=="OB_Euro_Step" &&
                m.Phase==EPlay::Shot && m.Scoop && help.Air>0 && m.Height(i)>0 && m.Contested);
        }
        TestTrue("One blocked Euro",m.BlockedAttempt && m.Phase==EPlay::Loose &&
            m.ReboundAvailable && m.BoxScore[i].Attempts==1 && m.BoxScore[j].Blocks==1);
    }
    return passed;
}

CORE_TEST(CrossShot, "Core.CrossShot")
bool CrossShot::RunTest(const FString&) {
    constexpr float dt = 1.f / 60;
    for (int side : {-1, 1}) for (bool tap : {false, true}) {
        FMatch m;
        m.Start(0, 1, nullptr, 300, false);
        m.Live = 3;
        m.Gain(0);
        m.Selected = 0;
        auto& p = m.A[0];
        for (int j : m.Players()) m.A[j].P = {-6, double(j)};
        p.P = p.Prev = m.Ball = m.Rim(0) - V2(6, 0);
        p.Face = {1, 0};
        m.Dribbling = true;
        FCommands c;
        c.Move = {0, double(side)};
        m.Act(0,c,dt);
        c.Move={};
        m.Act(0,c,dt);
        c.Shoot = c.ShootHeld = true;
        for (int i = 0; i < 24; ++i) {
            c.Shoot = i == 0;
            c.Release = tap && i == 3;
            c.ShootHeld = !tap || i < 3;
            m.Act(0, c, dt);
            m.Travel(dt);
            TestTrue("Bounce precedes the meter", p.CrossShot.Side == side && !p.Hold &&
                     p.ShotCue() == EShotCue::None);
        }
        TestTrue("Plant on requested side", p.P.Y * side > .8 && p.Left == (side < 0));
        m.Act(0, c, dt);
        TestTrue("Release cannot cancel the sidestep", !p.CrossShot.Side && p.DeadDribble &&
                 p.Hold>0 && p.DirectionLocked && m.CanJumpPass(0));
        TestTrue("First release survives the bounce", (p.JumperButtonS>0)==tap);
    }
    for (int mode : {0,1,2,3}) {
        FMatch m;
        m.Start(0,1,nullptr,300,false);
        m.Live=3;
        m.Gain(0);
        m.Selected=0;
        auto& p=m.A[0];
        for (int j:m.Players()) m.A[j].P={-6,double(j)};
        p.P=p.Prev=m.Ball=m.Rim(0)-V2(6,0);
        p.Face={0,1};
        m.Dribbling=true;
        FCommands c;
        c.Move=mode==0 ? V2(-1,0) : V2(0,-1);
        m.Act(0,c,dt);
        if (mode>=2) {
            c.Move={};
            for(int n=0;n<(mode==2?8:16);n++)m.Act(0,c,dt);
        }
        c.Shoot=c.ShootHeld=true;
        m.Act(0,c,dt);
        TestTrue("Relative hold, flick and expiry",p.Finish==(mode<2 ? EFinish::Fade :
                 mode==2 ? EFinish::StepBack : EFinish::Jumper));
        if(mode==3)continue;
        c={};c.Release=true;
        m.Act(0,c,dt);
        TestTrue("No pump escape",p.Hold>0 && m.CanJumpPass(0));
        c={};c.Pass=true;c.PassTarget=1;
        m.Act(0,c,dt);
        TestTrue("Can pass out",p.JumpPassAge>=0 && !p.DirectionLocked);
    }
    return passed;
}

// Isolate the downcourt steal from release-hand and error-roll scenarios.
CORE_TEST(Downcourt, "Core.Downcourt")
bool Downcourt::RunTest(const FString&) {
    for (bool defended : {false, true}) {
        FMatch m;
        m.Start(0, 97, nullptr, 180, false);
        m.Gain(0);
        m.Live = 3;
        for (int i : m.Players()) {
            auto& p = m.A[i];
            p.Cancel();
            p.P = p.Prev = {-6., double(i)};
            p.Velocity = {};
            p.Face = {-1, 0};
        }
        m.A[0].P = m.Ball = {};
        m.A[0].Face = {1, 0};
        m.A[1].P = {6, 0};
        m.Data[0].ReplacesMove = "Chest:Pass";
        m.Data[4].Steal = 95;
        if (defended) m.A[4].P = m.A[4].Prev = {4, 0};
        m.BeginPass(0, false, {}, 1);
        m.Travel(m.Duration);
        TestEqual("Receiver or lane defender controls the ball", m.Owner, defended ? 4 : 1);
        TestEqual("Only an interception earns a steal", m.BoxScore[4].Steals, int(defended));
    }
    return passed;
}

int main(int argc, char** argv) {
    if (!CoreTest::head || !RimBridge::InitDataTables("design/AI_TUNING.json") || !RimRoster::Load()) return 2;
    int failures = 0;
    auto run = [&](CoreTest* test) {
        std::printf("%s\n", test->name);
        if (!test->RunTest(FString()) || !test->passed) ++failures;
    };
    if (argc == 1) {
        for (auto* test = CoreTest::head; test; test = test->next) run(test);
    }
    for (int i = 1; i < argc; ++i) {
        auto* test = CoreTest::head;
        while (test && std::string_view(test->name) != argv[i]) test = test->next;
        if (!test) {
            std::fprintf(stderr, "Missing test: %s\n", argv[i]);
            return 2;
        }
        run(test);
    }
    return failures ? 1 : 0;
}

#include "StrokeView.h"
CORE_TEST(StrokeViewCheck,"Core.StrokeContinuity")
bool StrokeViewCheck::RunTest(const FString&)
{
    using namespace StrokeView;
    for(int side:{0,1}) for(int rate:{1})
    {
        FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if(side) for(int j=0;j<3;++j) Swap(six[j],six[j+3]);
        FMatch m;
        m.Start(side,side?7:1,six,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        const float dt=1.f/(60*rate);
        auto prev=Read(m);
        FSample start;
        FMatch steer,cutoff;
        bool loaded=false, thrown=false, settled=false;
        bool crossed=false;
        V2 exit{};
        const double radius=.01*CarryBounce::RadiusCm;
        int floor=0, receive=0, hand=0;
        for(int t=0;t<=310*rate;++t)
        {
            FCommands c;
            c.Analog=true;
            const double axis=t>=276*rate?-1.:t>=110*rate&&t<260*rate?.8:0.;
            c.Move=V2(side?-axis:axis,0);
            if(t==260*rate)
            {
                start=prev;
                TestTrue("Incoming ordinary flight",start.VelocityValid && start.Vz<0 &&
                    start.Stage==EStage::OrdinaryDown && !start.Hand);
                c.ScoreMove=c.Pick=true;
                c.Take=SigMoves::ETake::DirectQuick;
            }
            c.Shoot=t==276*rate;
            c.ShootHeld=t>=276*rate;
            m.Step(dt,c);
            auto v=Read(m,&prev,dt);
            TestTrue("No unresolved contact",v.Stage!=EStage::Unresolved);
            if(t==260*rate) cutoff=m;
            else if(t>260*rate && !receive)
            {
                auto other=c;
                other.Move=V2(0,side?-1.:1.);
                cutoff.Step(dt,other);
                TestTrue("Lateral pressure cannot claim an airborne transfer",
                    V2::Distance(cutoff.Ball,v.Position)<.00002 && std::abs(cutoff.Z-v.Z)<.00002 &&
                    cutoff.Split.Stage==m.Split.Stage);
            }
            if(t>=260*rate && !loaded)
            {
                // The uncommanded center follows the carrier. After acquisition
                // the measured tangent belongs to the ball, including across impact.
                const double time=(t-260*rate+1)*double(dt);
                const double impact=std::sqrt(start.Vz*start.Vz+19.62*(start.Z-radius));
                const double hit=(start.Vz+impact)/9.81;
                const double up=FMath::Max(0.,time-hit);
                const double z=up>0 ? radius+up*(.77*impact-4.905*up) :
                    start.Z+time*(start.Vz-4.905*time);
                const V2 xy=start.Position+start.Velocity*(time-.1*up);
                TestTrue("Incoming flight is uninterrupted",V2::Distance(xy,v.Position)<.00002 &&
                    std::abs(v.Z-z)<.00002 && v.Z>=radius-.00001);
                if(t==260*rate) steer=m;
                else
                {
                    FCommands other;
                    other.Move=V2(0,side?-1.:1.);
                    steer.Step(dt,other);
                    TestTrue("New steering cannot redirect the free ball",
                        V2::Distance(steer.Ball,v.Position)<.00002 && std::abs(steer.Z-v.Z)<.00002);
                }
                if(v.Stage==EStage::Load)
                    TestTrue("Grounded physical return",up>0 && v.Vz>0 &&
                        m.Height(3*side)==0 && v.Hand==v.Source && v.Hand!=0);
            }
            if(v.Stage==EStage::SplitDown || v.Stage==EStage::SplitUp)
            {
                if(!thrown) exit=m.Split.Exit;
                else
                {
                    TestTrue("No second horizontal impulse",V2::Distance(v.Velocity,exit)<.0001);
                    if(prev.Stage==v.Stage && !crossed && prev.Age>dt)
                        TestEqual("Free vertical acceleration",v.Vz-prev.Vz,-9.81*dt,.0002);
                    crossed=v.SplitFloor;
                }
                TestTrue("No penetration on split",v.Z>=radius-.00001);
            }
            if(v.Stage==EStage::Load)
            {
                if(!loaded)
                {
                    FMatch copy=m;
                    copy.Paused=true;
                    copy.Step(dt,c);
                    auto frozen=Read(copy,&v,dt);
                    TestTrue("Paused snapshot",!frozen.VelocityValid && frozen.Position==v.Position &&
                        frozen.Z==v.Z && frozen.Age==v.Age && frozen.Hand==v.Hand);
                }
                hand=v.Hand;
                loaded=true;
            }
            if(v.Stage==EStage::SplitDown || v.Stage==EStage::SplitUp)
            {
                TestTrue("Release requires load",loaded && hand && !v.Hand);
                thrown=true;
            }
            if(v.SplitFloor) ++floor;
            if(v.Received && v.Stage==EStage::Receive)
            {
                ++receive;
                TestTrue("Opposite after floor",thrown && floor==1 && v.Hand==-hand);
            }
            settled|=v.Settled;
            prev=v;
        }
        TestTrue("One completed stroke",loaded && thrown && floor==1 && receive==1 && settled && m.A[side*3].Hold);
    }
    return passed;
}

CORE_TEST(SplitLossCheck,"Core.SplitLoss")
bool SplitLossCheck::RunTest(const FString&)
{
    // Synthetic controls. Start just before the apex with the ball out of reach.
    for(int hz:{60}) for(int side:{0,1}) for(bool ordinary:{true,false})
    {
        FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if(side) for(int j=0;j<3;++j) Swap(six[j],six[j+3]);
        FMatch m;
        m.Start(side,side?7:1,six,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        const int i=3*side;
        const float dt=1.f/hz;
        m.Live=3;
        m.Gain(i);
        m.Selected=i;
        m.Clock=4;
        auto& p=m.A[i];
        p.P=p.Prev={0,0};
        p.ScoreStyle=EScoreStyle::BetweenRetreat;
        p.RetreatHeld=true;
        p.RetreatWaitS=.015f;
        m.Dribbling=true;
        auto& s=m.Split;
        s.I=i; s.Stage=ordinary?1:4; s.Left=side!=0;
        s.Rise=.108f; s.Drop=.072f;
        s.Vz=7; // A cushion timer must never become a flight velocity.
        const double G=9.81, R=.01*CarryBounce::RadiusCm;
        const V2 v(side?-4.8:4.8,1.2);
        const V2 contact(side?-1.7:1.7,.1);
        double up=0,age=0;
        if(ordinary)
        {
            auto& f=m.FreeBeat;
            f.I=i; f.Floor=.12; f.Z0=.77;
            f.V0=(R-f.Z0)/f.Floor+.5*G*f.Floor;
            up=.77*(G*f.Floor-f.V0);
            f.T=f.Floor+up/G-.5*dt;
            f.V=v/.90;
            f.Origin=contact-f.V*f.Floor;
            f.Sample(m.Ball,m.Z);
            age=f.T+dt-f.Floor;
        }
        else
        {
            const double down=1.38*s.Drop, prep=1.40*s.Rise;
            up=.77*(.5*G*down+(.375*m.Data[i].CourtInches()*.0254-R)/down);
            s.Age=float(prep+down+up/G-.5*dt);
            s.Exit=v; s.Launch=contact-v*down;
            age=double(s.Age)-prep-down;
            m.Ball=contact+v*age;
            m.Z=float(R+age*(up-.5*G*age));
            age=double(s.Age+dt)-prep-down;
            p.Hold=.11f;
            p.StepButtonS=.08f;
            p.Finish=EFinish::StepBack;
            p.Committed=true;
        }
        auto copy=m;
        copy.Paused=true;
        copy.Step(dt,{});
        TestTrue("Pause preserves incoming stroke",copy.Split.Age==s.Age && copy.FreeBeat.T==m.FreeBeat.T &&
            copy.Ball==m.Ball && copy.Z==m.Z && copy.Phase==EPlay::Carry);
        copy.Paused=false;
        m.Travel(dt);
        copy.Travel(dt);
        if(!TestTrue("Miss enters live loose race",m.Phase==EPlay::Loose && m.Spill.Footrace)) continue;
        TestTrue("No scatter or speed clamp",V2::Distance(m.Ball,contact+v*age)<.00001 &&
            FMath::Abs(m.Z-(R+age*(up-.5*G*age)))<.00001 &&
            V2::Distance(V2(m.Spill.Velocity),v)<.00001 && FMath::Abs(m.Spill.Velocity.Z-(up-G*age))<.00001);
        TestTrue("Restored trajectory",copy.Ball==m.Ball && copy.Z==m.Z &&
            (copy.Spill.Velocity-m.Spill.Velocity).Size()<.00001);
        TestTrue("Single self-loss, no award",p.SelfLosses==1 && !p.Turnovers && !m.BoxScore[i].Attempts &&
            !m.ReboundAvailable && !m.RimHit && !m.BlockedAttempt && !m.Spill.Active() && !m.Spill.Stripped &&
            m.Last==i && m.Clock==4 && !m.Elapsed);
        TestTrue("Clear both stroke and shot",!m.Dribbling && m.Split.I<0 && m.FreeBeat.I<0 &&
            m.PalmOwner<0 && !m.HandleBeat.Valid() && !p.Hold && !p.StepButtonS && !p.Committed &&
            !p.RetreatHeld && p.RetreatWaitS<0 && p.ScoreStyle==EScoreStyle::Ordinary);
        const auto at=m.Ball;
        const double z=m.Z, vz=m.Spill.Velocity.Z;
        m.Travel(dt);
        TestTrue("Gravity and initial exclusion",m.Phase==EPlay::Loose && V2::Distance(m.Ball,at+v*dt)<.00001 &&
            FMath::Abs(m.Z-(z+dt*(vz-.5*m.T.FumbleGravity*dt)))<.00001);
        for(int team:{0,1})
        {
            auto race=m;
            const int j=team*3+1;
            for(int k:race.Players()) race.A[k].P={0.,double(k)-3};
            race.A[j].P=race.Ball+v*.08;
            for(int tick=0;tick<hz && race.Phase==EPlay::Loose;++tick) race.Travel(dt);
            TestTrue("Real pickup and possession accounting",race.Phase==EPlay::Carry && race.Owner==j &&
                race.A[i].Turnovers==(team!=side) && race.A[i].LastFumble.RecoveredBy==j &&
                race.Clock==(team==side?4:race.T.Possession) && !race.A[j].Hold && !race.BoxScore[j].Rebounds);
        }
        auto dead=m;
        dead.Clock=.25f*dt;
        dead.Step(dt,{});
        TestTrue("Clock can still expire",dead.Phase==EPlay::Inbound && dead.Team!=side);
        auto horn=m;
        horn.Score[0]=2;
        horn.Time=.25f*dt;
        horn.Step(dt,{});
        TestTrue("No continuation at horn",horn.Phase==EPlay::Final && !horn.HornAttempt);
    }
    return passed;
}

CORE_TEST(SplitLossLive,"Core.SplitLossLive")
bool SplitLossLive::RunTest(const FString&)
{
    // Full live history, including both true misses and the earlier paid shot edge.
    for(int side:{0,1}) for(int r:{1}) for(bool ordinary:{true,false})
    {
        FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if(side) for(int j=0;j<3;++j) Swap(six[j],six[j+3]);
        FMatch m;
        m.Start(side,side?7:1,six,180,false);
        // This recorded input sequence depends on the original paid defender approach.
        m.DefenseRules.TurboLockdown=true;
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        const int i=3*side, at=(ordinary?255:292)*r;
        const double sign=side?-1.:1.;
        const float dt=1.f/(60*r);
        int loss=-1,recovery=-1,received=-1,held=-1,released=-1;
        for(int t=0;t<at+240*r;++t)
        {
            FCommands c;
            c.Analog=true;
            if(t>=110*r && t<at) c.Move=V2(.8,ordinary?0.:-.38)*sign;
            if(t==at) { c.Pick=c.ScoreMove=true; c.Take=SigMoves::ETake::DirectQuick; }
            if(t>=at) c.Move=ordinary?V2(-sign,0):V2(0,-sign);
            if(t>=at+16*r)
            {
                c.Move=V2(-sign,0);
                c.Shoot=t==at+16*r;
                c.ShootHeld=t<at+105*r;
                c.Release=t==at+105*r;
            }
            const int stage=m.Split.Stage;
            const V2 velocity=stage==1 ? m.FreeBeat.V*(m.FreeBeat.Rising?1.:.9) : m.Split.Exit;
            m.Step(dt,c);
            if (m.Split.Stage==5 && received<0) received=t;
            if (m.A[i].Hold && held<0) held=t;
            if (m.Phase==EPlay::Shot && m.Owner==i) { released=t; break; }
            if(m.Split.Stage==7) { TestTrue("No attached missed stroke",false); break; }
            if(loss<0 && stage && m.Phase==EPlay::Loose)
            {
                loss=t;
                const auto& p=m.A[i];
                TestTrue("Missed correct hand",stage==4 && p.SelfLosses==1 && m.Last==i);
                TestTrue("Continue incoming flight",m.Spill.Velocity.Z<=0 &&
                    V2::Distance(V2(m.Spill.Velocity),velocity)<.00001);
                TestTrue("No paid shot survives",!p.Hold && !p.RetreatHeld && !p.Committed &&
                    p.ScoreStyle==EScoreStyle::Ordinary && !m.BoxScore[i].Attempts);
            }
            if(loss>=0 && m.Phase!=EPlay::Loose)
            {
                recovery=t;
                TestTrue("Live contest ends without shot",m.Phase==EPlay::Carry || m.Phase==EPlay::Inbound);
                TestTrue("No stale attempt",!m.A[i].Hold && !m.BoxScore[i].Attempts);
                break;
            }
        }
        // C11 already receives the first leg on this reversal on both ends.
        // End zero secures the second hand. End one loses that second return.
        if (ordinary && !side)
        {
            TestTrue("Original reversal receives and shoots",received==(r==1?295:588) &&
                held==(r==1?290:578) && released==(r==1?367:732) &&
                loss<0 && !m.A[i].SelfLosses && !m.A[i].Turnovers);
        }
        else
        {
            TestTrue("Loose then resolved",loss>at && recovery>loss);
            TestTrue("Exact opposite miss",loss==(ordinary?(r==1?319:635):342*r) &&
                received<0 && released<0 && m.A[i].Turnovers==(m.Team!=side));
        }
    }
    return passed;
}

CORE_TEST(SplitLossBoundaries,"Core.SplitLossBoundaries")
bool SplitLossBoundaries::RunTest(const FString&)
{
    // Full live history, including both true misses and the earlier paid shot edge.
    for(int side:{0,1}) for(int r:{1}) for(bool ordinary:{true,false})
    {
        FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if(side) for(int j=0;j<3;++j) Swap(six[j],six[j+3]);
        FMatch m;
        m.Start(side,side?7:1,six,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        const int i=3*side, at=(ordinary?154:r==1?190:156)*r;
        const double sign=side?-1.:1.;
        const float dt=1.f/(60*r);
        int loss=-1,recovery=-1,received=-1,held=-1,released=-1;
        for(int t=0;t<at+240*r;++t)
        {
            FCommands c;
            c.Analog=true;
            if(t>=110*r && t<at) c.Move=V2(.8,0)*sign;
            if(t==at) { c.Pick=c.ScoreMove=true; c.Take=SigMoves::ETake::DirectQuick; }

            if(t>=at+16*r)
            {
                c.Move=V2(-sign,0);
                c.Shoot=t==at+16*r;
                c.ShootHeld=t<at+105*r;
                c.Release=t==at+105*r;
            }
            const int stage=m.Split.Stage;
            const V2 velocity=stage==1 ? m.FreeBeat.V*(m.FreeBeat.Rising?1.:.9) : m.Split.Exit;
            m.Step(dt,c);
            if (m.Split.Stage==5 && received<0) received=t;
            if (m.A[i].Hold && held<0) held=t;
            if (m.Phase==EPlay::Shot && m.Owner==i) { released=t; break; }
            if(t==at) TestTrue("Genuine incoming activation",m.Split.Stage==1 && !m.FreeBeat.Rising);
            if(m.Split.Stage==7) { TestTrue("No attached missed stroke",false); break; }
            if(loss<0 && stage && m.Phase==EPlay::Loose)
            {
                loss=t;
                const auto& p=m.A[i];
                TestTrue("Missed correct hand",stage==(ordinary?1:4) && p.SelfLosses==1 && m.Last==i);
                TestTrue("Continue incoming flight",m.Spill.Velocity.Z<=0 &&
                    V2::Distance(V2(m.Spill.Velocity),velocity)<.00001);
                TestTrue("No paid shot survives",!p.Hold && !p.RetreatHeld && !p.Committed &&
                    p.ScoreStyle==EScoreStyle::Ordinary && !m.BoxScore[i].Attempts);
            }
            if(loss>=0 && m.Phase!=EPlay::Loose)
            {
                recovery=t;
                TestTrue("Contested recovery charges exactly once",m.Owner!=i && m.A[i].Turnovers==1);
                TestTrue("Live contest ends without shot",m.Phase==EPlay::Carry || m.Phase==EPlay::Inbound);
                TestTrue("No stale attempt",!m.A[i].Hold && !m.BoxScore[i].Attempts);
                break;
            }
        }
        if (ordinary)
            TestTrue("Loose then resolved",loss==(r==1?192:383) && recovery>loss);
        else
            TestTrue("Opposite catch precedes hop and release",received==(r==1?237:403) &&
                held==(r==1?217:365) && released==(r==1?294:519) &&
                loss<0 && !m.A[i].SelfLosses && !m.A[i].Turnovers);
    }
    return passed;
}

CORE_TEST(SplitOpenFloor,"Core.SplitOpenFloor")
bool SplitOpenFloor::RunTest(const FString&)
{
    for(int side:{0,1}) for(int hz:{60})
    {
        FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if(side) for(int j=0;j<3;++j) Swap(six[j],six[j+3]);
        FMatch m;
        m.Start(side,side?7:1,six,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        const int i=3*side;
        const float dt=1.f/hz;
        auto prev=StrokeView::Read(m);
        bool palm=false, flight=false;
        for(int t=0;t<3*hz;++t)
        {
            FCommands c;
            c.Analog=true;
            if(t>=110*hz/60) c.Move=V2(side?-.8:.8,0);
            if(t>=130*hz/60 && m.Owner==i && m.FreeBeat.I==i)
            {
                const bool attached=prev.Stage==StrokeView::EStage::OrdinaryCatch;
                if((attached&&!palm) || (!flight && prev.Stage==StrokeView::EStage::OrdinaryDown))
                {
                    TestTrue("Real open floor",(m.A[i].P-m.A[m.NearestOpponent(i)].P).Size()>2.2);
                    auto branch=m;
                    FCommands take;
                    take.Analog=true;
                    take.Take=SigMoves::ETake::DirectQuick;
                    take.ScoreMove=true;
                    branch.Step(dt,take);
                    TestTrue("Unselected quick cannot acquire",!StrokeView::Read(branch,&prev,dt).SplitActive);
                    branch=m;
                    take.Pick=true;
                    branch.Step(dt,take);
                    auto v=StrokeView::Read(branch,&prev,dt);
                    TestTrue("Activate only on accepted action",v.SplitActive && v.SplitStarted &&
                        branch.A[i].ScoreStyle==EScoreStyle::BetweenRetreat);
                    TestTrue("Actual grip or free",attached ? v.Stage==StrokeView::EStage::Load && v.Hand!=0 : !v.Hand);
                    auto paused=branch;
                    paused.Paused=true;
                    paused.Step(dt,{});
                    auto freeze=StrokeView::Read(paused,&v,dt);
                    TestTrue("Pause holds state without another edge",freeze.SplitActive && !freeze.SplitStarted &&
                        !freeze.VelocityValid && freeze.Position==v.Position);
                    branch.Step(dt,{});
                    TestTrue("Single command edge",!StrokeView::Read(branch,&v,dt).SplitStarted);
                    if(attached) palm=true; else flight=true;
                }
            }
            m.Step(dt,c);
            prev=StrokeView::Read(m,&prev,dt);
            TestTrue("Passive path never takes ownership",!prev.SplitActive && !prev.SplitStarted);
        }
        TestTrue("Both acquisition modes",palm && flight);
    }
    return passed;
}
