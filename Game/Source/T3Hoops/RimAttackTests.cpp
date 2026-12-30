// Turbo drive rule (design/live/CONTROLS.md, 18 Dec): a turbo drive in the paint and any
// breakaway finish at the rim with a dunk or layup, for humans and the AI alike.
#include "Match.h"
#include "AIAdvantage.h"
#include "Scouting.h"
#include "fixture.h"

namespace RimAttackFix
{
constexpr float Dt=1.f/60;
// Off only for a baseline measurement of a pre-fix picker. RIMTEST lines log every case.
constexpr bool Enforce=true;
#define RIM_CHECK(What,Ok) do { if (RimAttackFix::Enforce) TestTrue(What,Ok); else if (!(Ok)) AddInfo(FString(TEXT("BEFORE FAIL "))+(What)); } while(0)
const TCHAR* Name(EFinish K)
{
    static const TCHAR* Names[]={TEXT("Jumper"),TEXT("Fade"),TEXT("Lay"),TEXT("Auto"),TEXT("Power"),
                                 TEXT("Putback"),TEXT("StepBack")};
    return Names[int(K)];
}
bool AtRim(EFinish K){ return K==EFinish::Lay || K==EFinish::Auto || K==EFinish::Power; }

struct FApproach { const TCHAR* Name; V2 From; };
// Direction from the rim to the handler, in court space toward team 0's rim.
const FApproach Approaches[]={{TEXT("top"),V2(-1,0)},{TEXT("wing"),V2(-.7071,.7071)},
                              {TEXT("baseline"),V2(-.25,.9682)}};

// A 3v3 possession for team 0 with every other athlete parked away from the play.
FMatch Court(int Human,int Seed=119)
{
    FMatch M;
    M.Start(Human,Seed,nullptr,180,Human<0);
    M.Gain(0);
    M.Live=1;
    const V2 Rim=M.Rim(0);
    int K=0;
    for (int I:M.TeamPlayers(0))
        if (I!=M.Owner) M.A[I].P=Rim+V2(-7.5,K++ ? 6.5 : -6.5);
    K=0;
    for (int J:M.TeamPlayers(1))
        M.A[J].P=Rim+V2(-15-2*K++,0);
    return M;
}

void Place(FMatch& M,V2 From,double D,bool Contested,double Run)
{
    auto& P=M.A[M.Owner];
    const V2 Dir=-From;
    P.P=M.Rim(0)+From*D;
    P.Face=Dir;
    P.Velocity=Dir*Run;
    P.Fuel=M.T.MaxTurbo;
    // Open: every defender trails behind the ball along the approach, so it is a breakaway.
    int K=0;
    for (int J:M.TeamPlayers(1))
        M.A[J].P=P.P+From*(6.+2*K++);
    if (Contested)
    {
        // One defender squarely between the handler and the rim, one at the rim.
        const auto Rivals=M.TeamPlayers(1);
        M.A[Rivals[0]].P=P.P+Dir*FMath::Min(1.4,D*.5);
        M.A[Rivals[0]].Face=From;
        M.A[Rivals[1]].P=M.Rim(0)+From*.8+V2(Dir.Y,-Dir.X)*.6;
        M.A[Rivals[1]].Face=From;
    }
}

// Press X like a player (release after 0.2 s, past the 0.15 s read time, so it is a shot and
// not a pump fake) with stick and turbo held, through the
// handler's own per-frame action (FMatch::Act, shared by humans and the AI, which owns the press
// buffer). Returns the finish the shot or dunk left the floor with, or Jumper if the handler never
// launched. Story traces every phase change with the frame, owner and distance to the rim.
EFinish Press(FMatch& M,const FCommands& Hold,FString& Story)
{
    const int I=M.Owner;
    EPlay Was=M.Phase;
    EFinish Chosen=EFinish::Jumper, Left=EFinish::Jumper;
    bool Launched=false;
    double LaunchD=-1;
    FString Trace;
    for (int F=0; F<240; ++F)
    {
        FCommands Now=Hold;
        Now.Shoot=F==0;
        Now.Release=F==12;
        M.Act(I,Now,Dt);
        if (!F) Chosen=M.A[I].Finish;
        if (M.Phase!=Was)
        {
            Trace+=FString::Printf(TEXT(" f%d:%d>%d o%d d%.2f"),F,int(Was),int(M.Phase),M.Owner,
                                   V2::Distance(M.A[I].P,M.Rim(0)));
            Was=M.Phase;
        }
        if (M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk)
        {
            Launched=true;
            Left=M.A[I].Finish;
            LaunchD=V2::Distance(M.A[I].P,M.Rim(0));
            break;
        }
        if (M.Phase!=EPlay::Carry || M.Owner!=I) break;
    }
    Story=FString::Printf(TEXT("chose=%s left=%s launched=%d launchD=%.2f trace=%s"),Name(Chosen),Name(Left),
                          int(Launched),LaunchD,*Trace);
    return Launched ? Left : EFinish::Jumper;
}
} // namespace RimAttackFix

CORE_TEST(FRimAttackTurboDriveTest, "T3.Rules.RimAttack.TurboDrive")
bool FRimAttackTurboDriveTest::RunTest(const FString&)
{
    for (const auto& Way:RimAttackFix::Approaches)
        for (bool Contested:{false,true})
            for (double D:{4.6,3.8,2.8})
            {
                FMatch M=RimAttackFix::Court(0);
                RimAttackFix::Place(M,Way.From,D,Contested,M.Speed(M.Owner,true));
                FCommands C;
                C.Turbo=true;
                C.Move=-Way.From;
                const EFinish Picked=M.Choose(M.Owner,C);
                FString Story;
                const EFinish Left=RimAttackFix::Press(M,C,Story);
                UE_LOG(LogTemp,Display,TEXT("RIMTEST turbo %s %s d=%.1f pick=%s %s"),Way.Name,
                       Contested ? TEXT("contested") : TEXT("open"),D,RimAttackFix::Name(Picked),*Story);
                const FString Case=FString::Printf(TEXT("%s %s %.1f m"),Way.Name,Contested ? TEXT("contested") : TEXT("open"),D);
                RIM_CHECK(TEXT("Turbo drive in the paint picks a rim finish: ")+Case,RimAttackFix::AtRim(Picked));
                RIM_CHECK(TEXT("Turbo drive in the paint leaves as a dunk or layup: ")+Case,RimAttackFix::AtRim(Left));
            }
    // Critic r13 d819ced1 O_RTX_drive_wing_open: RT, stick full at the rim, X at 4.61 m while the run
    // was still building (1.47 m/s radial, under DriveSpeed) laid it up from there. An open,
    // accelerating turbo drive keeps driving and dunks; top and baseline at 1.65-1.7 m/s already did.
    for (const auto& Way:RimAttackFix::Approaches)
        for (double Run:{0.,.8,1.47})
        {
            FMatch M=RimAttackFix::Court(0);
            const double D=FMath::Min(4.61,(M.T.Width*.5-.75)/FMath::Max(.01,FMath::Abs(Way.From.Y)));
            RimAttackFix::Place(M,Way.From,D,false,Run);
            FCommands C;
            C.Turbo=true;
            C.Move=-Way.From;
            FString Story;
            const EFinish Left=RimAttackFix::Press(M,C,Story);
            UE_LOG(LogTemp,Display,TEXT("RIMTEST accelerating %s d=%.2f run=%.2f %s"),Way.Name,D,Run,*Story);
            RIM_CHECK(FString::Printf(TEXT("An open accelerating turbo drive dunks: %s %.2f m run %.2f"),Way.Name,D,Run),
                      Left==EFinish::Power || Left==EFinish::Auto);
        }
    {
        // Probe of the full Step input path for a selected human, logged only.
        FMatch S=RimAttackFix::Court(0);
        RimAttackFix::Place(S,V2(-1,0),3.,false,0);
        FCommands Tap;
        Tap.Shoot=true;
        const int I=S.Owner;
        auto Dump=[&](const TCHAR* Path,const FMatch& G)
        {
            const auto& Q=G.A[I];
            UE_LOG(LogTemp,Display,TEXT("RIMTEST %s owner=%d selected=%d human=%d phase=%d live=%.2f time=%.2f liveplay=%d paused=%d hold=%.3f lay=%.3f lock=%.2f down=%.2f air=%.2f swipe=%.2f reach=%.2f cross=%.2f extra=%.2f post=%d throw=%.2f free=%d"),
                   Path,G.Owner,G.Selected,G.Human,int(G.Phase),G.Live,G.Time,int(G.LivePlay()),int(G.Paused),Q.Hold,Q.Lay,
                   float(Q.Lock),float(Q.Down),float(Q.Air),float(Q.Swipe),float(Q.Reach),
                   float(Q.CrossAge),float(Q.Extra),int(Q.Post.Active),float(Q.Throw.Left),int(Q.Free()));
        };
        Dump(TEXT("probe before"),S);
        FMatch Direct=S;
        S.Step(RimAttackFix::Dt,Tap);
        Dump(TEXT("probe step"),S);
        Direct.Act(I,Tap,RimAttackFix::Dt);
        Dump(TEXT("probe act"),Direct);
    }
    // At long midrange, a turbo drive enters the new approach immediately.
    FMatch M=RimAttackFix::Court(0);
    RimAttackFix::Place(M,V2(-1,0),M.DunkLimits.RimAttackM+1.5,false,M.Speed(M.Owner,true));
    FCommands C;
    C.Turbo=true;
    C.Move=V2(1,0);
    // Critic r12 ce81 guard repro: RT toward the hoop, a guard has stopped the run-up and X at
    // 2.5 to 3.2 m gave a jumper or a step-back. Stalled, guarded and turbo is still a rim attack.
    for (double D:{2.5,2.9,3.2})
    {
        FMatch G=RimAttackFix::Court(0);
        const V2 From=V2(-.8,-.6);
        RimAttackFix::Place(G,From,D,true,0.);
        FCommands Stalled;
        Stalled.Turbo=true;
        Stalled.Move=-From;
        const EFinish Picked=G.Choose(G.Owner,Stalled);
        UE_LOG(LogTemp,Display,TEXT("RIMTEST turbo guarded-stalled d=%.1f pick=%s"),D,RimAttackFix::Name(Picked));
        RIM_CHECK(FString::Printf(TEXT("Guarded stalled turbo drive at %.1f m picks a rim finish"),D),RimAttackFix::AtRim(Picked));
    }
    TestTrue(TEXT("Long midrange turbo attack"),M.AttackingRim(M.Owner,C) && M.FinishNow(M.Owner,C));
    TestTrue(TEXT("Eligible long dunk or euro"),RimAttackFix::AtRim(M.Choose(M.Owner,C)));
    // Turbo held while drifting away from the rim is not a rim attack.
    RimAttackFix::Place(M,V2(-1,0),3.,true,M.Speed(M.Owner,true));
    C.Move=V2(-1,0);
    TestFalse(TEXT("Contested turbo away from the rim is not a rim attack"),M.AttackingRim(M.Owner,C));
    return true;
}

CORE_TEST(FRimAttackHumanBreakawayTest, "T3.Rules.RimAttack.HumanBreakaway")
bool FRimAttackHumanBreakawayTest::RunTest(const FString&)
{
    for (const auto& Way:RimAttackFix::Approaches)
        for (double D:{4.4,3.,1.6})
            for (double Run:{0.,2.5})
            {
                FMatch M=RimAttackFix::Court(0);
                RimAttackFix::Place(M,Way.From,D,false,Run);
                FCommands C;
                C.Move=Run>0 ? -Way.From : V2();
                TestTrue(TEXT("Breakaway is recognised"),M.Breakaway(M.Owner));
                const EFinish Picked=M.Choose(M.Owner,C);
                FString Story;
                const EFinish Left=RimAttackFix::Press(M,C,Story);
                UE_LOG(LogTemp,Display,TEXT("RIMTEST breakaway human %s d=%.1f run=%.1f pick=%s %s"),Way.Name,D,Run,
                       RimAttackFix::Name(Picked),*Story);
                const FString Case=FString::Printf(TEXT("%s %.1f m run %.1f"),Way.Name,D,Run);
                RIM_CHECK(TEXT("Breakaway X near the rim picks a rim finish without turbo: ")+Case,RimAttackFix::AtRim(Picked));
                RIM_CHECK(TEXT("Breakaway X near the rim leaves as a dunk or layup: ")+Case,RimAttackFix::AtRim(Left));
            }
    // Critic r12 8372 surge (after Afterburn): X down on a breakaway at 2.6 m, no turbo, the stick
    // .48 off the rim line, then a chaser draws level during the buffered drive. The press stays a
    // rim attack: it leaves as a dunk or layup, not a jumper.
    for (const auto& Way:RimAttackFix::Approaches)
        for (double Side:{-1.,1.})
        {
            FMatch L=RimAttackFix::Court(0);
            RimAttackFix::Place(L,Way.From,2.6,false,L.Speed(L.Owner,false));
            const int I=L.Owner;
            const V2 Dir=-Way.From, Across=V2(Dir.Y,-Dir.X)*Side;
            FCommands C;
            C.Move=Dir*.48+Across*FMath::Sqrt(1-.48*.48);
            const int Chaser=L.TeamPlayers(1)[0];
            EFinish Left=EFinish::Jumper;
            bool Launched=false, Level=false, Buffered=false;
            for (int F=0; F<240; ++F)
            {
                FCommands Now=C;
                Now.Shoot=F==0;
                Now.Release=F==12;
                if (F>=2)
                {
                    // Level with the ball and up the drive line, beyond the open gap.
                    const auto& H=L.A[I];
                    const V2 To=(L.Rim(0)-H.P).GetSafeNormal();
                    L.A[Chaser].P=H.P+To*.4-V2(To.Y,-To.X)*Side*2.;
                    Level|=!L.Breakaway(I);
                }
                L.Act(I,Now,RimAttackFix::Dt);
                Buffered|=L.A[I].RimPress>0;
                if (L.Phase==EPlay::Shot || L.Phase==EPlay::Dunk)
                {
                    Launched=true;
                    Left=L.A[I].Finish;
                    break;
                }
                if (L.Phase!=EPlay::Carry || L.Owner!=I) break;
            }
            UE_LOG(LogTemp,Display,TEXT("RIMTEST latch %s side=%.0f buffered=%d level=%d launched=%d left=%s"),Way.Name,Side,
                   int(Buffered),int(Level),int(Launched),RimAttackFix::Name(Left));
            const FString Case=FString::Printf(TEXT("%s side %.0f"),Way.Name,Side);
            TestTrue(TEXT("The chaser draws level during the press: ")+Case,Level);
            RIM_CHECK(TEXT("A breakaway press stays a rim finish when a chaser draws level: ")+Case,
                      Launched && RimAttackFix::AtRim(Left));
        }
    // A defender between the handler and the rim ends the breakaway.
    FMatch M=RimAttackFix::Court(0);
    RimAttackFix::Place(M,V2(-1,0),4.,true,2.5);
    TestFalse(TEXT("A defender in the lane is not a breakaway"),M.Breakaway(M.Owner));
    // A guard level with the ball can still step in. A chaser trailing the ball is beaten.
    FMatch G=RimAttackFix::Court(0);
    RimAttackFix::Place(G,V2(-1,0),4.,false,2.5);
    const int Guard=G.TeamPlayers(1)[0];
    G.A[Guard].P=G.A[G.Owner].P+V2(0,.9);
    TestFalse(TEXT("A guard beside the handler is not beaten"),G.Breakaway(G.Owner));
    G.A[Guard].P=G.A[G.Owner].P+V2(-2.5,0);
    TestTrue(TEXT("A trailing chaser does not end the breakaway"),G.Breakaway(G.Owner));
    return true;
}

// Critic r12 8372910e row 4: seed 73, trip 17 (human.pad race7, defense). Ji-yeon catches Luana's
// pass 5.9 m from the rim with 75 fuel and every defender farther from the rim, but Mina, 11.7 m
// out on the far side, projected ahead of the ball on the drive line. The catch then stopped,
// backed out to the arc and shot a three. Poses are the trace frame 17240 (pass in flight),
// placed relative to team 1's rim so they hold on any court size.
CORE_TEST(FRimAttackLateralChaserCatchTest, "T3.Rules.RimAttack.LateralChaserCatch")
bool FRimAttackLateralChaserCatchTest::RunTest(const FString&)
{
    const FName Lineup[]={"ishani_menon","mina_takahashi","sina_taufa","luana_ferraz","amara_okafor","ji_yeon_park"};
    struct FPose { V2 P, Velocity, Face; float Fuel; int Mark; };
    const FPose Poses[6]={
        {{2.411548,.347990},{0,0},{-.88399,-.46750},100.f,3},
        {{-.200388,5.321007},{-6.206975,-.773015},{-.55724,-.83035},64.88923f,4},
        {{4.230996,-.198389},{-4.682198,-1.329157},{-.93111,-.36474},64.88923f,5},
        {{1.910192,3.462667},{0,0},{-.96321,-.26875},100.f,0},
        {{-6.300717,4.880337},{-2.595297,1.423700},{-.65333,-.75707},75.07508f,1},
        {{-6.877616,-4.601623},{0,0},{-.61854,.78575},75.07508f,2}};
    const V2 TraceRim(-10.5,0);
    constexpr int I=5;
    FMatch M;
    M.Start(0,73,Lineup,180,false);
    M.Gain(3);
    M.Id=17;
    M.Live=58.239639f;
    const V2 Rim=M.Rim(1);
    for (int J:M.Players())
    {
        auto& P=M.A[J];
        P.Prev=P.P=Rim+(Poses[J].P-TraceRim);
        P.Velocity=Poses[J].Velocity;
        P.Face=Poses[J].Face;
        P.Fuel=Poses[J].Fuel;
        P.Mark=Poses[J].Mark;
    }
    M.Phase=EPlay::Pass;
    M.PassReceiver=I;
    M.Gain(I);
    M.Ball=M.A[I].P;
    const auto& H=M.A[I];
    TestTrue(TEXT("A catch with every defender farther from the rim is a breakaway"),M.Breakaway(I));
    // The far-side chaser 0.6 m closer to the rim than the ball still ends it.
    {
        FMatch G=M;
        const V2 Dir=(Rim-H.P).GetSafeNormal();
        G.A[1].P=H.P+Dir*(V2::Distance(H.P,Rim)-.6)+V2(Dir.Y,-Dir.X)*4.;
        TestFalse(TEXT("A defender nearer the rim than the ball ends the breakaway"),G.Breakaway(I));
    }
    const double Start=V2::Distance(H.P,Rim);
    double Stalled=0, Back=0, Closest=Start;
    EFinish Left=EFinish::Jumper;
    bool Shot=false;
    for (int F=0; F<int(4/RimAttackFix::Dt); ++F)
    {
        const V2 Before=H.P;
        M.Step(RimAttackFix::Dt,{});
        Shot=M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk;
        if (Shot) { Left=H.Finish; break; }
        if (M.Owner!=I || M.Phase!=EPlay::Carry) break;
        const double D=V2::Distance(H.P,Rim);
        if (!H.Hold && !H.Lay && V2::Distance(Before,H.P)<.25*M.Speed(I,false)*RimAttackFix::Dt)
            Stalled+=RimAttackFix::Dt;
        Closest=FMath::Min(Closest,D);
        Back=FMath::Max(Back,D-Closest);
    }
    UE_LOG(LogTemp,Display,TEXT("RIMTEST lateral catch start=%.2f shot=%d finish=%s stalled=%.2f back=%.2f closest=%.2f owner=%d phase=%d"),
           Start,Shot,RimAttackFix::Name(Left),Stalled,Back,Closest,M.Owner,int(M.Phase));
    RIM_CHECK(TEXT("The open catch finishes at the rim"),Shot && RimAttackFix::AtRim(Left));
    RIM_CHECK(TEXT("The open catch keeps driving: no stop"),Stalled<.25);
    RIM_CHECK(TEXT("The open catch keeps driving: no retreat"),Back<.3);
    return true;
}

CORE_TEST(FRimAttackAIBreakawayTest, "T3.Rules.RimAttack.AIBreakaway")
bool FRimAttackAIBreakawayTest::RunTest(const FString&)
{
    int Finished=0, Cases=0;
    for (int Seed:{119,13,404,73})
        for (const auto& Way:RimAttackFix::Approaches)
            for (double D:{9.,6.,3.})
            {
                FMatch M=RimAttackFix::Court(-1,Seed);
                const int I=M.Owner;
                // Keep the baseline start inside the sideline.
                const double Start=FMath::Min(D,(M.T.Width*.5-.75)/FMath::Max(.01,FMath::Abs(Way.From.Y)));
                RimAttackFix::Place(M,Way.From,Start,false,M.Speed(I,false));
                // Seed 13 runs on an empty tank. Seed 73 has the critic's r12 game-73 trip-13 fuel (3.95),
                // too little for a power dunk, so it must keep driving to a layup.
                M.A[I].Fuel=Seed==13 ? 0.f : Seed==73 ? 3.95f : M.T.MaxTurbo;
                // Chasers trail the handler up the floor, behind the ball and inside the sideline.
                int K=0;
                for (int J:M.TeamPlayers(1))
                    M.A[J].P=M.A[I].P+V2(-1,0)*(2.5+1.5*K++);
                ++Cases;
                M.Harness=true;  // Log the AI's own decisions and RIMATTACK events for this case.
                double Stalled=0, Closest=Start;
                bool Pressed=false;
                EFinish Left=EFinish::Jumper;
                bool Shot=false;
                for (int F=0; F<int(5/RimAttackFix::Dt) && !Shot; ++F)
                {
                    const V2 Before=M.A[I].P;
                    M.Step(RimAttackFix::Dt,{});
                    if (!Pressed && (M.A[I].Hold>0 || M.A[I].Lay>0))
                    {
                        Pressed=true;
                        UE_LOG(LogTemp,Display,TEXT("RIMTEST aipress seed=%d %s d=%.0f frame=%d finish=%s pressD=%.2f fuel=%.1f threat=%d breakaway=%d"),
                               Seed,Way.Name,D,F,RimAttackFix::Name(M.A[I].Finish),M.A[I].PressD,M.A[I].Fuel,
                               int(M.ThreatState.Move),int(M.Breakaway(I)));
                    }
                    Shot=M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk;
                    // A signature sky dunk (Val's SKYWIRE) flies with Sky set and Finish untouched.
                    if (Shot) { Left=M.A[I].Finish; break; }
                    if (M.Owner!=I || M.Phase!=EPlay::Carry) break;
                    if (!M.A[I].Hold && !M.A[I].Lay && V2::Distance(Before,M.A[I].P)<.25*M.Speed(I,false)*RimAttackFix::Dt)
                        Stalled+=RimAttackFix::Dt;
                    Closest=FMath::Min(Closest,V2::Distance(M.A[I].P,M.Rim(0)));
                }
                UE_LOG(LogTemp,Display,TEXT("RIMTEST breakaway ai seed=%d %s d=%.0f shot=%d finish=%s stalled=%.2f closest=%.2f"),
                       Seed,Way.Name,D,Shot,RimAttackFix::Name(Left),Stalled,Closest);
                const FString Case=FString::Printf(TEXT("seed %d %s %.0f m"),Seed,Way.Name,D);
                RIM_CHECK(TEXT("AI breakaway finishes at the rim: ")+Case,Shot && RimAttackFix::AtRim(Left));
                RIM_CHECK(TEXT("AI breakaway never stops to dribble: ")+Case,Stalled<.25);
                Finished+=Shot && RimAttackFix::AtRim(Left);
            }
    UE_LOG(LogTemp,Display,TEXT("RIMTEST ai breakaways at the rim %d/%d"),Finished,Cases);
    return true;
}

CORE_TEST(FDunkPreferenceTest, "T3.Rules.RimAttack.DunkPreference")
bool FDunkPreferenceTest::RunTest(const FString&)
{
    for (int Human:{0,-1})
    {
        auto M=RimAttackFix::Court(Human,119);
        const int I=M.Owner;
        RimAttackFix::Place(M,V2(-1,0),1.2,false,5.);
        auto& D=M.Data[I];
        D.Finish=110;
        D.Hidden.Close=100;
        FCommands C;
        C.Move=V2(1,0);
        C.Turbo=C.Shoot=true;
        const auto Before=M.Choose(I,C);
        TestTrue(TEXT("Default open dunk"),Before==EFinish::Power || Before==EFinish::Auto);
        D.Style.Dunk=0;
        TestTrue(TEXT("Max finish still lays it in"),M.Choose(I,C)==EFinish::Lay && !M.MayDunk(I,true));
        D.Style.Dunk=50;
        int Allowed=0;
        for (M.Id=1;M.Id<=512;++M.Id)
        {
            const bool Can=M.MayDunk(I);
            Allowed+=Can;
            TestTrue(TEXT("Forecast and launch agree"),Can==M.MayDunk(I,true) && Can==(M.Choose(I,C)!=EFinish::Lay));
        }
        TestTrue(TEXT("Half preference produces both choices"),Allowed>200 && Allowed<312);
    }
    return true;
}

CORE_TEST(FOpenPaintStepTest,"T3.Policy.Three.OpenPaintStep")
bool FOpenPaintStepTest::RunTest(const FString&)
{
    using namespace HoopsAI;
    for (int Side : {0,1}) for (int Inches : {71,76,77,79,80})
    {
        auto M=RimAttackFix::Court(-1);
        const int I=M.First(Side), J=M.First(1-Side);
        M.Gain(I);
        M.ConfigureQuickMatch();
        M.Live=12;
        M.Clock=10;
        M.Time=120;
        M.Transition=-100;
        const V2 In=Unit(M.Rim(Side));
        for (int K:M.Players())
        {
            auto& P=M.A[K];
            P.Cancel();
            P.P=M.Rim(1-Side)+V2(0,K-3);
            P.Mark=(K+3)%6;
            P.Face=M.TeamOf(K)==Side ? In : -In;
            P.Fuel=90;
        }
        auto& H=M.A[I];
        H.P=M.Rim(Side)-In*4.1;
        H.Caught=.3f;
        M.Ball=H.P;
        M.Passer=I+1;
        auto& D=M.Data[I];
        D.Hidden.CourtInches=Inches;
        D.Power=64;
        D.Hidden.BaseFinish=D.Finish;
        D.Hidden.BaseRange=D.Range;
        D.Hidden.Close=95;
        D.Hidden.Mid=52;
        M.A[J].P=H.P+In*1.4;
        TestFalse(TEXT("A defender between the catch and the rim still matters"),OpenPaintStep(FPlanRead(M,I)));
        M.A[J].P=H.P-In*1.4;
        D.Hidden.Close=60;
        TestFalse(TEXT("Height alone does not make a rim finisher"),OpenPaintStep(FPlanRead(M,I)));
        D.Hidden.Close=95;
        auto& Plan=M.Plans[I];
        Plan.Id=M.Id;
        Plan.Owner=I;
        Plan.Phase=M.Phase;
        Plan.Selected=M.Selected;
        Plan.PlantJumper=true;
        M.Decide(I,M,1.f/M.T.Decision.Hz);
        TestTrue(TEXT("A clear step for an inside scorer cancels a queued jumper"),
            !Plan.PlantJumper && Plan.Run && Plan.Target==M.Rim(Side) && !Plan.Edge.Shoot);
        M.ThreatState.Move=TripleThreat::EMove::Catch;
        FCommands C;
        TestTrue(TEXT("Rip past the trailer on the catch at every height"),
            TripleThreat::Resolve(M,I,C,RimAttackFix::Dt) && !C.Shoot && (C.Move|In)>.9);
    }
    return true;
}

CORE_TEST(FOpenDunkReachTest,"T3.Rules.RimAttack.OpenDunkReach")
bool FOpenDunkReachTest::RunTest(const FString&)
{
    for (int Human : {0,-1}) for (bool Rig : {false,true})
    {
        auto M=RimAttackFix::Court(Human);
        const int I=M.Owner;
        RimAttackFix::Place(M,V2(-1,0),1.2,false,5.);
        auto& D=M.Data[I];
        D.Style.Dunk=100;
        D.Finish=50;
        M.A[I].ForwardRig=Rig;
        FCommands C;
        C.Move=V2(1,0);
        C.Turbo=C.Shoot=true;
        D.Hidden.CourtInches=74;
        D.Vertical=40;
        TestTrue(TEXT("Below rim reach stays a layup on either model"),!M.MayDunk(I) && M.Choose(I,C)==EFinish::Lay);
        D.Hidden.CourtInches=81;
        TestTrue(TEXT("Extra inches earn an open dunk on either model"),M.MayDunk(I) && M.Choose(I,C)!=EFinish::Lay);
        D.Hidden.CourtInches=74;
        D.Vertical=80;
        TestTrue(TEXT("Vertical can make up the reach on either model"),M.MayDunk(I) && M.Choose(I,C)!=EFinish::Lay);
        TestFalse(TEXT("Reach cannot grant a poster"),M.MayDunk(I,true));
        RimAttackFix::Place(M,V2(-1,0),1.2,true,5.);
        TestFalse(TEXT("No free dunk into a defender"),M.MayDunk(I));
        D.Finish=65;
        TestTrue(TEXT("Established finisher remains eligible"),M.MayDunk(I,true));
        D.Style.Dunk=0;
        TestFalse(TEXT("Style preference still applies"),M.MayDunk(I));
    }
    return true;
}
