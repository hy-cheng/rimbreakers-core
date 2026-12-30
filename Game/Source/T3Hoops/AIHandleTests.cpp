#include "AIHandle.h"
#include "fixture.h"

namespace
{
void HandleCourt(FMatch &M, int Side, float Range)
{
    M.Start(-1,119,nullptr,180,true);
    M.ConfigureQuickMatch();
    const int I = M.First(Side), J = M.First(1 - Side);
    M.Gain(I);
    M.Phase = EPlay::Carry;
    M.Audit.Seed = 119;
    M.Live = 12;
    M.Clock = 10;
    M.Time = 120;
    M.Transition = -100;
    const V2 In = HoopsAI::Unit(M.Rim(Side));
    for (int K : M.Players())
    {
        auto &P = M.A[K];
        P.Cancel();
        P.P = M.Rim(1 - Side) + V2(0,K-3);
        P.Velocity = {};
        P.Face = M.TeamOf(K) == Side ? In : -In;
        P.Mark = (K + 3) % 6;
        P.Meter = 0;
        P.Fuel = 90;
        if (M.IsTeammate(I,K)) P.Lock = M.Clock;
    }
    auto &H = M.A[I];
    H.P = M.Rim(Side) - In * Range;
    H.Caught = .3f;
    H.Left = H.StepBackCard = false;
    H.Exposed = H.Shield = 0;
    H.LastCross = -100;
    M.Passer = I+1;
    M.A[J].P = H.P + In * 1.4;
    M.A[J].Plant = M.T.PlantTime;
    M.Data[I].Handle = 90;
    M.Data[I].ReplacesMove.Reset();
    M.Data[J].Power = 40;
    M.Ball = H.P;
    auto &N = M.Plans[I];
    N = {};
    N.Id = M.Id;
    N.Owner = I;
    N.Phase = M.Phase;
    N.Selected = M.Selected;
}
}

CORE_TEST(FHandleSpotChoiceTest, "T3.Policy.Handle.SpotChoice")
bool FHandleSpotChoiceTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using namespace SigMoves;
    for (int Side : {0,1})
    {
        FMatch Court;
        HandleCourt(Court, Side, 6.f);
        const int H=Court.Owner, Out=H+2;
        Court.Data[H].Handle=35;
        Court.Data[Out].Handle=90;
        Court.Data[Court.A[H].Mark].Steal=80;
        Court.A[H].Velocity=Unit(Court.Rim(Side))*2.;
        Court.Dribbling=true;
        Court.A[Out].Lock=0;
        Court.A[Out].P=Court.A[H].P+V2(0,4.);
        {
            FMatch Help=Court;
            Help.Decide(Out,Help,1.f/Help.T.Decision.Hz);
            TestTrue(TEXT("Open guard shows for the moving handler"),Help.Plans[Out].Urgent &&
                (Help.Plans[Out].FeedFacing|Unit(Help.A[H].P-Help.A[Out].P))>.9);
        }
        {
            FMatch Open=Court;
            const V2 In=Unit(Open.Rim(Side));
            Open.A[Open.A[H].Mark].P=Open.A[H].P+V2(0,-1.15);
            Open.A[Open.A[H].Mark].Face=V2(0,1.);
            Open.Data[H].Finish=95;
            Open.Data[H].Power=95;
            Open.A[H].P+=In*1.9;
            Open.A[Open.A[H].Mark].P+=In*1.9;
            Open.A[Out].P+=In*1.9;
            Open.Decide(H,Open,1.f/Open.T.Decision.Hz);
            TestTrue(TEXT("Weak handle keeps the clear lane beside pressure"),
                !Open.Plans[H].Edge.Pass && Open.Plans[H].Target==Open.Rim(Side));
            Open.Decide(Out,Open,1.f/Open.T.Decision.Hz);
            TestFalse(TEXT("Outlet does not cut across the open drive"),Open.Plans[Out].Urgent &&
                (Open.Plans[Out].FeedFacing|Unit(Open.A[H].P-Open.A[Out].P))>.9);
            for (int t=0;t<120 && Open.Phase==EPlay::Carry && !Open.A[H].Lay;++t) Open.Step(1.f/60,{});
            TestTrue(TEXT("Drive reaches a finish with the passing option still available"),
                Open.Owner==H && (Open.Phase==EPlay::Dunk || Open.A[H].Lay));
        }
        Court.Decide(H,Court,1.f/Court.T.Decision.Hz);
        TestTrue(TEXT("Pressured weak handler finds open guard"),Court.Plans[H].Edge.Pass && Court.Plans[H].Edge.PassTarget==Out);
        HandleCourt(Court, Side, 4.1f);
        const int Big=Court.Owner;
        const V2 Toward=Unit(Court.Rim(Side));
        Court.Data[Big].Power=Court.Data[Big].Finish=95;
        Court.A[Court.A[Big].Mark].P=Court.A[Big].P-Toward*2.;
        {
            FMatch Catch=Court;
            Catch.ThreatState.Move=TripleThreat::EMove::Catch;
            Catch.A[Catch.A[Big].Mark].P=Catch.A[Big].P-Toward*1.4;
            FCommands Cmd;
            TestTrue(TEXT("Rip past the trailer instead of taking the catch jumper"),
                TripleThreat::Resolve(Catch,Big,Cmd,1.f/60) && !Cmd.Shoot && (Cmd.Move|Toward)>.9);
            for (int Tick=0; Tick<120 && Catch.Phase==EPlay::Carry && !Catch.A[Big].Lay; ++Tick) Catch.Step(1.f/60,{});
            const auto& H=Catch.A[Big];
            TestTrue(TEXT("Continue the open catch into an actual rim gather"),
                Catch.Owner==Big && (Catch.Phase==EPlay::Dunk || (H.Lay && H.Finish==EFinish::Lay)));
        }
        Court.Plans[Big].PlantJumper=true;
        Court.Decide(Big,Court,1.f/Court.T.Decision.Hz);
        const auto& Attack=Court.Plans[Big];
        TestTrue(TEXT("Inside scorer takes the open paint before planting for a jumper"),
            !Attack.PlantJumper && Attack.Run && Attack.Target==Court.Rim(Side) && !Attack.Edge.Shoot);
        HandleCourt(Court, Side, 3.5f);
        Court.Data[Big].Power=Court.Data[Big].Finish=95;
        Court.Plans[Big].AdvantageUntil=Court.Live+.25f;
        Court.Decide(Big,Court,1.f/Court.T.Decision.Hz);
        TestTrue(TEXT("A smaller guard back in front is a post mismatch"), Court.Plans[Big].Edge.Post);
        HandleCourt(Court, Side, 6);
        const int I = Court.Owner;
        const V2 In = Unit(Court.Rim(Side));
        for (double Range : {1.0, 2.75, 3.0})
        {
            FMatch M = Court;
            M.A[I].P = M.Rim(Side) - In * Range;
            M.A[M.A[I].Mark].P = M.A[I].P + In;
            FIntent Plan;
            TestFalse(TEXT("No perimeter flick inside the rim band"),Dribble(FPlanRead(M,I),Plan,{},{}));
            TestTrue(TEXT("No hidden stick command"),Plan.Edge.Flick.IsNearlyZero() && !Plan.Edge.Pick);
        }
        {
            FMatch M = Court;
            auto &N = M.Plans[I];
            const FPlanRead Read(M,I);
            TestTrue(TEXT("A first size-up is available"), Dribble(Read,N,{},{}));
            RecordHandle(M,Read,N.Edge);
            const float Until = N.NextSizeUp;
            TestTrue(TEXT("The pause is one to 1.8 seconds"), Until >= M.Live+1 && Until <= M.Live+1.8f);
            N.Edge = {};
            // Check the timing independently of per-touch move caps and variety.
            N.Crosses = 0;
            M.A[I].MoveLedger = {};
            M.Live = Until - .05f;
            TestFalse(TEXT("Do not chain another size-up after the stick resets"), Dribble(Read,N,{},{}));
            TestTrue(TEXT("No second move or reroll"), N.Edge.Flick.IsNearlyZero() && N.NextSizeUp == Until);
            M.Live = Until;
            TestTrue(TEXT("Another size-up can be priced after the pause"), Dribble(Read,N,{},{}));
        }
        const int Seed = Court.Rand.GetCurrentSeed();
        constexpr int K = FMoveLedger::Keys;
        int Counts[K]{};
        int Accepted = 0, Peak = 0;
        for (int Trial=0;Trial<60;++Trial)
        {
            FIntent Plan;
            Court.Id++;
            const FPlanRead R(Court,I);
            if (!Dribble(R,Plan,{},{})) break;
            const auto &C = Plan.Edge;
            const int Key = FMoveLedger::Key(C.ContextFamily,C.Take);
            TestTrue(TEXT("Use the shared B or LT+B path"),C.Pick && C.ContextFamily == EFamily::Dribble &&
                     C.Take != ETake::Auto && !C.Flick.IsNearlyZero());
            TestTrue(TEXT("Rotate equivalent safe exits"),Court.A[I].MoveLedger.Last != Key);
            const auto Before = Court.A[I].MoveLedger.Total;
            RecordHandle(Court,R,C);
            TestTrue(TEXT("A single commitment"),Court.A[I].MoveLedger.Total == Before+1);
            FMatch Actual = Court;
            Actual.Act(I,C,1.f/Court.T.Verification.SimulationHz);
            TestTrue(TEXT("Move accepted by gameplay"),Actual.A[I].CrossAge > 0 && !Actual.A[I].MoveClip.IsNone());
            ++Accepted;
            Peak = FMath::Max(Peak,++Counts[Key]);
        }
        TestEqual(TEXT("All planted-guard choices resolve"),Accepted,60);
        TestTrue(TEXT("No dominant handle on equivalent repeated reads"),Peak * 100 <= Accepted * 35);
        TestEqual(TEXT("No gameplay draw from planning"),Court.Rand.GetCurrentSeed(),Seed);
        UE_LOG(LogTemp,Display,TEXT("AI HANDLE_TEST side=%d spot=perimeter choices=%d peak=%d"),Side,Accepted,Peak);
    }
    return true;
}

CORE_TEST(FHandlePostEntryTest, "T3.Policy.Handle.PostEntry")
bool FHandlePostEntryTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0,1})
    {
        FMatch M;
        HandleCourt(M,Side,2.f);
        const int I=M.Owner, J=M.A[I].Mark;
        auto &P=M.A[I];
        auto &A=M.Data[I], &D=M.Data[J];
        const V2 In=Unit(M.Rim(Side));
        P.Face=-In;
        P.ForwardRig=true;
        M.A[J].ForwardRig=false;
        A.Power=D.Power=45;
        A.HeightInches=81;
        D.HeightInches=76;
        A.Hidden.CourtInches=80;
        D.Hidden.CourtInches=78;
        TestFalse(TEXT("Neither a rig nor rounding creates a post mismatch"),SigMoves::ReadSpot(M,I).Mismatch);
        D.Hidden.CourtInches=77;
        TestTrue(TEXT("Three actual inches are visible to the move picker"),SigMoves::ReadSpot(M,I).Mismatch);
        TestTrue(TEXT("The two views of the matchup agree"),A.InchesOver(D)==3 && D.InchesOver(A)==-3);
        D.Hidden.CourtInches=D.HeightInches=0;
        TestFalse(TEXT("An unknown defender height grants no mismatch"),SigMoves::ReadSpot(M,I).Mismatch);
        TestTrue(TEXT("An absent measurement is neutral"),A.InchesOver(D)==0 && D.InchesOver(A)==0);
        A.Hidden.CourtInches=79;
        D.Hidden.CourtInches=78;
        A.Power=88;
        D.Power=65;
        A.Hidden.Close=A.Hidden.BaseFinish=A.Finish=89;
        TestTrue(TEXT("A scorer can call for position just below the old height boundary"),SeekPost(M,I,J));
        A.Hidden.CourtInches=80;
        A.Hidden.Close=A.Hidden.BaseFinish=A.Finish=48;
        TestFalse(TEXT("Crossing a height boundary alone cannot justify leaving the wing"),SeekPost(M,I,J));
        auto Starts=[&]()
        {
            // Try both the interior option pool and the full planner. A
            // different roll on the next read cannot bypass eligibility.
            int Count=0;
            for (int Seed=1; Seed<=32; ++Seed)
            {
                M.Audit.Seed=Seed;
                FIntent Plan{};
                PlayInterior(FPlanRead(M,I),Plan);
                if (Plan.HoldPost) ++Count;
                M.Plans[I]={};
                M.Decide(I,M,1.f/M.T.Decision.Hz);
                if (M.Plans[I].HoldPost) ++Count;
            }
            return Count;
        };
        A.Hidden.CourtInches=70;
        D.Hidden.CourtInches=80;
        D.HeightInches=81;
        A.Power=36;
        D.Power=76;
        A.Hidden.Close=A.Hidden.BaseFinish=A.Finish=81;
        A.Hidden.Contact=55;
        TestEqual(TEXT("Finish alone cannot start a no-gain post"),Starts(),0);
        D.Hidden.CourtInches=70;
        D.Power=38;
        A.Hidden.Close=A.Hidden.BaseFinish=A.Finish=52;
        TestEqual(TEXT("A guard facing away can pivot without backing down"),Starts(),0);
        A.Power=49;
        D.Power=29;
        TestEqual(TEXT("Power relative to a weak mark is not a post skill"),Starts(),0);
        A.Power=80;
        D.Power=79;
        TestTrue(TEXT("A powerful player can work an even matchup"),Starts()>0);
        P.P=M.Ball=M.Rim(Side)-In*3.6;
        M.A[J].P=P.P+In*1.1;
        D.Power=48;
        TestTrue(TEXT("A skilled short player can still post a weaker guard"),Starts()>0);
        M.A[J].P=P.P-In*1.1;
        TestEqual(TEXT("Do not back down a defender left behind"),Starts(),0);
        auto &N=M.Plans[I];
        N={};
        P.Post.Active=P.Post.Armed=true;
        P.Post.Age=.7f;
        P.Post.Contact=-1;
        M.Decide(I,M,1.f/M.T.Decision.Hz);
        TestTrue(TEXT("Release a vacated seal into the clear lane"),
            !N.HoldPost && !N.Edge.Post && !N.Edge.Shoot && N.Target==M.Rim(Side) && N.Run);
        M.Act(I,M.Steer(I,1.f/60),1.f/60);
        TestTrue(TEXT("The actual dribble leaves the seal without a forced shot"),
            !P.Post.Active && !P.Hold && !P.Lay && M.Owner==I);
    }
    return true;
}

CORE_TEST(FHandlePostSequenceTest, "T3.Policy.Handle.PostSequence")
bool FHandlePostSequenceTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using namespace SigMoves;
    for (int Side : {0,1})
    {
        FMatch M;
        HandleCourt(M,Side,3.5f);
        const int I = M.Owner;
        auto &P = M.A[I];
        const V2 In = Unit(M.Rim(Side));
        P.Face = -In;
        P.ForwardRig = true;
        M.A[P.Mark].ForwardRig = false;
        M.Data[I].Power = 95;
        M.Data[I].Finish = 90;
        auto &N = M.Plans[I];
        const float Dt = 1.f / M.T.Verification.SimulationHz;
        const FPlanRead R(M,I);
        TestTrue(TEXT("Guarded block catch is a post read"),HandleSpot(R).Spot == ESpot::Post);
        TestTrue(TEXT("Big holds the post on a guarded feed"),PlayInterior(R,N) &&
            N.Edge.ContextFamily == EFamily::PostUp && N.Edge.Post);
        RecordHandle(M,R,N.Edge);
        M.Act(I,M.Steer(I,Dt),Dt);
        TestTrue(TEXT("Seal is active and armed"),P.Post.Active && P.Post.Armed);
        TestTrue(TEXT("Hold between planner ticks"),M.Steer(I,Dt).Post);
        const double Before = Gap(P.P,R.Hoop);
        bool Exited = false;
        for (int Tick=0;Tick<90 && !Exited;++Tick)
        {
            M.Live += Dt;
            if (Tick%3 == 0)
            {
                N.Edge = {};
                N.HoldPost = false;
                if (!PlayInterior(R,N)) break;
                Exited = N.Edge.ContextFamily != EFamily::None;
                RecordHandle(M,R,N.Edge);
            }
            M.Act(I,M.Steer(I,Dt),Dt);
        }
        TestTrue(TEXT("Back down then choose one exit"),Exited && Gap(P.P,R.Hoop) < Before && P.MoveLedger.Total == 2);
        TestTrue(TEXT("Exit actually starts"),P.Post.Drop || P.Post.Hook || P.CrossAge || P.Hold || P.Pose=="PumpFake");

        FMatch Fake;
        HandleCourt(Fake,Side,1.8f);
        auto &H = Fake.A[I];
        H.ForwardRig = false;
        Fake.A[H.Mark].ForwardRig = true;
        Fake.A[H.Mark].P = H.P + In;
        Fake.Data[I].Power = Fake.Data[I].Finish = 45;
        Fake.Data[H.Mark].Power = 90;
        Fake.Data[I].HeightInches = Fake.Data[H.Mark].HeightInches;
        auto &Plan = Fake.Plans[I];
        const FPlanRead Low(Fake,I);
        TestTrue(TEXT("Guarded rim catch sells a fake"),PlayInterior(Low,Plan) &&
            Plan.Edge.ContextFamily == EFamily::PumpFake);
        const int Attempts = Fake.Audit.Shots;
        Fake.Audit.Decision(Fake,I,Plan.Edge,Plan.Hold);
        TestEqual(TEXT("Fake is a tap in the decision audit"), Fake.Audit.Shots, Attempts);
        Fake.Act(I,Fake.Steer(I,Dt),Dt);
        TestTrue(TEXT("Use the live fake and bite path"),H.Pose=="PumpFake" && H.DeadDribble &&
            !H.Post.Active && !H.Committed && !H.Lay && PumpMark(Fake,true)==H.Mark);
        H.Lock = 0;
        Fake.Clock = Fake.T.Shot.DesperationBelowS;
        TestFalse(TEXT("Never spend the deadline on another setup"),PlayInterior(Low,Plan));
    }
    return true;
}

CORE_TEST(FHandlePostCommitmentTest, "T3.Policy.Handle.PostCommitment")
bool FHandlePostCommitmentTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using SigMoves::EFamily;
    // Both bodies share the medium rig. Read their real heights on the catch.
    for (int Side : {0,1})
    {
        FMatch M;
        HandleCourt(M,Side,3.6f);
        const int I=M.Owner, J=M.A[I].Mark;
        auto &A=M.Data[I], &B=M.Data[J];
        A.HeightInches=B.HeightInches=76;
        A.Hidden.CourtInches=79;
        B.Hidden.CourtInches=73;
        M.A[I].ForwardRig=M.A[J].ForwardRig=false;
        A.Power=B.Power=70;
        A.Hidden.Close=A.Hidden.BaseFinish=A.Finish=76;
        A.Hidden.Contact=65;
        TestTrue(TEXT("Skilled finisher can seal high"),CanSealHigh(M,I,J));
        B.Power=80;
        TestFalse(TEXT("A stronger guard can hold position"),CanSealHigh(M,I,J));
        B.Power=A.Power;
        A.Hidden.Contact=40;
        TestFalse(TEXT("Height alone cannot finish through contact"),CanSealHigh(M,I,J));
        A.Hidden.Contact=65;
        B.Hidden.CourtInches=0;
        B.HeightInches=0;
        TestFalse(TEXT("Missing size never grants priority"),CanSealHigh(M,I,J));
        B.Hidden.CourtInches=73;
        B.HeightInches=76;
        const float Dt=1.f/M.T.Verification.SimulationHz;
        M.Decide(I,M,3*Dt);
        const auto &N=M.Plans[I];
        TestTrue(TEXT("Equal strength and a six-inch reach edge earn a backdown"),
            N.Edge.Post && N.HoldPost && N.Edge.ContextFamily==EFamily::PostUp);
        auto &P=M.A[I];
        const V2 In=Unit(M.Rim(Side));
        P.P=M.Ball=M.Rim(Side)-In*2.;
        P.Face=-In;
        P.Post.Active=P.Post.Armed=true;
        P.Post.Age=.4f;
        P.Post.Contact=J;
        M.A[J].P=P.P+In*.8;
        M.Decide(I,M,3*Dt);
        TestTrue(TEXT("Turn over the smaller defender after the first bump"),
            N.Edge.Post && N.Edge.Shoot && N.Edge.ContextFamily==EFamily::PowerLay);
    }
    for (int Side : {0,1})
    for (bool Power : {true,false})
    {
        FMatch M;
        HandleCourt(M,Side,3.8f);
        const int I=M.Owner;
        auto &P=M.A[I];
        const int J=P.Mark;
        auto &N=M.Plans[I];
        const V2 In=Unit(M.Rim(Side));
        P.Face=-In;
        P.Post.Active=P.Post.Armed=true;
        N.PostStarted=M.Live;
        M.Data[I].Power=Power ? 57 : 42;
        M.Data[I].Finish=Power ? 91 : 39;
        M.Data[J].Power=Power ? 42 : 39;
        const float Dt=1.f/M.T.Verification.SimulationHz;
        // The planted hips move on the loaded part of each beat. Each
        // recovery is stationary. Three bumps have not yet reached the hook.
        bool Held=true;
        for (int Tick=1; Tick<=126; ++Tick)
        {
            M.Live+=Dt;
            P.Post.Age+=Dt;
            M.Clock-=Dt;
            P.P+=In*(Dt*2.*P.Post.Impact());
            const bool Contact=Tick>=20;
            P.Post.Contact=Contact ? J : INDEX_NONE;
            M.A[J].P=P.P+In*(Contact ? .8 : 1.2);
            M.Ball=P.P;
            if (Tick%3) continue;
            M.Decide(I,M,3*Dt);
            if (Tick==18) TestTrue(TEXT("The approach alone earns no extra bump"),N.PostGainAt<0);
            Held &= N.HoldPost && N.Edge.Post && !N.Edge.Shoot && !N.Edge.Pass;
        }
        TestTrue(TEXT("Keep gaining against one defender beyond three beats"),Held);
        const auto Hold=N;
        M.Clock=M.T.Shot.BestLookByS;
        M.Decide(I,M,3*Dt);
        TestTrue(TEXT("The late clock still permits an earned bump"),N.HoldPost && N.Edge.Post);
        FMatch Late=M;
        Late.Clock=Late.T.Shot.DesperationBelowS+Dt;
        Late.Decide(I,Late,3*Dt);
        TestTrue(TEXT("One more read on the last pressure beat"),Late.Plans[I].HoldPost);
        for (int Tick=0;Tick<125 && Late.Phase==EPlay::Carry && Late.Owner==I;++Tick)
            Late.Step(Dt,{});
        TestTrue(TEXT("Release before the clock expires after a productive seal"),
            Late.Phase==EPlay::Shot && Late.Clock>0);
        M.Clock=M.T.Shot.DesperationBelowS;
        TestFalse(TEXT("Leave time for the last shot"), PlayInterior(FPlanRead(M,I),N));
        M.Clock=7;
        N=Hold;
        // Back-and-forth contact at the same depth cannot renew the hold.
        for (int Tick=1; Tick<=60; ++Tick)
        {
            M.Live+=Dt;
            P.Post.Age+=Dt;
            P.P+=In*(Tick%2 ? .02 : -.02);
            M.A[J].P=P.P+In*.8;
            if (Tick%3) continue;
            N.Edge={};
            N.HoldPost=false;
            PlayInterior(FPlanRead(M,I),N);
            if (!N.HoldPost) break;
        }
        TestFalse(TEXT("A stopped post returns to the regular exit reads"),N.HoldPost);
        N=Hold;
        P.P=M.Rim(Side)-In*(M.PostRules.HookM-.05f);
        M.A[J].P=P.P+In*.8;
        M.Ball=P.P;
        M.Decide(I,M,3*Dt);
        if (!Power)
        {
            TestTrue(TEXT("Do not force a contested hook at maximum range"),N.HoldPost && !N.Edge.Shoot);
            P.P=M.Rim(Side)-In*(M.T.Under-.05f);
            M.A[J].P=P.P+In*.8;
            M.Ball=P.P;
            M.Decide(I,M,3*Dt);
            TestTrue(TEXT("Still have a close move after earning deep position"),
                N.Edge.Post && !N.HoldPost && !N.Edge.Pass && N.Edge.ContextFamily!=EFamily::None);
            continue;
        }
        TestTrue(TEXT("Punish the mismatch on the next decision"),
            N.Edge.Post && N.Edge.Shoot && N.Edge.ContextFamily==EFamily::PowerLay);
        M.Act(I,M.Steer(I,Dt),Dt);
        TestTrue(TEXT("The existing post motor accepts the shot"),P.Post.Hook && P.Committed);
    }
    return true;
}

CORE_TEST(FHandlePostHelpTest, "T3.Policy.Handle.PostHelp")
bool FHandlePostHelpTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0,1})
    {
        FMatch M;
        HandleCourt(M,Side,3.f);
        const int I=M.Owner, J=M.A[I].Mark;
        const V2 In=Unit(M.Rim(Side)), Wing=Across(In);
        auto &P=M.A[I];
        auto &N=M.Plans[I];
        const float Dt=1.f/M.T.Verification.SimulationHz;
        P.Face=-In;
        P.Post.Active=P.Post.Armed=true;
        P.Post.Age=1;
        P.Caught=2;
        N.PostStarted=N.SealedAt=M.Live-1;
        N.PostDepthM=3;
        N.PostGainAt=M.Live-.10f;
        M.A[J].P=P.P+In*.85;
        M.Data[I].Power=90;
        M.Data[I].Finish=90;
        M.Data[I].Hidden.Vision=90;
        M.Passer=-1;
        auto &Shooter=M.A[I+1];
        Shooter.Lock=0;
        Shooter.P=P.P-In*4.2;
        M.Data[I+1].Range=95;
        auto &Helper=M.A[J+1];
        Helper.P=P.P+Wing*2.;
        Helper.Face=-Wing;
        Helper.Velocity=-Wing*4.;
        TestFalse(TEXT("A stunt has not committed two defenders"),M.TrapPair(J,J+1));
        M.Decide(I,M,3*Dt);
        TestTrue(TEXT("Keep the seal through a feint"),N.HoldPost && N.Edge.Post && !N.Edge.Pass);
        // Projection can show two defenders even after one has turned away.
        // The handler must feel pressure before passing up the one-on-one.
        FMatch Projected=M;
        Projected.A[J+1].P=P.P+Wing*1.2;
        Projected.A[J+1].Velocity={};
        TestTrue(TEXT("The projected lane looks doubled"),Projected.TrapPair(J,J+1));
        M.Decide(I,Projected,3*Dt);
        TestTrue(TEXT("A projected closeout cannot invent a double"),N.HoldPost && !N.Edge.Pass);
        // Once the helper actually steps in, play the safe kick-out on this read.
        Helper.P=P.P+Wing*1.2;
        Helper.Velocity={};
        M.TrackContainment(Dt);
        TestTrue(TEXT("The second defender is now guarding the ball"),M.TrapPair(J,J+1));
        Shooter.P-=Wing*2.;
        const auto Denied=FPlanRead(M,I).DeliveryTo(I+1);
        M.Decide(I,M,3*Dt);
        TestTrue(TEXT("A covered passing angle still vetoes the throw"),!Denied.ExchangeLane && !N.Edge.Pass);
        Shooter.P=P.P-In*4.2;
        M.Decide(I,M,3*Dt);
        TestTrue(TEXT("Feed the open shooter without waiting for a trap timer"),
            N.Edge.Pass && N.Edge.PassTarget==I+1 && !N.HoldPost && !N.Edge.Post);
        // Live 145040 t932 and 145044 t1894. The helper is already
        // committed on the very first read, before the handler turns.
        {
            FMatch Fresh=M;
            Fresh.A[I].Post={};
            Fresh.A[I].Face=In;
            auto& First=Fresh.Plans[I];
            First.PostStarted=First.SealedAt=First.PostGainAt=-1;
            Fresh.A[I+1].P=P.P-In*3.-Wing*3.;
            Fresh.Data[I+1].Range=50;
            const auto Feed=FPlanRead(Fresh,I).DeliveryTo(I+1);
            TestTrue(TEXT("A safe relief pass without a mandatory finish"),
                Feed.Open && Feed.LiveLane && Feed.ExchangeLane && !Feed.Mandatory && !Feed.OpenPoints);
            FMatch Stunt=Fresh;
            Stunt.Containment={};
            Stunt.Decide(I,Fresh,3*Dt);
            TestTrue(TEXT("A predicted double alone still permits the mismatch"),
                Stunt.Plans[I].HoldPost && !Stunt.Plans[I].Edge.Pass);
            Fresh.Decide(I,Fresh,3*Dt);
            TestTrue(TEXT("Skip the empty backdown when the outlet is already visible"),
                First.Edge.Pass && First.Edge.PassTarget==I+1 && !First.Edge.Post &&
                !First.HoldPost && First.PostStarted<0);
        }
        // A pass clears the backdown before the motor chooses the throw.
        // The forecast must see the same overhead lane over a short guard.
        {
            FMatch High=M;
            High.Data[I].Hidden.CourtInches=82;
            High.Data[I].Hidden.Accuracy=High.Data[I].Hidden.Security=95;
            High.Data[J+1].Hidden.CourtInches=69;
            High.A[J].Prev=High.A[J].P;
            auto& D=High.A[J+1];
            High.A[I+1].P=High.A[I+1].Prev=P.P-In*5.5;
            D.P=D.Prev=P.P-In*.85;
            D.Face=In;
            D.Palm=.25f;
            High.Containment={};
            High.TrackContainment(Dt);
            const auto Feed=FPlanRead(High,I).DeliveryTo(I+1);
            High.A[I].Post={};
            const auto Released=FPlanRead(High,I).DeliveryTo(I+1);
            TestTrue(TEXT("A guard in the outlet lane permits a standing overhead pass"),
                Released.ExchangeLane && Released.Open && Released.Value>=0);
            TestTrue(TEXT("A post outlet prices the throw after the pivot releases"),
                Feed.ExchangeLane==Released.ExchangeLane && Feed.Risk==Released.Risk && Feed.Open==Released.Open);
            High.A[I].Post=P.Post;
            High.Data[J+1].Hidden.CourtInches=82;
            TestFalse(TEXT("The same lane stays covered against another big"),
                FPlanRead(High,I).DeliveryTo(I+1).ExchangeLane);
            High.Data[J+1].Hidden.CourtInches=69;
            High.Decide(I,High,3*Dt);
            TestTrue(TEXT("Pass over the short helper on an actual double"),
                High.Plans[I].Edge.Pass && High.Plans[I].Edge.PassTarget==I+1);
            High.Act(I,High.Steer(I,Dt),Dt);
            TestTrue(TEXT("The pass command releases the seal and lifts the ball"),
                !High.A[I].Post.Active && High.A[I].Throw.Overhead && High.PassReceiver==I+1);
        }
        // A defender crossing in front of a real double is not part of
        // the trap. Read the other two even if this player is listed first.
        auto &Third=M.A[J+2];
        const auto Before=Third;
        Third.P=P.P-Wing*1.2;
        Third.Face=Wing;
        Helper.Face=Wing;
        M.Containment={};
        M.TrackContainment(Dt);
        TestTrue(TEXT("The third player completes the trap"),M.TrapPair(J,J+2) && !M.TrapPair(J,J+1));
        M.Decide(I,M,3*Dt);
        TestTrue(TEXT("A crossing defender cannot hide the kick-out"),N.Edge.Pass && N.Edge.PassTarget==I+1);
        Third=Before;
        M.Containment={};
        Helper.P=P.P+Wing*5.;
        Shooter.Lock=10;
        for (double Sign:{-1.,1.})
        {
            N.PostDepthM=N.PostGainAt=-1;
            M.A[J].P=P.P+In*.4+Wing*(Sign*1.1);
            M.Decide(I,M,3*Dt);
            TestTrue(TEXT("Take an overplayed shoulder even on the first bump"),
                N.Edge.ContextFamily==SigMoves::EFamily::DropStep && N.Edge.Post && (N.Edge.Move|Wing)*Sign<0);
            FMatch Turn=M;
            Turn.Act(I,Turn.Steer(I,Dt),Dt);
            TestTrue(TEXT("The motor steps toward the open side"),
                Turn.A[I].Post.Drop && (Turn.A[I].Stride|Wing)*Sign<0);
            N.PostDepthM=3;
            N.PostGainAt=M.Live-.10f;
            Helper.P=P.P+In*.9-Wing*(Sign*.85);
            Helper.Face=In;
            M.Decide(I,M,3*Dt);
            TestTrue(TEXT("Stay on the block if the turn runs into help"),N.HoldPost && N.Edge.Move.IsNearlyZero());
            Helper.P=P.P+Wing*5.;
        }
    }
    return true;
}
