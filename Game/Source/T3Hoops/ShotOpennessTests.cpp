#include "roster/roster.h"
#include "ShotOpenness.h"
#include "DribbleRead.h"
#include "fixture.h"
#include "perceived_bot.h"
#include "GameDifficulty.h"
#include "AITripleThreat.h"
#include "Scouting.h"

// Graded contest, wide-open bonus and rating/openness windows (design/live/BASKETBALL_FIRST.md,
// "Shot openness" and "Shot meter windows", 18 Dec). Earned-space windows: Gameplay 9 (EarnedSpace.cpp).
namespace
{
FMatch OpenCourt()
{
    FMatch M;
    // 3v3: slots 0-2 offense (camille shoots), 3-5 defense (mina and amara mark).
    const FName Names[]={"camille_laurent","freya_lindqvist","tala_dizon","mina_takahashi","amara_okafor","sina_taufa"};
    M.Start(-1,119,Names,0,false);
    RimRoster::Deal(M);
    M.Gain(0);
    M.Live=2;
    auto& H=M.A[0];
    H.P=M.Rim(0)-V2(5,0);
    H.Face=V2(1,0);
    H.ForwardRig=false;
    for (int J:{1,2,3,4,5}) { M.A[J].P=V2(-10,-6+3.*(J-1)); M.A[J].Face=V2(-1,0); M.A[J].Velocity={}; }
    return M;
}

// Put defender J Gap metres in front of the shooter, square to him.
void Mark(FMatch& M,int J,double Gap,double Lateral=0)
{
    auto& Q=M.A[J];
    Q.P=M.A[0].P+V2(Gap,Lateral);
    Q.Face=(M.A[0].P-Q.P).GetSafeNormal();
    Q.Velocity={};
    Q.Palm=0;
    Q.Air=0;
}
}

CORE_TEST(FShotPlansTest, "T3.Policy.Three.ShotPlans")
bool FShotPlansTest::RunTest(const FString&)
{
    using namespace HoopsAI;
    constexpr float Dt=1.f/60;
    for (int Side:{0,1})
    {
        const int I=3*Side, J=3-I, Wing=I+2;
        auto Court=[&](FMatch &M, double Range, bool Runner=false)
        {
            FName Six[]={"amara_okafor","kai","tala_dizon","kira","ari","defne_aksoy"};
            if (Runner) Swap(Six[0],Six[3]);
            if (Side) for (int K=0; K<3; ++K) Swap(Six[K],Six[K+3]);
            M.Start(-1,Runner ? 119 : 7,Six,300,true);
            RimBridge::ConfigureMatch(M,false);
            RimBridge::ConfigureLive(M);
            M.Gain(I);
            M.Phase=EPlay::Carry;
            M.Dribbling=true;
            M.Passer=I;
            M.Time=1.9f;
            M.Live=300-M.Time;
            M.ControlAt=M.Live-1;
            M.Transition=-100;
            M.Clock=10;
            M.Score[Side]=7;
            M.Score[1-Side]=10;
            const auto Rim=M.Rim(Side), In=Unit(Rim), Across=V2(-In.Y,In.X);
            M.A[I].P=M.Ball=Rim-In*Range;
            M.A[I+1].P=Rim-In*4.45-Across*3.1;
            M.A[Wing].P=Rim-In*4+Across*6.12;
            for (int K=0; K<3; ++K) M.A[J+K].P=In*1.2+Across*((K-1)*3.7);
            for (int K:M.Players())
            {
                auto& P=M.A[K];
                P.Cancel();
                P.Prev=P.P;
                P.Face=M.TeamOf(K)==Side ? In : -In;
                P.Velocity={};
                P.Mark=(K+3)%6;
                P.Fuel=90;
                P.Meter=0;
            }
            M.A[I].Caught=.3f;
            M.A[I].Face=Unit(M.A[Wing].P-M.A[I].P);
        };
        // Same open paint, three different score constraints. The normal
        // planner, catch shortcut and in-game decision must agree.
        {
            FMatch M;
            Court(M,1.45);
            const FPlanRead Read(M,I);
            const auto Kick=Read.DeliveryTo(Wing);
            TestTrue("A safe three fits after the pass",Kick.ExchangeLane && Kick.OpenPoints==M.T.Outside);
            Attack(M,Read);
            TestTrue("The ordinary read chooses a tying pass",M.Plans[I].Edge.Pass && M.Plans[I].Edge.PassTarget==Wing);
            M.ThreatState.Move=TripleThreat::EMove::Catch;
            FCommands Exit;
            TestTrue("A catch under the rim also sees the tying pass",
                PlanTripleThreat(M,I,Exit)==TripleThreat::EMove::Pass && Exit.PassTarget==Wing);
            Court(M,1.45);
            for (int T=0; T<114 && M.Phase!=EPlay::Shot && M.Phase!=EPlay::Dunk; ++T) M.Step(Dt,{});
            TestTrue("The receiver takes the tying three before the horn",
                M.Phase==EPlay::Shot && M.Owner==Wing && M.Points==M.T.Outside && M.Time>0);

            Court(M,1.45);
            M.Score[1-Side]=6;
            M.Decide(I,M,1/M.T.Decision.Hz);
            TestTrue("Protect a safe lead rather than hand possession back",
                !M.Plans[I].Edge.Pass && !M.Plans[I].Edge.Shoot && M.Plans[I].Target==M.A[I].P);
            M.Score[1-Side]=7;
            M.Decide(I,M,1/M.T.Decision.Hz);
            TestTrue("Tied, still take the clear two",M.Plans[I].Edge.Shoot && !M.Plans[I].Edge.Pass);
        }
        // A real seal changes what a plain, Turbo or retreat press means.
        for (double Range:{2.10,3.50})
        {
            FMatch M;
            Court(M,Range);
            M.Time=120;
            M.Clock=1.5f;
            auto& P=M.A[I];
            const auto In=Unit(M.Rim(Side));
            P.Face=-In;
            P.Post.Active=P.Post.Armed=true;
            P.Post.Age=.45f;
            P.Post.Contact=J;
            FCommands C;
            C.Shoot=true;
            C.Turbo=true;
            C.Move=In;
            const auto Forward=FPlanRead(M,I).Look(C);
            C.Turbo=false;
            C.Move=-In;
            const auto Back=FPlanRead(M,I).Look(C);
            M.Act(I,C,Dt);
            TestTrue("Price the same real post shot either way",
                Forward.Cmd.Shoot && Back.Cmd.Shoot && Forward.Finish==P.Finish && Back.Finish==P.Finish);
            TestEqual("Changing the stick cannot erase a post turn",Forward.Release,Back.Release,.0001);
            if (Range<=M.PostRules.HookM)
                TestTrue("Hook uses its own gather",P.Post.Hook && FMath::Abs(Back.Release-M.PostRules.HookS)<.0001f);
            else
                TestTrue("Fade reserves exactly the pivot included in its actual target",
                    P.PostTurnS>0 && P.Finish==EFinish::Fade && FMath::Abs(Back.Release-M.ShotTarget(I))<.0001f);
        }
        {
            FMatch M;
            Court(M,3.29,true);
            M.Time=120;
            M.Clock=.45f;
            auto& P=M.A[I];
            auto& Q=M.A[J];
            P.Face=Q.Face=Unit(M.Rim(Side));
            P.Velocity=P.Face*2.5;
            P.Caught=3;
            Q.P=Q.Prev=P.P-P.Face*2.67;
            FCommands C;
            C.Shoot=C.Turbo=true;
            C.Move=P.Face;
            const auto Read=FPlanRead(M,I).Look(C);
            TestTrue("A running layup fits inside 450 ms",Read.Cmd.Shoot && Read.Finish==EFinish::Lay &&
                Read.Release+M.T.Decision.ReleaseMarginS<=M.Clock);
            M.Clock=.35f;
            TestFalse("A gather still cannot outlast the shot clock",FPlanRead(M,I).Look(C).Cmd.Shoot);
            // Inside the normal layup launch radius, the breakaway override
            // used to overwrite the only release short enough to beat the horn.
            FMatch Short=M;
            Short.A[I].P=Short.A[I].Prev=Short.Ball=M.Rim(Side)-P.Face*2;
            Short.A[J].P=Short.A[J].Prev=Short.Ball-P.Face*2.67;
            TestTrue("Breakaway would usually finish now",Short.Breakaway(I) && Short.FinishNow(I,C));
            Short.Decide(I,Short,1/Short.T.Decision.Hz);
            const auto Last=Short.Plans[I].Edge;
            TestTrue("Price the short fade only when the gather cannot fit",
                Last.Shoot && Short.Choose(I,Last)==EFinish::Fade);
            for (int T=0; T<21 && Short.Phase==EPlay::Carry; ++T) Short.Step(Dt,{});
            TestTrue("Breakaway keeps the legal shot before the horn",
                Short.Phase==EPlay::Shot && Short.Fading && Short.Clock>0);
            M.Clock=.45f;
            M.Decide(I,M,1/M.T.Decision.Hz);
            const auto Normal=M.Plans[I].Edge;
            TestTrue("Take the layup if it fits",Normal.Shoot && M.Choose(I,Normal)==EFinish::Lay);
            M.Act(I,C,Dt);
            TestEqual("Button timing runs inside the ordinary gather",Read.Release,P.LaySpan,.0001);
            for (int T=0; T<27 && M.Phase==EPlay::Carry; ++T)
            {
                M.Live+=Dt;
                M.Clock-=Dt;
                M.Time-=Dt;
                M.Act(I,M.Steer(I,Dt),Dt);
            }
            TestTrue("Layup leaves the hand in time",M.Phase==EPlay::Shot && M.Scoop && M.Clock>0);
        }
    }
    return true;
}

CORE_TEST(FClockFadeTest, "T3.Policy.Three.ClockFade")
bool FClockFadeTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (int Side:{0,1})
    {
        const int I=Side*3, J=3-I;
        auto Possession=[&](float Clock, double Gap, double Angle=0., double Range=5.2)
        {
            FName Six[]={"val_kovacs","mina_takahashi","amara_okafor","camille_laurent","soraia_vance","tala_dizon"};
            if (Side) for (int K=0; K<3; ++K) Swap(Six[K],Six[K+3]);
            FMatch M;
            M.Start(-1,73,Six,180,false);
            RimBridge::ConfigureMatch(M,false);
            M.Gain(I);
            M.Live=11;
            M.Time=96;
            M.Clock=Clock;
            const V2 In=M.Rim(Side).GetSafeNormal(), At=M.Rim(Side)-In*Range;
            for (int K:M.Players())
            {
                auto &P=M.A[K];
                P.P=P.Prev=At-In*2+V2(0,K%3==1 ? 4.3 : -4.3);
                P.Face=M.TeamOf(K)==Side ? In : -In;
                P.Velocity={};
                P.Mark=K<3 ? K+3 : K-3;
                P.Caught=2;
            }
            M.A[I].P=M.A[I].Prev=M.Ball=At;
            M.A[J].P=M.A[J].Prev=At+In.GetRotated(Angle)*Gap;
            M.A[J].Face=-In.GetRotated(Angle);
            M.A[J].Palm=.48f;
            M.Z=M.T.Hand;
            return M;
        };
        auto ReadShot=[&](FMatch &M)
        {
            // Feed the match's delayed decision path a stationary matchup.
            // The first decision falls on the requested game and shot clocks.
            const float Now=M.Live, Time=M.Time, Clock=M.Clock;
            for (int Ticks=FMath::CeilToInt(M.T.Decision.PerceptionS/Dt); Ticks>=0; --Ticks)
            {
                M.Live=Now-Ticks*Dt;
                M.Time=Time+Ticks*Dt;
                M.Clock=Clock+Ticks*Dt;
                M.ObserveCourt(Dt);
            }
            return M.Steer(I,Dt);
        };
        for (bool GameHorn:{false,true})
        {
            auto M=Possession(1.5f,1.4,GameHorn ? 90. : 0.);
            M.Dribbling=true;
            if (GameHorn) { M.Time=.65f; M.Clock=11; }
            auto &P=M.A[I];
            const V2 Start=P.P, Away=(Start-M.A[J].P).GetSafeNormal();
            auto C=ReadShot(M);
            TestTrue("Covered shooter fades away from the actual mark",
                C.Shoot && M.Choose(I,C)==EFinish::Fade && (C.Move|Away)>=.7);
            for (int Tick=0; Tick<90 && M.Phase==EPlay::Carry; ++Tick)
            {
                M.Act(I,Tick ? M.Steer(I,Dt) : C,Dt);
                M.Live+=Dt;
                M.Time-=Dt;
                M.Clock-=Dt;
            }
            TestTrue("Normal gathering and release create space before either horn",
                M.Phase==EPlay::Shot && M.Fading && M.Clock>0 && M.Time>0 &&
                ((P.P-Start)|Away)>.4);
        }
        for (double Angle:{-90.,90.})
        {
            auto M=Possession(1.65f,1.4,Angle);
            M.Dribbling=true;
            auto &P=M.A[I];
            const V2 Start=P.P, Away=(Start-M.A[J].P).GetSafeNormal();
            for (int Tick=0; Tick<30 && !P.Hold && !P.CrossShot.Side; ++Tick)
                M.Step(Dt,{});
            TestTrue("A live dribbler steps across the open shoulder before gathering",
                P.CrossShot.Side && (P.CrossShot.Step|Away)>.55 && !P.Hold);
            int StepTicks=0;
            for (int Tick=0; Tick<90 && M.Phase==EPlay::Carry; ++Tick)
            {
                if (P.CrossShot.Side) ++StepTicks;
                M.Step(Dt,{});
            }
            TestEqual("Exactly one complete setup dribble",StepTicks,FMath::RoundToInt(P.CrossShot.Span/Dt));
            TestTrue("The sidestep leads to an ordinary jumper before the horn",
                M.Phase==EPlay::Shot && !M.Fading && P.Finish==EFinish::Jumper &&
                M.Clock>0 && ((P.P-Start)|Away)>.55);

            auto Picked=Possession(1.65f,1.4,Angle);
            Picked.A[I].DeadDribble=true;
            const auto &Q=Picked.A[I];
            for (int Tick=0; Tick<30 && !Q.Hold && !Q.CrossShot.Side; ++Tick)
                Picked.Step(Dt,{});
            TestTrue("After pickup keep the directional fade without restarting the dribble",
                !Q.CrossShot.Side && Q.Hold && Q.Finish==EFinish::Fade && (Q.Lean|Away)>.7);
        }
        auto Open=Possession(1.5f,3.5);
        auto C=PerceivedBot(Open, I,Dt);
        TestTrue("Open jumper stays planted",C.Shoot && Open.Choose(I,C)==EFinish::Jumper);
        for (bool Picked:{false,true})
        {
            auto Marked=Possession(1.5f,1.9);
            Marked.Dribbling=!Picked;
            Marked.A[I].DeadDribble=Picked;
            const auto Cover=ShotOpenness::Read(Marked,I,Marked.A[I].P,EFinish::Jumper);
            C=ReadShot(Marked);
            TestTrue("Take a normal jumper through a manageable contest, even after pickup",
                Cover.Band==ShotOpenness::EBand::Contested && C.Shoot &&
                Marked.Choose(I,C)==EFinish::Jumper);
        }
        auto Crowded=Possession(1.5f,.85);
        C=ReadShot(Crowded);
        TestTrue("Keep the jumper when the lean still leaves a worse look",
            C.Shoot && Crowded.Choose(I,C)==EFinish::Jumper);
        auto Rushed=Possession(.26f,1.4);
        C=PerceivedBot(Rushed, I,Dt);
        TestTrue("Leave time for the last quick release",C.Shoot && Rushed.Choose(I,C)==EFinish::Jumper);
        auto Early=Possession(4.f,1.4);
        C=PerceivedBot(Early, I,Dt);
        TestFalse("Coverage alone does not force this shooter to shoot",C.Shoot);
        for (double Gap:{1.4,1.9})
        {
            auto Game=Possession(1.5f,Gap);
            Game.Dribbling=true;
            auto League=Game;
            RimBridge::ConfigureLive(League);
            const auto Play=ReadShot(Game), Air=ReadShot(League);
            TestTrue("The same late contest produces the same shot and escape direction on air",
                Play.Shoot && Air.Shoot && Game.Choose(I,Play)==League.Choose(I,Air) &&
                Play.ShotStep==Air.ShotStep && Play.Move==Air.Move);
        }
        auto Corner=Possession(1.5f,1.4);
        const V2 Out=Corner.Rim(Side).GetSafeNormal();
        const V2 Spot=Out*(Corner.T.Length*.5-.15)+V2(0,5);
        Corner.A[I].P=Corner.A[I].Prev=Corner.Ball=Spot;
        Corner.A[I].Face=(Corner.Rim(Side)-Spot).GetSafeNormal();
        Corner.A[J].P=Corner.A[J].Prev=Spot-Out*1.4;
        Corner.A[J].Face=Out;
        C=PerceivedBot(Corner, I,Dt);
        TestTrue("Keep the jumper when the lean would cross the baseline",
            C.Shoot && Corner.Choose(I,C)==EFinish::Jumper);
        auto Inside=Possession(1.5f,.85,0.,3.9);
        C=PerceivedBot(Inside, I,Dt);
        TestTrue("Keep a viable drive",C.Shoot && Inside.Choose(I,C)==EFinish::Lay);
    }
    return true;
}

CORE_TEST(FShotOpennessTest, "T3.Rules.ShotOpenness")
bool FShotOpennessTest::RunTest(const FString&)
{
    using namespace ShotOpenness;
    // Match the release spot, defense and timing. Drift earns space separately.
    for (bool Guaranteed:{false,true})
    {
        auto Game=OpenCourt();
        Game.Selected=0;
        Game.SeatRules[0].HumanGreens=Guaranteed;
        auto& P=Game.A[0];
        const auto Space=Read(Game,0,P.P,EFinish::Jumper);
        P.Finish=EFinish::Jumper;
        const auto Normal=Windows(Game,0,Space);
        const auto Base=Game.Grade(0,P.P,P.Finish,Normal.TargetS+.1f,5,false,&Space);
        P.Finish=EFinish::Fade;
        const auto Lean=Windows(Game,0,Space);
        const auto Fade=Game.Grade(0,P.P,P.Finish,Lean.TargetS+.1f,5,false,&Space);
        TestTrue("Fades have a smaller timing window and a reachable green",
            Lean.GreenS<Normal.GreenS && Lean.GoodS<Normal.GoodS &&
            TimingPct(Lean,FMath::RoundToInt(Lean.TargetS*60)/60.f-Lean.TargetS)>0);
        TestTrue("A good fade still scores but costs accuracy",
            Base.Band==FShotGrade::EBand::Good && Fade.Band==Base.Band &&
            Fade.Pct>40 && FMath::IsNearlyEqual(Base.Pct-Fade.Pct,16.f,.01f));
    }
    auto Swat=[](EFinish Kind,double Gap)
    {
        constexpr float Dt=1.f/60;
        FName Six[]={"mina_takahashi","camille_laurent","soraia_vance",
                     "amara_okafor","ishani_menon","sina_taufa"};
        FMatch Game;
        Game.Start(-1,73,Six,300,true);
        RimBridge::ConfigureMatch(Game,false);
        Game.Gain(0);
        Game.Live=11;
        auto& P=Game.A[0];
        P.Face=Game.Rim(0).GetSafeNormal();
        P.P=P.Prev=Game.Ball=Game.Rim(0)-P.Face*5.2;
        P.PressD=5.2f;
        P.Finish=Kind;
        P.Hold=Game.ShotTarget(0);
        if (Kind==EFinish::Fade) P.Lean=-P.Face;
        auto& D=Game.A[3];
        D.P=D.Prev=P.P+P.Face*Gap;
        D.Face=-P.Face;
        D.NormalJump=true;
        D.Air=12*Dt;
        Game.Shoot();
        for (int Tick=0;Tick<24 && Game.Phase==EPlay::Shot;++Tick)
        {
            Game.Act(3,{},Dt);
            Game.Travel(Dt);
        }
        return Game.Swat.Active(Game) && Game.Swat.Player==3;
    };
    TestTrue("The same jump catches the ordinary release but misses the fade",
        Swat(EFinish::Jumper,1.3) && !Swat(EFinish::Fade,1.3));
    TestTrue("A defender close enough can still block a fade",Swat(EFinish::Fade,.9));
    auto M=OpenCourt();
    // Hold reach equal while isolating rating, distance and help weights.
    for (int J:M.Players()) M.Data[J].Hidden.CourtInches=70;
    const V2 At=M.A[0].P;
    auto C=[&](int J){ return Contest(M,0,J,At,EFinish::Jumper); };
    Mark(M,3,1.7);
    const float Perimeter=C(3);
    M.Data[3].Steal=60;
    TestTrue(TEXT("Mina adds 9.6 cm to jumper reach"),FMath::IsNearlyEqual(Perimeter-C(3),.096f/1.6f,.001f));
    const V2 Paint=M.Rim(0)-V2(2,0);
    M.A[3].P=Paint+V2(1.7,0);
    M.Data[3].Block=60;
    const float Neutral=Contest(M,0,3,Paint,EFinish::Jumper);
    M.Data[3].Block=90;
    TestTrue(TEXT("Paint uses Block even on a short jumper"),
        FMath::IsNearlyEqual(Contest(M,0,3,Paint,EFinish::Jumper)-Neutral,.09f/1.6f,.001f));
    for (int J:M.Opponents(0)) M.Data[J].Block=M.Data[J].Steal=60;
    // Falloff at neutral ratings: 1 at 0.9 m, linear to 0 at 2.5 m.
    for (const auto& Row:{TPair<double,float>(.5,1.f),TPair<double,float>(.9,1.f),TPair<double,float>(1.7,.5f),
                          TPair<double,float>(2.5,0.f),TPair<double,float>(3.,0.f)})
    {
        Mark(M,3,Row.Key);
        TestTrue(FString::Printf(TEXT("Contest at %.1f m"),Row.Key),FMath::IsNearlyEqual(C(3),Row.Value,.01f));
    }
    Mark(M,3,1.3);
    M.A[3].Palm=1;
    TestTrue(TEXT("A hand up adds 0.4 m"),FMath::IsNearlyEqual(C(3),1.f,.01f));
    Mark(M,3,2.1);
    M.A[3].Palm=1;
    TestTrue(TEXT("Hand-up falloff ends at 2.9 m"),FMath::IsNearlyEqual(C(3),.5f,.01f));
    Mark(M,3,1.7);
    M.A[3].Velocity=(At-M.A[3].P).GetSafeNormal()*3.1;
    TestTrue(TEXT("Closing at 3 m/s adds 0.15"),FMath::IsNearlyEqual(C(3),.65f,.01f));
    Mark(M,3,.5);
    M.A[3].Velocity=(At-M.A[3].P).GetSafeNormal()*4.;
    TestTrue(TEXT("Capped at 1"),FMath::IsNearlyEqual(C(3),1.f,.01f));
    Mark(M,3,1.);
    M.A[3].Face=-M.A[3].Face;
    TestEqual(TEXT("Facing away does not contest"),C(3),0.f);

    // Team contest: top + 0.6 x second + 0.3 x third, capped at 1.8; penalty 22 x team.
    Mark(M,3,1.7);
    Mark(M,4,1.7,.3);
    auto R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Second defender adds 0.6 of his"),FMath::IsNearlyEqual(R.Team,.5f+.6f*C(4),.02f));
    Mark(M,3,.8);
    Mark(M,4,.8,.3);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Well doubled 1.6, about -35"),FMath::IsNearlyEqual(R.Team,1.6f,.001f) &&
        FMath::IsNearlyEqual(R.Penalty(),35.2f,.01f) && R.Band==EBand::Contested && !R.WideOpen);
    Mark(M,5,1.7,-.3);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Third defender adds 0.3 of his"),FMath::IsNearlyEqual(R.Team,FMath::Min(1.6f+.3f*C(5),1.8f),.001f) &&
        R.Team>1.6f);
    Mark(M,5,.8,-.3);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Tripled caps at 1.8, about -40"),FMath::IsNearlyEqual(R.Team,1.8f,.001f) &&
        FMath::IsNearlyEqual(R.Penalty(),39.6f,.01f));
    // Earned space lowers only the beaten defender's own contribution, exactly as before.
    Mark(M,5,20);
    auto& Bit=M.A[4].EarnedBite;
    Bit.Tier=1;
    Bit.Source=1;
    Bit.Until=M.Live+1;
    const float Scale=DribbleRead::Rules().EarnBitesScale;
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("A beaten second defender adds 0.6 of his scaled contest"),R.Earned &&
        FMath::IsNearlyEqual(R.Team,1.f+.6f*Scale,.001f) && R.Defender==3 && !R.WideOpen);
    Bit={};
    Mark(M,4,20);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Smothered alone, about -22"),FMath::IsNearlyEqual(R.Penalty(),22.f,.01f) && R.Defender==3);

    // Wide open: nobody within 3 m. A defender behind him at 2.9 m does not contest but spoils it.
    Mark(M,3,20);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Wide open"),R.WideOpen && R.Team==0 && R.Band==EBand::WideOpen && LiveBand(M,0)==EBand::WideOpen);
    Mark(M,3,-2.9);
    M.A[3].Face=V2(-1,0);
    R=Read(M,0,At,EFinish::Jumper);
    TestTrue(TEXT("Open-ish inside 3 m"),!R.WideOpen && R.Team==0 && R.Band==EBand::OpenIsh && LiveBand(M,0)==EBand::OpenIsh);

    // The make roll: same spot and timing, wide open beats open by the bonus, smothered costs 22.
    Mark(M,3,20);
    M.Data[0].Range=50; // Keep the roll off its caps.
    auto& H=M.A[0];
    H.Finish=EFinish::Jumper;
    const float Target=M.ShotTarget(0);
    auto Wide=Read(M,0,At,EFinish::Jumper);
    const auto Green=M.Grade(0,At,EFinish::Jumper,Target,5,false,&Wide);
    Mark(M,3,-2.9);
    M.A[3].Face=V2(-1,0);
    auto OpenIsh=Read(M,0,At,EFinish::Jumper);
    const auto Plain=M.Grade(0,At,EFinish::Jumper,Target,5,false,&OpenIsh);
    TestTrue(TEXT("Wide-open bonus +5"),FMath::IsNearlyEqual(Green.Pct-Plain.Pct,WideOpenPct,.01f) ||
        Green.Pct>=M.T.MaxMake);
    const auto Windows0=ShotOpenness::Windows(M,0,OpenIsh);
    const auto Good=M.Grade(0,At,EFinish::Jumper,Target+(Windows0.GreenS+Windows0.GoodS)*.5f,5,false,&OpenIsh);
    const auto Red=M.Grade(0,At,EFinish::Jumper,Target+Windows0.GoodS+.02f,5,false,&OpenIsh);
    TestTrue(TEXT("Green +5, good 0, red -20"),Plain.Band==FShotGrade::EBand::Perfect &&
        Good.Band==FShotGrade::EBand::Good && Red.Band==FShotGrade::EBand::Late &&
        FMath::IsNearlyEqual(Plain.Pct-Good.Pct,GreenPct,.01f) && FMath::IsNearlyEqual(Good.Pct-Red.Pct,RedPct,.01f));
    return true;
}

CORE_TEST(FShoulderContestTest, "T3.Rules.ShoulderContest")
bool FShoulderContestTest::RunTest(const FString&)
{
    using namespace ShotOpenness;
    auto M=OpenCourt();
    const V2 At=M.Rim(0)-V2(2,0);
    M.A[0].P=M.A[0].Prev=At;
    auto& Q=M.A[3];
    auto& D=M.Data[3];
    const auto Credit=[&](int Inches,int Block,int Help,double Gap,double Degrees,bool Jump)
    {
        D.Hidden.CourtInches=Inches;
        D.Block=Block;
        D.Hidden.RimHelp=Help;
        Mark(M,3,Gap);
        Q.Prev=Q.P;
        Q.Face=Q.Face.GetRotated(Degrees);
        Q.NormalJump=Jump;
        Q.Air=Jump ? 12.f/60 : 0;
        Q.Palm=Jump ? 0 : .35f;
        return Contest(M,0,3,At,EFinish::Lay);
    };
    for (bool Jump:{false,true})
    {
        const float Guard=Credit(71,90,90,1.9,0,Jump);
        const float Wing=Credit(76,90,90,1.9,0,Jump);
        const float Big=Credit(81,90,90,1.9,0,Jump);
        TestTrue("Each taller defender covers more ground",Guard<Wing && Wing<Big);
        TestTrue("No coverage beyond the wide-open line",Credit(81,95,95,3.01,0,Jump)==0);
        for (int Side:{-1,1})
        {
            // Val crossing the jumping helper's shoulder at the baseline.
            const float Small=Credit(71,58,42,.54,74*Side,Jump);
            const float Tall=Credit(81,58,42,.54,74*Side,Jump);
            const float Anchor=Credit(81,92,99,.54,74*Side,Jump);
            TestTrue("Size and defensive ability both matter",0<Small && Small<Tall && Tall<Anchor);
            TestFalse("Shoulder credit does not grant a blind block",M.CanSeeShooter(Q));
            const float AtLimit=Credit(71,58,42,.54,60*Side,Jump);
            TestTrue("No cliff at sixty degrees",AtLimit>.99f &&
                FMath::Abs(AtLimit-Credit(71,58,42,.54,61*Side,Jump))<.05f);
            TestTrue("No credit facing away",Credit(81,92,99,.54,95*Side,Jump)==0);
        }
    }
    Credit(81,92,99,.54,74,true);
    Q.Air=M.AirTime(Q)-1.f/60;
    TestEqual("A spent jump earns no shoulder credit",Contest(M,0,3,At,EFinish::Lay),0.f);
    Q.Air=0;
    TestEqual("Hands down earn no shoulder credit",Contest(M,0,3,At,EFinish::Lay),0.f);
    Q.Palm=.35f;
    Q.Down=.25f;
    TestEqual("A fallen player cannot contest",Contest(M,0,3,At,EFinish::Lay),0.f);
    Q.Down=0;
    M.Data[0].Hidden.CourtInches=81;
    // Keep the defender fixed so the test isolates relative height from
    // the defender's own hand range and shoulder coverage.
    for (int Inches:{67,73,81})
    {
        Credit(Inches,60,60,1.7,0,false);
        for (float Palm:{0.f,.35f})
        for (EFinish Kind:{EFinish::Lay,EFinish::Jumper,EFinish::Fade})
        {
            Q.Palm=Palm;
            M.Data[0].Hidden.CourtInches=Inches;
            const float Level=Contest(M,0,3,At,Kind);
            M.Data[0].Hidden.CourtInches=Inches+3;
            TestTrue("Matched size preserves the earned contest",
                Level>0 && Contest(M,0,3,At,Kind)==Level);
            M.Data[0].Hidden.CourtInches=Inches+5;
            const float Higher=Contest(M,0,3,At,Kind);
            TestTrue("Five inches matter unless the active hand covers them",
                Palm ? Higher==Level : Higher<Level);
            M.Data[0].Hidden.CourtInches=Inches==67 ? 70 : Inches-3;
            TestEqual("Three inches in either direction stay neutral",Contest(M,0,3,At,Kind),Level);
            if (Inches==81) continue;
            M.Data[0].Hidden.CourtInches=Inches+11;
            TestTrue("A much taller shooter reduces the same defender's pressure",
                Contest(M,0,3,At,Kind)<Level);
        }
    }
    M.Data[0].Hidden.CourtInches=81;
    const float Even=Credit(81,60,60,.7,0,false);
    // Explicit local inputs let us test the automatic contest without a CPU read.
    for (int mode=0;mode<7;++mode)
    {
        auto Court=OpenCourt();
        Court.LocalTeams=true;
        for (int I:Court.Players()) Court.Cpu[I]=false;
        Mark(Court,3,Court.T.HandRange+(mode==1 ? .25 : -.25));
        auto& Defender=Court.A[3];
        if (mode==2) Defender.Face=-Defender.Face;
        if (mode!=3)
        {
            Court.A[0].Hold=.08f;
            Court.A[0].Finish=EFinish::Jumper;
            Court.Script[0].ShootHeld=true;
        }
        if (mode==4) Court.Script[3].Jump=true;
        if (mode==5) Court.Script[3].Reach=true;
        if (mode==6) Defender.Stun=.3f;
        Court.Step(1.f/60,{});
        TestTrue("Only a free, nearby, facing defender raises a hand during the gather",
            (Defender.Palm>0)==(mode==0));
        TestTrue("Only the manual block leaves the floor",(Defender.Air>0)==(mode==4));
    }
    const float Raised=Credit(70,60,60,.7,0,false);
    Q.Palm=0;
    const float Ground=Contest(M,0,3,At,EFinish::Lay);
    TestTrue("An undersized guard can contest a higher finish better with hands up",
        FMath::IsNearlyEqual(Ground,.34f,.001f) && Ground<Raised && Raised<Even);
    for (EFinish Kind:{EFinish::Auto,EFinish::Power,EFinish::Putback})
        TestTrue("The same mismatch applies at the rim",
            FMath::IsNearlyEqual(Contest(M,0,3,At,Kind),Ground,.001f));
    M.A[0].Lay=1.f/60;
    M.A[0].GatherDefender=3;
    Q.Face=-Q.Face;
    const auto Contact=Read(M,0,At,EFinish::Lay);
    TestTrue("Ground contact does not restore the full contest",
        Contact.Top>0 && Contact.Top<=Ground && !Contact.WideOpen);
    M.A[0].Lay=0;
    M.A[0].GatherDefender=-1;
    const float Skilled=Credit(70,90,90,.7,0,false);
    TestTrue("Block technique improves a raised hand",Skilled>Raised && Skilled<Even);
    const float Timed=Credit(70,90,90,.7,0,true);
    TestTrue("A timed jump recovers the missing reach",FMath::IsNearlyEqual(Timed,Even,.001f));
    Q.Air=M.AirTime(Q)-1.f/60;
    TestTrue("A spent jump loses the extra reach",
        FMath::IsNearlyEqual(Contest(M,0,3,At,EFinish::Lay),Ground,.001f));
    for (const auto Finish:{EFinish::Jumper,EFinish::StepBack,EFinish::Fade})
    {
        for (const double Distance:{2.,7.5})
        {
            const V2 Spot=M.Rim(0)-V2(Distance,0);
            M.A[0].P=Spot;
            Mark(M,3,.55);
            D.Hidden.CourtInches=81;
            const float Level=Read(M,0,Spot,Finish).Penalty();
            D.Hidden.CourtInches=70;
            const float Passive=Read(M,0,Spot,Finish).Penalty();
            Q.Palm=.35f;
            const float Hand=Read(M,0,Spot,Finish).Penalty();
            Q.NormalJump=true;
            Q.Air=12.f/60;
            const float Jump=Read(M,0,Spot,Finish).Penalty();
            TestTrue("Post and perimeter releases reward size, technique and a live jump",
                Passive>0 && Passive<Level && Hand>Passive && Jump>=Hand);
        }
    }
    M.A[0].P=At;
    const float Matched=Credit(81,60,60,2,0,false);
    M.Data[0].Hidden.CourtInches=70;
    TestTrue("A taller active defender pressures a lower finish",
        Credit(81,60,60,2,0,false)>Matched);
    return true;
}

CORE_TEST(FGatherContactTest, "T3.Rules.RimAttack.GatherContact")
bool FGatherContactTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (int Human:{-1,0})
    for (int Side:{-1,1})
    {
        auto M=OpenCourt();
        // Test contact retention independently of the size adjustment above.
        M.Data[3].Hidden.CourtInches=M.Data[0].CourtInches();
        M.Human=Human;
        M.Selected=M.Owner;
        M.Data[0].Finish=90;
        M.Data[0].Style.Dunk=100;
        M.Data[0].Vertical=70;
        M.A[0].VerticalM=M.Data[0].VerticalBonusM();
        auto& H=M.A[0];
        const V2 Dir=V2(.5,.8660254*Side).GetSafeNormal();
        M.Ball=H.P=H.Prev=M.Rim(0)-Dir*2.47;
        H.Face=Dir;
        H.Velocity=Dir*6.4;
        H.Fuel=M.T.MaxTurbo;
        M.Z=M.T.Hand;
        FCommands C;
        C.Turbo=C.Shoot=true;
        C.Move=Dir;
        auto& D=M.A[3];
        D.P=D.Prev=H.P+Dir*(M.T.Gap+.02);
        D.Face=-Dir;
        D.Palm=.35f;
        const auto Kind=M.Choose(0,C);
        TestTrue("A running dunk is available before contact",Kind==EFinish::Auto || Kind==EFinish::Power);
        auto Clean=M;
        Clean.A[3].P=Clean.A[3].Prev=H.P+V2(-Dir.Y,Dir.X)*1.6;
        auto Brush=M;
        Brush.A[3].P=Brush.A[3].Prev=H.P+Dir*.35+V2(-Dir.Y,Dir.X)*(M.T.Gap-.01);
        // The runner spends almost all of this tick at full speed before
        // hitting the defender. His exit velocity still has to be zero.
        auto Late=M;
        Late.A[3].P=Late.A[3].Prev=H.P+Dir*(M.T.Gap+.10);
        Late.HandleShot(0,C,Dt);
        TestTrue("Trailing fraction of the step cannot restore a sprint",
            Late.A[0].GatherDefender==3 && Late.A[0].RunIn.IsNearlyZero());
        // The helper takes away rimward speed at an angle even though
        // the runner is still moving quickly down the baseline.
        auto Angle=M;
        auto& Help=Angle.A[3];
        Help.P=Help.Prev=H.P+Dir*(.6*M.T.Gap+.03)+V2(-Dir.Y,Dir.X)*(.8*M.T.Gap);
        Help.Face=(H.P-Help.P).GetSafeNormal();
        Angle.HandleShot(0,C,Dt);
        TestTrue("A hard angled stop also disrupts takeoff",
            Angle.A[0].GatherDefender==3 && Angle.A[0].Finish==EFinish::Lay &&
            (Angle.A[0].RunIn|Dir)>M.T.DriveSpeed);
        for (int Tick=0;Tick<12;++Tick)
        {
            C.Shoot=Tick==0;
            if (Clean.Phase==EPlay::Carry) Clean.HandleShot(0,C,Dt);
            if (Brush.Phase==EPlay::Carry) Brush.HandleShot(0,C,Dt);
            if (M.Phase==EPlay::Carry && !H.Lay) M.HandleShot(0,C,Dt);
        }
        TestTrue("Clear takeoff and glancing brush keep the dunk",
            Clean.Phase==EPlay::Dunk && Brush.Phase==EPlay::Dunk);
        TestTrue("A square hit preserves the defender",!D.Down && !D.Stun && !D.Bowl.StumbleSpan);
        TestTrue("The hit spends the run-up and converts to a layup",
            H.Lay>0 && H.Finish==EFinish::Lay && H.RunIn.Size()<M.T.DriveSpeed);
        if (!H.Lay) continue;
        const auto Near=ShotOpenness::Read(M,0,H.P,EFinish::Lay);
        TestTrue("One defender counts once",Near.Contesters==1 && Near.Team<=1.f);
        D.Face=Dir;
        D.Palm=0;
        const auto Across=ShotOpenness::Read(M,0,H.P,EFinish::Lay);
        TestTrue("Body contact survives the change of angle",
            Across.Defender==3 && Across.Band==ShotOpenness::EBand::Contested);
        auto Cancelled=H;
        Cancelled.Cancel();
        TestTrue("Cancelling the gather clears the defender",Cancelled.GatherDefender<0);
        for (int Tick=0;Tick<90 && M.Phase==EPlay::Carry;++Tick) M.HandleShot(0,C,Dt);
        TestTrue("Release remains a contested layup",M.Phase==EPlay::Shot && M.Scoop && M.Contested);
        TestTrue("Release clears the gather",H.GatherDefender<0);
        // The finish can carry the shooter past the original defender.
        // Start the following attempt in open space.
        D.P=D.Prev=H.P-Dir*5;
        H.Lay=Dt;
        TestEqual("Next attempt does not inherit the contact",ShotOpenness::Read(M,0,H.P,EFinish::Lay).Team,0.f);
    }
    return true;
}
