#include "SetPlay.h"
#include "SetBook.h"
#include "QuickSets.h"
#include "AIAdvantage.h"
#include "AIDriveKick.h"
#include "TrioPlay.h"

#include "recast.h"
#include "fixture.h"

CORE_TEST(FOpenBackcutTest, "T3.Policy.Three.OpenBackcut")
bool FOpenBackcutTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    // Live 276601974, first free spacing read at 11031. Two defenders on
    // the wing, an uncovered finisher at the top, one weak-side shooter.
    const FName Players[] = {"zane", "nour_el_sayed", "mina_takahashi", "saran_batbayar", "kenzo", "roxy"};
    for (int Side : {0, 1})
    for (int Flank : {-1, 1})
    for (bool Burst : {false, true})
    {
        FMatch M;
        FName Lineup[6];
        for (int J : M.Players()) Lineup[J] = Players[(J + 3 * Side) % 6];
        M.Start(-1, 276601974, Lineup, 300, true);
        M.ConfigureQuickMatch();
        M.FirstStepEnabled = Burst;
        const int C = M.First(Side), H = C + 1, W = C + 2, D = M.First(1 - Side);
        M.Phase = EPlay::Loose;
        M.Gain(H);
        M.Live = 184;
        M.Clock = 8.2f;
        M.Transition = -1;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        auto Place = [&](int I, double Depth, double Width, int Mark) {
            auto &P = M.A[I];
            P.Cancel();
            P.P = P.Prev = Rim - In * Depth + V2(0, Flank * Width);
            P.Velocity = {};
            P.Mark = Mark;
            P.Route = ERoute::Space;
            P.Fuel = M.TurboCapacity(I);
            M.Plans[I] = {};
        };
        Place(C, 7.3, 0, D + 1);
        Place(H, 1.43, 3.58, D);
        Place(W, 1.14, -7.21, D + 2);
        Place(D, 2.42, 1.91, H);
        Place(D + 1, 1.89, 2.35, C);
        Place(D + 2, .53, -5.18, W);
        M.Ball = M.A[H].P;
        auto &Call = M.Audit.Trio;
        Call.Id = M.Id;
        Call.Roller = C;
        Call.Wing = W;
        Call.Handler = H;
        auto &P = M.A[C];
        auto &Ball = M.A[H];
        auto &Guard = M.A[D + 1];
        const V2 Original = Guard.P;
        const auto Read = [&]() { return OpenRimCutter(M, M); };
        TestEqual(TEXT("An unmarked finisher beats an automatic pick"), Read(), C);
        Guard.P = Rim - In * 3.;
        TestEqual(TEXT("A defender in the seam takes away the run"), Read(), INDEX_NONE);
        Guard.P = Original;
        const V2 Corner = M.A[W].P;
        M.A[W].P = Rim - In * 5.5;
        TestEqual(TEXT("A teammate standing in the seam also blocks the run"), Read(), INDEX_NONE);
        M.A[W].P = Corner;
        const int Selected = M.Selected;
        M.Selected = C;
        TestEqual(TEXT("Never move the player's own receiver"), Read(), INDEX_NONE);
        M.Selected = Selected;
        M.Plans[C].CalledPick = true;
        TestEqual(TEXT("A requested screen keeps its screener"), Read(), INDEX_NONE);
        M.Plans[C].CalledPick = false;
        Ball.Velocity = Unit(Rim - Ball.P) * 4.;
        TestEqual(TEXT("Leave the handler's downhill lane clear"), Read(), INDEX_NONE);
        Ball.Velocity = Unit(Rim - Ball.P) * 1.1;
        TestEqual(TEXT("Protect the start of the drive before full speed"), Read(), INDEX_NONE);
        Ball.Velocity = {};
        const V2 OnBall = M.A[D].P;
        Guard.P = M.A[D].P = Rim - In * 7. + V2(0, -Flank * 6.);
        TestEqual(TEXT("A clean path for the handler takes priority"), Read(), INDEX_NONE);
        Ball.DeadDribble = true;
        TestEqual(TEXT("After pickup the cutter can use the open lane"), Read(), C);
        Guard.P = P.P - In * (M.T.Gap + .1);
        TestEqual(TEXT("Cut behind a high-side denial without waiting for an open pass"), Read(), C);
        Ball.DeadDribble = false;
        M.A[D].P = OnBall;
        Guard.P = Original;
        M.A[W].Cut = .4f;
        TestEqual(TEXT("Do not send a second cutter"), Read(), INDEX_NONE);
        M.A[W].Cut = 0;
        auto& Pop=M.A[W];
        Pop.Route=ERoute::Pop;
        Pop.RouteTime=.7f;
        Pop.Destination=Corner;
        TestEqual(TEXT("An unrelated pop in the corner leaves the seam free"), Read(), C);
        Pop.Destination=Rim-In*3.;
        TestEqual(TEXT("A pop into the seam has priority"), Read(), INDEX_NONE);
        const auto Start=P.P;
        P.P=Rim-In*4.7;
        Pop.P=Rim-In*6.9+V2(0,-Flank*2.5);
        Pop.Destination=Rim-In*7.1;
        TestEqual(TEXT("A pop arriving behind the cutter leaves a clear run"),Read(),C);
        Pop.Destination+=V2(0,Flank*2.5);
        TestEqual(TEXT("Crossing behind the cutter leaves a clear run"),Read(),C);
        Pop.P=Rim-In*4.75+V2(0,-Flank*2.5);
        Pop.Destination=Rim-In*4.75+V2(0,Flank*2.5);
        TestEqual(TEXT("Do not crowd the takeoff even just behind the cutter"),Read(),INDEX_NONE);
        P.P=Start;
        Pop.P=Corner;
        Pop.Destination=Rim-In*4.+V2(0,Flank*5.);
        TestEqual(TEXT("Do not cross a pop on the way to the rim"), Read(), INDEX_NONE);
        Pop.Destination=Rim-In*4.+V2(0,-Flank*5.);
        M.Audit.RimCutter=Read();
        TestTrue(TEXT("The other player finishes a wide pop alongside the backcut"),
            M.Audit.RimCutter==C && RunRimCut(M,{M,W}) && M.Plans[W].Target==Pop.Destination);
        M.Audit.RimCutter=INDEX_NONE;
        Pop.Route=ERoute::Space;
        Pop.RouteTime=0;
        M.Audit.Set.Trip = M.Id;
        M.Audit.Set.Phase = 0;
        TestEqual(TEXT("A live set keeps its jobs"), Read(), INDEX_NONE);
        M.Audit.Set.Phase = -1;
        M.Audit.RimCutter = Read();
        Ball.CrossAge = .18f;
        M.T.DefaultTiming.BreakResolveS = 1.44f;
        TestTrue(TEXT("Time the run off a visible move without starting the screen"),
            RunRimCut(M, {M, C}) && P.Route == ERoute::Space && M.Plans[C].Target == P.P);
        TestTrue(TEXT("Keep the far corner out of the lane"),
            RunRimCut(M, {M, W}) && M.Plans[W].Target == M.A[W].P);
        Ball.CrossAge = .90f;
        // First Step gets the cutter there earlier, so he can wait a beat
        // longer for the passer to finish the dribble.
        if (Burst)
        {
            TestTrue(TEXT("A faster cutter waits for the same catch window"),
                RunRimCut(M, {M, C}) && P.Route == ERoute::Space && M.Plans[C].Target == P.P);
            Ball.CrossAge = 1.10f;
        }
        M.Decide(C, M, 1.f / M.T.Decision.Hz);
        TestTrue(TEXT("Break on the last dribble before the passer is free"),
            !Ball.Free() && P.Route == ERoute::Backdoor && M.Plans[C].Run && P.Cut > 0 &&
            Gap(M.Plans[C].Target, Rim) <= M.T.Partner.LaneClearM + .001);
        Guard.P = Rim - In * 3.;
        TestEqual(TEXT("A late tag cannot turn a live cut back into a screen"), Read(), C);
        P.Cut = P.RouteTime = 0;
        Guard.P = Original;
        TestEqual(TEXT("No immediate repeat when the run ends"), Read(), INDEX_NONE);
    }
    return passed;
}

CORE_TEST(FBackcutDeliveryTest, "T3.Policy.Three.BackcutDelivery")
bool FBackcutDeliveryTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    // The wing, rather than the usual roller, is running. The handler is
    // under pressure and the other two defenders can still take away the lob.
    const FName Lineup[] = {"ishani_menon", "mina_takahashi", "sina_taufa",
                            "ji_yeon_park", "amara_okafor", "luana_ferraz"};
    FMatch M;
    M.Start(-1, 119, Lineup, 180, true);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live = 8;
    M.Clock = 10;
    for (int I : M.Players())
    {
        M.A[I].Cancel();
        M.A[I].Fuel = M.T.MaxTurbo;
        M.A[I].Velocity = {};
        M.A[I].P = M.Rim(1) + V2(1, (I % 3 - 1) * 4.);
    }
    M.A[0].P = M.Rim(0) - V2(4.8, 3);
    M.A[0].DeadDribble = true;
    M.A[3].P = M.A[0].P + V2(.70, .35);
    M.A[3].Face = Unit(M.A[0].P - M.A[3].P);
    M.A[3].Fuel = M.Legs.TurboCost;
    M.BeginJump(3, M.A[3].Face, 1.f / 60, false);
    M.A[1].P = M.Rim(0) - V2(1, 6);
    M.A[2].P = M.Rim(0) - V2(4.2, 0);
    PlanTeam(M, M);
    M.Audit.Trio.Roller = 1;
    M.Audit.Trio.Wing = M.Audit.RimCutter = 2;
    const int Seed = M.DunkRolls.GetCurrentSeed();
    auto ThrowsLob = [&]() {
        M.Plans[0] = {};
        M.Live += 1;
        Attack(M, FPlanRead(M, 0));
        const auto &C = M.Plans[0].Edge;
        return C.Pass && C.Lob && C.PassTarget == 2;
    };
    TestFalse(TEXT("A call alone is not a moving target"), ThrowsLob());
    M.A[2].Velocity = V2(M.Speed(2, true), 0);
    TestTrue(TEXT("The handler sees the uncovered wing running"), ThrowsLob());
    const float Floor = M.T.Pass.OopMinForecast;
    M.T.Pass.OopMinForecast = 1.f;
    TestFalse(TEXT("The same run cannot bypass a higher forecast requirement"), ThrowsLob());
    M.T.Pass.OopMinForecast = Floor;
    M.A[2].Fuel = M.AlleyRules.TurboCost - 1;
    TestFalse(TEXT("A tired cutter cannot receive a dunk lob"), ThrowsLob());
    M.A[2].Fuel = M.T.MaxTurbo;
    M.A[5].P = V2(M.SolveAlleyOop(0, {}, 2).Catch);
    TestFalse(TEXT("A live help rotation cancels the lob"), ThrowsLob());
    TestEqual(TEXT("Reads do not spend a dunk roll"), M.DunkRolls.GetCurrentSeed(), Seed);
    return passed;
}

CORE_TEST(FSetEntryTest, "T3.Policy.Three.EarlyEntry")
bool FSetEntryTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Players[] = {"val_kovacs","mina_takahashi","dani_reyes",
                             "camille_laurent","amara_okafor","soraia_vance"};
    for (int Side : {0,1})
    for (int Entry : {0,1})
    {
        FMatch M;
        FName Lineup[6];
        for (int J=0; J<6; ++J) Lineup[J]=Players[(J+3*Side)%6];
        M.Start(-1,75,Lineup,300,true);
        M.ConfigureQuickMatch();
        const int Lead=M.First(Side), Wing=Lead+1, D=M.First(1-Side);
        M.Phase=EPlay::Loose;
        M.Gain(Lead);
        M.Live=88.45f;
        M.Clock=9.4f;
        M.Passer=-1;
        const auto In=Unit(M.Rim(Side));
        const auto Place=[&](int J,double X,double Y,int Mark) {
            auto &P=M.A[J];
            P.Cancel();
            P.P=P.Prev=In*X+Across(In)*Y;
            P.Velocity={};
            P.Face=M.TeamOf(J)==Side ? In : -In;
            P.Meter=0;
            P.Mark=Mark;
            P.Route=ERoute::Space;
            M.Plans[J]={};
        };
        // An available wing well beyond shooting range. Her marker is
        // protecting the rim and recovers while the pass is in the air.
        Place(Lead,2.52,1.01,D);
        Place(Wing,4.1,5.5,D+2);
        Place(Lead+2,4.4,-5.2,D+1);
        Place(D,3.4,.7,Lead);
        Place(D+1,5.7,-3.2,Lead+2);
        Place(D+2,9.51,.13,Wing);
        M.Ball=M.A[Lead].P;
        M.A[Lead].Caught=2;
        auto &S=M.Audit.Set;
        S={};
        S.Trip=M.Id;
        S.Index=Book::AwayIndex;
        S.Slots[Book::Lead]=Lead;
        S.Slots[Book::Wing]=Wing;
        S.Slots[Book::Post]=Lead+2;
        S.Phase=Entry;
        S.Since=M.Live-.08f;
        // Scissors needs the post. The same safe pass to the wing would
        // give up the cuts without putting a shooter in scoring range.
        {
            FMatch Other=M;
            auto &Call=Other.Audit.Set;
            Call.Index=Book::ScissorsIndex;
            const FPlanRead Read(Other,Lead);
            const auto Pass=Read.Delivery();
            TestTrue(TEXT("Wing is available for a safe exchange only"),
                Pass.Receiver==Wing && Pass.Open && Pass.ExchangeLane && !Pass.Unsafe &&
                !Pass.Mandatory && !Pass.Cut &&
                !Pass.OpenPoints && Pass.OpenEV<=0 && Pass.KickEV<=0);
            RunSet(Other,Read);
            TestTrue(TEXT("Keep the post entry instead of swinging away from it"),
                Call.Exit==FSetCall::None && Call.Phase==Entry && Call.EarlyReceiver<0 &&
                !Other.Plans[Lead].Edge.Pass);
        }
        TestTrue(TEXT("Throw immediately to the planned wing"),
            RunSet(M,FPlanRead(M,Lead)) && M.Plans[Lead].Edge.Pass && M.Plans[Lead].Edge.PassTarget==Wing);
        TestTrue(TEXT("Wait for the catch before starting the screen"),S.Phase==1 && !S.Screens);
        TestTrue(TEXT("A planned pass is not yet an accepted kick"),M.Audit.KickId!=M.Id);
        M.Act(Lead,M.Plans[Lead].Edge,1.f/60);
        for (int Tick=1; Tick<=60 && M.A[Lead].Throw.Left>0; ++Tick)
            M.Act(Lead,{},1.f/60);
        TestTrue(TEXT("The wing entry leaves the passer's hands"),
            M.Phase==EPlay::Pass && M.PassReceiver==Wing);
        UpdateSet(M,M);
        TestEqual(TEXT("Flight cannot count as a catch"),S.Phase,1);
        M.Live+=.4f;
        M.Phase=EPlay::Carry;
        M.Owner=Wing;
        M.Passer=Lead;
        M.Ball=M.A[Wing].P;
        M.A[Wing].Caught=.05f;
        Place(D+2,5.05,4.9,Wing);
        TestTrue(TEXT("Pass still has its normal kick tracking"),IsKickCatch(M,Wing));
        UpdateSet(M,M);
        TestEqual(TEXT("Recognize the actual receiver"),S.Phase,2);
        UpdateSet(M,M);
        TestTrue(TEXT("A routine catch keeps the next cut"),S.Phase==2 && S.Exit==FSetCall::None);
        M.Audit.Help.Id=M.Id;
        M.Audit.Help.Handler=Wing;
        M.Audit.Help.Screen=-1;
        M.Audit.Help.Vacated=Lead;
        M.Audit.Help.Until=M.Live+.3f;
        UpdateSet(M,M);
        TestTrue(TEXT("Leave the play when help abandons a teammate"),S.Exit==FSetCall::Advantage);
    }
    return true;
}

CORE_TEST(FSetPassingTest, "T3.Policy.Three.SetPassing")
bool FSetPassingTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using namespace HoopsAI::Book;
    for (int Team : {0,1})
    for (int Side : {-1,1})
    {
        FMatch M;
        M.Start(-1,1405083325,nullptr,300,true);
        M.ConfigureQuickMatch();
        const int H=M.First(Team), W=H+1, B=H+2, D=M.First(1-Team);
        M.Phase=EPlay::Loose;
        M.Gain(W);
        M.Live=84;
        M.Clock=10;
        M.Transition=-1;
        const V2 Hoop=M.Rim(Team), Out=-Unit(Hoop);
        const auto Place=[&](int I,int Mark,double Depth,double Width) {
            auto& P=M.A[I];
            P.Cancel();
            P.Mark=Mark;
            P.P=P.Prev=Hoop+Out*Depth+V2(0,Width*Side);
            P.Velocity={};
            P.Face=M.TeamOf(I)==Team ? -Out : Out;
            P.Route=ERoute::Space;
            M.Plans[I]={};
        };
        Place(H,D,8.2,0);
        Place(W,D+1,6.4,5.5);
        Place(B,D+2,4.6,-2.1);
        Place(D,H,5.8,-.6);
        Place(D+1,W,5.2,5.4);
        Place(D+2,B,3.4,-2.1);
        M.Ball=M.A[W].P;
        M.Passer=H;
        M.A[W].Caught=.18f;
        M.Data[H].Handle=84;
        auto& S=M.Audit.Set;
        S={};
        S.Trip=M.Id;
        S.Index=BackWingIndex;
        S.Phase=2;
        S.Since=M.Live;
        S.Slots[Lead]=H;
        S.Slots[Wing]=W;
        S.Slots[Post]=B;
        S.Mirror=Side;
        auto Throws=[&](int I,int J) {
            M.Plans[I]={};
            RunSet(M,FPlanRead(M,I));
            const auto& C=M.Plans[I].Edge;
            return C.Pass && C.PassTarget==J;
        };
        // A defender facing the ball can pressure the passer even when
        // there is no hand directly between the two teammates.
        TestTrue(TEXT("Quick matches use the shared screen read"),M.PlayThroughScreens);
        const auto Pressed=FPlanRead(M,W).DeliveryTo(H);
        TestTrue(TEXT("There is pressure on the release"),Pressed.ExchangeLane && Pressed.Read.Risk>0);
        TestFalse(TEXT("A pressured return gets no early release"),Throws(W,H));
        M.A[D+1].Face=-Out;
        const auto Lane=FPlanRead(M,W).DeliveryTo(H);
        TestTrue(TEXT("Clean return is inside the ordinary no-repeat interval"),
            Lane.ExchangeLane && !Lane.Unsafe && !Lane.Read.Risk && M.A[W].Caught<M.T.Pass.ReturnLockS);
        M.PlayThroughScreens=false;
        TestFalse(TEXT("Without the screen read the return lock applies"),Throws(W,H));
        TestTrue(TEXT("The control stays on the return beat"),S.Phase==2);
        M.PlayThroughScreens=true;
        TestTrue(TEXT("Return to the lead on the first safe read"),Throws(W,H));
        TestTrue(TEXT("A pass request is not a completed catch"),S.Phase==2 && !S.Screens);

        for (int Index : {BackLeadIndex,BackWingIndex})
        {
            // W has the ball after the relay. H is the off-ball cutter
            // regardless of which of them brought the ball up the floor.
            FMatch G=M;
            auto& Set=G.Audit.Set;
            Set.Index=Index;
            Set.Phase=Index==BackLeadIndex ? 2 : 3;
            if (Index==BackWingIndex) Swap(Set.Slots[Lead],Set.Slots[Wing]);
            Set.Since=G.Live-.35f;
            auto& Cutter=G.A[H];
            auto& Guard=G.A[D];
            Cutter.P=Cutter.Prev=Hoop+Out*9.5;
            Guard.P=Guard.Prev=Hoop+Out*5.;
            G.A[B].Route=ERoute::Approach;
            G.Plans[H]={};
            TestTrue(TEXT("A deep cutter closes the run-up while the post approaches"),
                RunSet(G,FPlanRead(G,H)) && G.Plans[H].Run &&
                Gap(G.Plans[H].Target,Hoop)<G.T.Shot.OrdinaryThreeMaxM &&
                Gap(G.Plans[H].Target,Guard.P)>G.T.Gap);
            const auto Waits=[&] {
                G.Plans[H]={};
                return RunSet(G,FPlanRead(G,H)) && G.Plans[H].Target==Cutter.P;
            };
            Guard.P=Cutter.P-Out;
            TestTrue(TEXT("Do not run into a tight defender"),Waits());
            Guard.P=Hoop+Out*5.;
            Cutter.P=Hoop+Out*(G.ThreeLine()+.25);
            TestTrue(TEXT("An available shooter stays outside"),Waits());

            // The offense took the opening before the back screen arrived.
            // The cut is over as soon as its intended user has the ball.
            G.Phase=EPlay::Pass;
            G.PassReceiver=H;
            UpdateSet(G,G);
            TestTrue(TEXT("Keep the real pass in flight"),Set.Phase>=0 && G.PassReceiver==H);
            G.Phase=EPlay::Carry;
            G.Owner=H;
            G.Ball=Cutter.P;
            G.Passer=W;
            UpdateSet(G,G);
            TestTrue(TEXT("An early catch frees the old setter and the new handler"),
                Set.Exit==FSetCall::Advance && Set.Phase<0 && !Set.Screens && G.A[B].Route==ERoute::Space);
        }
        Place(D,H,7.3,2.75);
        TestFalse(TEXT("Never force the return through a defender"),Throws(W,H));
        Place(D,H,5.8,-.6);
        M.A[H].Down=.5f;
        TestFalse(TEXT("A fallen receiver cannot take the return"),Throws(W,H));
        M.A[H].Down=0;
        S.Manual=true;
        TestFalse(TEXT("The automatic timing exception does not drive a manual set"),Throws(W,H));
        S.Manual=false;
        S.Phase=-1;
        S.Exit=FSetCall::Finish;
        TestFalse(TEXT("A finished play cannot unlock a return"),Throws(W,H));
        S.Exit=FSetCall::None;
        S.Index=WeaveIndex;
        S.Phase=1;
        S.Slots[Lead]=W;
        S.Slots[Wing]=H;
        TestFalse(TEXT("A handoff must still be within reach"),Throws(W,H));
        Place(H,D,7.2,4.2);
        TestTrue(TEXT("A close handoff can go before the usual wait"),Throws(W,H));

        // The guard can be an inside scorer playing the relay. Don't
        // cancel the entry because the play puts the wing beyond the arc.
        S.Index=BackLeadIndex;
        Place(H,D,8.2,0);
        auto& Big=M.Data[H];
        Big.HeightInches=Big.Hidden.CourtInches=82;
        Big.Handle=36;
        Big.Power=88;
        Big.Range=Big.Hidden.Long=Big.Hidden.BaseRange=25;
        Big.Hidden.Composure=Big.Hidden.Vision=99;
        M.Passer=-1;
        M.PlayThroughScreens=false;
        Throws(W,H);
        TestTrue(TEXT("The same inside player would ordinarily decline a perimeter feed"),
            S.Exit==FSetCall::Denied);
        S.Phase=1;
        S.Exit=FSetCall::None;
        M.PlayThroughScreens=true;
        TestTrue(TEXT("A perimeter relay keeps the inside player's back screen alive"),
            Throws(W,H) && S.Exit==FSetCall::None);

        S.Phase=0;
        TestTrue(TEXT("The planned entry can go while the third player gets in position"),
            Throws(W,H) && S.Phase==1 && !S.Screens && S.EarlyReceiver==H);
        S.EarlyReceiver=-1;

        // A short defender stays with the post. Only real help should
        // draw a slip, both at the screen and during the next read.
        S.Slots[Lead]=H;
        S.Slots[Wing]=W;
        S.Phase=2;
        auto& Pick=M.Audit.Picks[B];
        Pick.Trip=M.Id;
        Pick.Ball=W;
        Pick.User=H;
        Pick.Guard=D;
        Pick.At=Pick.Passed=M.Live;
        M.A[W].Caught=2;
        Place(H,D,4.5,0);
        Place(W,D+1,7.5,4.8);
        Place(B,D+2,3.7,-2.5);
        Place(D,H,3.5,0);
        Place(D+1,W,6.4,4.9);
        Place(D+2,B,3.2,-2.4);
        M.Ball=M.A[W].P;
        M.Data[B].Hidden.CourtInches=82;
        M.Data[D+2].Hidden.CourtInches=73;
        M.A[B].Route=ERoute::Set;
        UpdateSet(M,M);
        TestTrue(TEXT("Take the cutter through first contact even against a short defender"),
            S.Screens==1 && S.Phase==3 && S.AwayTarget==H && S.Break==FSetCall::Curl);
        UpdateSet(M,M);
        TestTrue(TEXT("Height alone cannot redirect the back cut"),
            S.Phase==3 && S.AwayTarget==H && S.Break==FSetCall::Curl);
        Place(D+2,B,4.1,-.7);
        UpdateSet(M,M);
        TestTrue(TEXT("A committed helper frees the screener"),
            S.Phase==3 && S.AwayTarget==B && S.Break==FSetCall::SlipInside);
    }
    return passed;
}

CORE_TEST(FQuickSetTest, "T3.Policy.Three.QuickSets")
bool FQuickSetTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using namespace HoopsAI::Book;
    for (int Team : {0,1})
    for (int Side : {-1,1})
    {
        FMatch M;
        M.Start(-1,75,nullptr,300,true);
        M.ConfigureQuickMatch();
        const int H=M.First(Team), W=H+1, B=H+2, D=M.First(1-Team);
        M.Phase=EPlay::Loose;
        M.Gain(H);
        M.Clock=11;
        M.Live=30;
        const V2 Hoop=M.Rim(Team), Out=-Unit(Hoop);
        const auto Place=[&](int I,int Mark,double Depth,double Width) {
            auto& P=M.A[I];
            P.Cancel();
            P.Mark=Mark;
            P.P=P.Prev=Hoop+Out*Depth+V2(0,Width*Side);
            P.Velocity={};
            P.Face=M.TeamOf(I)==Team ? -Out : Out;
            P.Route=ERoute::Space;
            M.Plans[I]={};
        };
        Place(H,D,5.5,4);
        Place(W,D+1,5,-4);
        Place(B,D+2,2,-2);
        Place(D,H,4.5,3.25);
        Place(D+1,W,4,-3.5);
        Place(D+2,B,1.2,-2);
        M.Ball=M.A[H].P;
        // A better finisher without a handle cannot take the scorer's place.
        for (int J : {H,W,B,D}) Recast(M, J, NAME_None);
        auto& A=M.Data[H];
        A.Finish=A.Range=84;
        A.Pace=A.Handle=90;
        M.Data[W].Range=M.Data[W].Finish=60;
        auto& Big=M.Data[B];
        Big.Finish=Big.Range=92;
        Big.HeightInches=82;
        Big.Handle=44;
        M.Data[D].Pace=38;
        M.Data[D].Steal=49;
        TestTrue(TEXT("Best eligible scorer can attack a slower mark"),
            PrimaryScorer(M,H) && IsolationEdge(M,H) && !PrimaryScorer(M,B));
        Big.Handle=80;
        TestTrue(TEXT("Prefer the better scorer if both have handles"), !PrimaryScorer(M,H) && PrimaryScorer(M,B));
        Big.Handle=44;
        Big.Range=38;
        auto& S=M.Audit.Set;
        S={};
        S.Trip=M.Id;
        S.Index=IsoIndex;
        S.Slots[Lead]=H;
        S.Slots[Wing]=W;
        S.Slots[Post]=B;
        S.Mirror=Side;
        S.Phase=0;
        S.Since=M.Live;
        for (int J : {H,W,B})
            TestTrue(TEXT("Commit the three clear-out targets"),RunSet(M,FPlanRead(M,J)));
        TestTrue(TEXT("Attack one wing with the big on the opposite block"),
            M.Plans[H].Target.Y*Side>3 && M.Plans[W].Target.Y*Side<-3 &&
            M.Plans[B].Target.Y*Side<0 && Gap(M.Plans[B].Target,Hoop)<3);
        TestTrue(TEXT("Both teammates have cleared the isolation"),ClearIsolation(M,S));
        const auto Before=M.A[W].P;
        M.A[W].P=(M.A[H].P+Hoop)*.5;
        TestTrue(TEXT("Do not launch into a cutter"),!ClearIsolation(M,S));
        M.A[W].P=Before;
        // A central ball-handler needs the entire middle. The traditional
        // weak-side block becomes the second corner on this alignment.
        M.A[H].P=Hoop+Out*(M.ThreeLine()+.25);
        S.Mirror=IsolationSide(M,H);
        TestTrue(TEXT("Top of arc has no preference for a side"),S.Mirror==0);
        for (int J : {H,W,B}) TestTrue(TEXT("Issue top clear-out"),RunSet(M,FPlanRead(M,J)));
        TestTrue(TEXT("Both corners and a straight lane from the arc"),
            FMath::Abs(M.Plans[H].Target.Y)<.01 && M.Plans[W].Target.Y>6. &&
            M.Plans[B].Target.Y<-6. && !ClearIsolation(M,S));
        M.A[W].P=Hoop+Out*5.+V2(0,3.5);
        M.A[B].P=Hoop+Out*5.+V2(0,-3.5);
        TestTrue(TEXT("Drive through a clear middle before the corners finish"),ClearIsolation(M,S));
        M.A[W].P=M.Plans[W].Target;
        M.A[B].P=M.Plans[B].Target;
        TestTrue(TEXT("Top clears when the two corners separate"),ClearIsolation(M,S));
        M.A[H].P=Hoop+Out*3.8+V2(0,3*Side);
        M.Passer=W;
        M.A[H].Caught=.25f;
        S.Mirror=IsolationSide(M,H);
        for (int J : {H,W,B}) TestTrue(TEXT("Issue catch clear-out"),RunSet(M,FPlanRead(M,J)));
        TestTrue(TEXT("Stay at a midrange catch with a clear weak side"),
            MidrangeCatch(M,H) && S.Mirror==Side && Gap(M.Plans[H].Target,M.A[H].P)<.01 &&
            M.Plans[W].Target.Y*Side<-3 && M.Plans[B].Target.Y*Side<0 && Gap(M.Plans[B].Target,Hoop)<3);
        // On a catch after an earlier action, clear the weak side without
        // replacing the logged play or disturbing another live screen.
        {
            FMatch Catch=M;
            Catch.A[H].P=Hoop+Out*4.5+V2(0,3.5*Side);
            Catch.A[D].P=Hoop+Out*3.5+V2(0,2.75*Side);
            Catch.A[W].P=Before;
            Catch.A[B].P=M.A[B].Prev;
            Catch.Ball=Catch.A[H].P;
            Catch.Transition=-1;
            auto& Call=Catch.Audit.Trio;
            Call.Id=Catch.Id;
            Call.Handler=H;
            Call.Roller=B;
            Call.Wing=W;
            Call.Side=-Side;
            auto& Prior=Catch.Audit.Set;
            Prior.Index=ScissorsIndex;
            Prior.Phase=-1;
            Prior.Exit=FSetCall::Advance;
            {
                FMatch Stretch=Catch;
                Stretch.Data[B].Range=91;
                Stretch.Data[B].Finish=55;
                Stretch.Data[W].Finish=88;
                Stretch.Data[W].Range=35;
                Stretch.Data[W].HeightInches=78;
                bool Reverse=false;
                TestTrue(TEXT("An inside finisher gets the block ahead of a taller shooter"),
                    QuickChoice(Stretch,Stretch,Prior,Reverse)==IsoIndex && Reverse);
                TestTrue(TEXT("After a completed play, use the same weak-side roles"),
                    RunSet(Stretch,FPlanRead(Stretch,B)) && RunSet(Stretch,FPlanRead(Stretch,W)) &&
                    Stretch.Plans[B].Target.Y*Side<-3. && Gap(Stretch.Plans[W].Target,Hoop)<3.);
            }
            for (int J : {W,B})
                TestTrue(TEXT("Clear a mismatch catch after the previous set"),RunSet(Catch,FPlanRead(Catch,J)));
            TestTrue(TEXT("One weak side and no second play"),
                Catch.Plans[W].Target.Y*Side<-3 && Catch.Plans[B].Target.Y*Side<0 &&
                Prior.Index==ScissorsIndex && Prior.Phase<0 && Prior.Exit==FSetCall::Advance);
            // Help and a changing gap can create a pass. Do not run back at
            // the scorer on the next read while that same defender is assigned.
            {
                FMatch Help=Catch;
                Help.A[H].Caught=.55f;
                Help.A[D].P=Hoop+Out*1.7+V2(0,1.1*Side);
                TestTrue(TEXT("A retreating defender would prevent a fresh isolation"),!IsolationEdge(Help,H));
                for (int J : {W,B})
                    TestTrue(TEXT("Keep clearing while help comes"),
                        RunSet(Help,FPlanRead(Help,J)) && Help.Plans[J].Target.Y*Side<0);
                Help.A[H].Caught=Sets[IsoIndex].Beats[0].LimitS+.01f;
                TestTrue(TEXT("End catch spacing on time"),!RunSet(Help,FPlanRead(Help,W)));
                Help=Catch;
                Help.A[H].Mark=D+1;
                TestTrue(TEXT("Respect a new defender"),!RunSet(Help,FPlanRead(Help,W)));
                Help=Catch;
                Help.Clock=3.f;
                TestTrue(TEXT("Do not hold the late offense"),!RunSet(Help,FPlanRead(Help,B)));
            }
            for (auto Route : {ERoute::Approach,ERoute::Set})
            {
                Catch.A[B].Route=Route;
                TestTrue(TEXT("Keep an automatic screen on the way or planted"),
                    !RunSet(Catch,FPlanRead(Catch,B)) && !RunSet(Catch,FPlanRead(Catch,W)) && Catch.A[B].Route==Route);
            }
            Catch.A[B].Route=ERoute::Space;
            Catch.Data[D]=Catch.Data[H];
            TestTrue(TEXT("An even matchup gets no clear-out"),!RunSet(Catch,FPlanRead(Catch,W)));
        }
        M.A[H].P=M.A[H].Prev;
        M.A[W].P=M.A[W].Prev;
        M.A[B].P=M.A[B].Prev;
        M.Passer=-1;
        // The same shooter should stay wide on either side of a height band.
        Big.Range=91;
        Big.Finish=55;
        for (int Inches : {79,80})
        {
            Big.HeightInches=Inches;
            TestTrue(TEXT("Stretch player clears the block"),
                RunSet(M,FPlanRead(M,B)) && M.Plans[B].Target.Y*Side<-6.);
        }
        Big.HeightInches=72;
        TestTrue(TEXT("Two wings leave the paint empty"),
            Gap(WeakSpot(M,S.Mirror,S.Slots[Post],Post),Hoop)>5 && WeakSpot(M,S.Mirror,S.Slots[Post],Post).Y*Side<0);
        M.A[H].CrossAge=.1f;
        TestTrue(TEXT("A live move does not itself erase the mismatch"),IsolationEdge(M,H,false));
        M.A[H].CrossAge=0;
        M.A[D].P=Hoop+Out*2.6;
        M.A[D+1].P=M.A[H].P-Out;
        TestTrue(TEXT("Help replacing the mark ends the isolation"),!IsolationEdge(M,H,false));
        M.A[D+1].P=M.A[D+1].Prev;
        M.A[D].P=M.A[D].Prev;
        M.Data[D]=A;
        M.Data[D].Steal=50;
        TestTrue(TEXT("Ball security alone is not a mismatch"),!IsolationEdge(M,H));
        // The natural wing now sets the pick. The passer must price the
        // actual roller, even when the original big is still on the court.
        auto& Call=M.Audit.Trio;
        Call.Id=M.Id;
        Call.Handler=H;
        Call.Roller=B;
        Call.Wing=W;
        S.Index=PickRollIndex;
        Swap(S.Slots[Wing],S.Slots[Post]);
        MatchScreenRoles(M,S);
        TestTrue(TEXT("Lob read uses the selected roller"),Call.Roller==W && Call.Wing==B);
        TestTrue(TEXT("Roll targets the lane"),Gap(ScreenExit(M,S),Hoop)<2);
        S.Index=PickPopIndex;
        TestTrue(TEXT("Pop leaves the lane"),Gap(ScreenExit(M,S),Hoop)>4.5);
        // Exercise the actual decision path. The handler has just cleared the
        // hip. A navigation read is not contact, even for a shooting setter.
        for (int CallIndex : {int(PickRollIndex),int(PickPopIndex),-1})
        for (auto Result : {EScreenResult::Under,EScreenResult::Over,EScreenResult::Caught,EScreenResult::LaidOut})
        {
            FMatch G=M;
            auto& Play=G.Audit.Set;
            Play.Index=CallIndex;
            Play.Phase=CallIndex<0 ? -1 : 0;
            G.Data[W].Range=91;
            G.Data[W].Finish=55;
            // The plant belongs to the current touch, not a stale route
            // from the previous ball handler.
            G.Plans[W].Id=G.Id;
            G.Plans[W].Owner=H;
            G.Plans[W].Phase=G.Phase;
            G.Plans[W].Selected=G.Selected;
            auto& Plant=G.A[W];
            Plant.P=Hoop+Out*6.9;
            Plant.Route=ERoute::Set;
            Plant.RouteTime=.5f;
            Plant.Stationary=1;
            G.A[H].P=Hoop+Out*6.8+V2(0,Side*.69);
            G.A[D].P=Hoop+Out*7.1-V2(0,Side*.7);
            G.Ball=G.A[H].P;
            auto& Pick=G.Audit.Picks[W];
            Pick.Trip=G.Id;
            Pick.Ball=Pick.User=H;
            Pick.Guard=D;
            Pick.At=G.Live-.5f;
            Pick.Axis=-Out;
            Pick.Side=V2(0,Side);
            Pick.Passed=G.Live-1.f/60;
            Pick.Result=int(Result);
            if (CallIndex>=0 && Result==EScreenResult::Under)
            {
                // The team reads before the setter. An under at the last
                // step should keep the plant through the chase, then free
                // the setter even if the screen tracker has just reported.
                FMatch T=G;
                auto& Set=T.Audit.Set;
                auto& F=T.Audit.Picks[W];
                const auto LastStep=[&] {
                    T=G;
                    Set.Since=T.Live-2;
                    Set.Mirror=Side;
                    Set.Planted=F.At=T.Live-ScreenUse::MaxHoldS-1.f/60;
                };
                LastStep();
                UpdateSet(T,T);
                TestTrue(TEXT("The last chase step still needs a planted pick"),
                    Set.Phase==0 && T.A[W].Route==ERoute::Set && F.ReleaseAt<0);
                T.Live+=14.f/60;
                const auto Exit=CallIndex==PickRollIndex ? ERoute::Roll : ERoute::Pop;
                const auto Destination=ScreenExit(T,Set);
                F.Reported=true;
                UpdateSet(T,T);
                TestTrue(TEXT("Finish the earned route at expiry without scripting a return pass"),
                    Set.Phase==1 && F.ReleaseAt==T.Live && T.A[W].Route==Exit &&
                    T.Plans[W].Target==Destination && !T.Plans[H].Edge.Pass);
                const auto Released=F.ReleaseAt;
                T.Live+=1.f/60;
                UpdateSet(T,T);
                TestTrue(TEXT("Do not restart a released screen on the next read"),
                    F.ReleaseAt==Released && T.A[W].Route==Exit);

                LastStep();
                F.Result=-1;
                F.Passed=-1;
                F.Reported=true;
                UpdateSet(T,T);
                TestTrue(TEXT("An unused pick still expires without a free cut"),
                    Set.Exit==FSetCall::Denied && Set.Phase<0 && F.ReleaseAt<0);

                LastStep();
                F.Passed=-1;
                F.Result=-1;
                F.Switched=F.Reported=true;
                UpdateSet(T,T);
                TestTrue(TEXT("A switch earns the named exit without a collision"),
                    Set.Phase==1 && T.A[W].Route==Exit && F.ReleaseAt==T.Live);

                LastStep();
                F.Rejected=true;
                UpdateSet(T,T);
                TestTrue(TEXT("A rejected pick does not restart as a roll or pop"),
                    Set.Exit==FSetCall::Denied && F.ReleaseAt<0);

                // Help can still name a player after the defense rotates
                // back. Compare the same pass with and without that guard.
                for (bool Covered : {true,false})
                {
                    LastStep();
                    F.Passed=T.Live-.25f;
                    T.A[B].P=Hoop+Out*2.+V2(0,Side*2.7);
                    T.A[D+1].P=T.A[W].P-Out*.65-V2(0,Side*1.1);
                    T.A[D+2].P=Covered ? T.A[B].P-Out*.6 : Hoop+Out*2.-V2(0,Side*4.);
                    auto& Help=T.Audit.Help;
                    Help.Id=T.Id;
                    Help.Handler=H;
                    Help.Screen=-1;
                    Help.Vacated=B;
                    Help.Until=T.Live+.5f;
                    const FPlanRead Read(T,H);
                    const int Outlet=ScoringOutlet(Read,Read.Delivery(),B);
                    TestTrue(TEXT("Only the uncovered two is an immediate scoring outlet"),
                        Advantage(T,H).Receiver==B && Outlet==(Covered ? -1 : B));
                    UpdateSet(T,T);
                    TestTrue(TEXT("A real opening beats the play and a covered outlet preserves it"),
                        Covered ? Set.Phase==1 && T.A[W].Route==Exit :
                        Set.Exit==FSetCall::Advantage && Set.Phase<0 && F.ReleaseAt<0);
                }
            }
            if (Result==EScreenResult::Over || Result==EScreenResult::Under)
            {
                G.Decide(W,G,1.f/60);
                TestTrue(TEXT("Hold the plant through the defender's chase"),
                    Plant.Route==ERoute::Set && Pick.ReleaseAt<0 && G.Plans[W].Target==Plant.P);
                G.Live+=14.f/60;
            }
            G.Decide(W,G,1.f/60);
            const bool Roll=CallIndex==PickRollIndex;
            TestTrue(TEXT("Respect the roll or pop call and let a freelance shooter pop"),
                Plant.Route==(Roll ? ERoute::Roll : ERoute::Pop) && Pick.ReleaseAt==G.Live &&
                G.Plans[W].Target==Plant.Destination &&
                (Roll ? Gap(Plant.Destination,Hoop)<2 : Gap(Plant.Destination,Hoop)>4.5));
        }
        M.Clock=M.T.Shot.BestLookByS+M.T.Partner.SwingS;
        M.Phase=EPlay::Pass;
        M.PassReceiver=W;
        UpdateSet(M,M);
        TestTrue(TEXT("Late clock frees the offense without redirecting a live pass"),
            S.Phase<0 && S.Exit==FSetCall::ShortClock && M.PassReceiver==W && M.Phase==EPlay::Pass);
    }
    return true;
}
