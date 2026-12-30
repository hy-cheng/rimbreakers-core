#include "AIAdvantage.h"
#include "Scouting.h"
#include "TrioPlay.h"
#include "fixture.h"

namespace
{
// Rounded from the runout in 1590278501, frames 756 and 767. Reflect the
// ball side and the attacking basket independently, keeping the matchups.
struct FDriveCourt
{
    FMatch M;
    int H, Point, Help;
    double End, Wing;

    V2 At(double X, double Y) const { return {End * X, Wing * Y}; }

    void Place(int I, int Mark, V2 Position, V2 Velocity, V2 Face)
    {
        auto &P = M.A[I];
        P.Cancel();
        P.Mark = Mark;
        P.P = Position;
        P.Prev = Position - Velocity / 60.;
        P.Velocity = Velocity;
        P.Face = HoopsAI::Unit(Face);
    }

    FDriveCourt(int Side, double Sign, FName Outlet = "mina_takahashi") : End(Side ? -1. : 1.), Wing(Sign)
    {
        const FName Players[] = {"val_kovacs", Outlet, "dani_reyes",
                                 "camille_laurent", "amara_okafor", "soraia_vance"};
        FName Lineup[6];
        for (int K = 0; K < 6; ++K) Lineup[K] = Players[(K + 3 * Side) % 6];
        M.Start(-1, 1590278501, Lineup, 180, true);
        M.ConfigureQuickMatch();
        M.FirstStepEnabled = true;
        H = M.First(Side);
        Point = M.First(1 - Side) + 1;
        Help = Point + 1;
        M.Gain(H);
        M.Live = 10;
        M.Clock = M.T.Possession - 2;
        M.Transition = -1;
        M.Dribbling = true;
        auto &Call = M.Audit.Trio;
        Call.Id = M.Id;
        Call.Handler = H;
        Call.Wing = H + 1;
        Call.Roller = H + 2;
        Call.Started = M.Live - 2;
        Place(H, Point, At(4.44, -3.22), At(1.07, -1.37), At(.88, .47));
        Place(Point, H, At(5.26, -1.20), At(1.23, -1.53), At(-.31, -.95));
        Place(Help, H + 1, At(7.48, -.49), At(.24, -1.49), At(-.71, -.70));
        Place(H + 1, Help, At(3.96, -2.39), {}, At(1, 0));
        Place(H + 2, Point - 1, At(9.4, 7.25), {}, At(0, -1));
        Place(Point - 1, H + 2, At(7.2, 5.36), {}, At(-1, 0));
        M.A[H].Caught = 2;
        M.A[H].Fuel = M.A[H].TurboLimit = 120;
        M.A[Help].Fuel = 45;
        M.Ball = M.A[H].P;
    }

    void Approach()
    {
        Place(H, Point, At(4.16, -2.87), At(2.6, -3.5), At(1, 0));
        Place(Point, H, At(5.06, -.95), At(0, -.5), At(-.31, -.95));
        Place(Help, H + 1, At(7.44, -.25), {}, At(-.71, -.70));
        Place(H + 1, Help, At(3.65, -1.95), {}, At(1, 0));
        M.A[H].Caught = 2;
        M.Ball = M.A[H].P;
    }
};
} // namespace

CORE_TEST(FShoulderRunTest, "T3.Policy.Advantage.ShoulderRun")
bool FShoulderRunTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    enum ERead { Race, Approach, Cutoff, Help, Empty, Reserve, Reversing, Matched, Corner,
                 Pickup, Handle, Inside, Reluctant, Narrow, Cautious, Developing, Wide };
    for (int Side : {0, 1}) for (double Wing : {-1., 1.})
    for (auto Case : {Race, Approach, Cutoff, Help, Empty, Reserve, Reversing, Matched, Corner,
                      Pickup, Handle, Inside, Reluctant, Narrow, Cautious, Developing, Wide})
    {
        FDriveCourt C(Side, Wing);
        auto &M = C.M;
        auto &H = M.A[C.H];
        auto &Q = M.A[C.Point];
        auto &N = M.Plans[C.H];
        if (Case == Approach) C.Approach();
        if (Case == Matched) M.Data[C.Point].Pace = M.Data[C.H].Pace;
        else M.Spend(C.Point, Q.Fuel);
        if (Case == Empty) M.Spend(C.H, H.Fuel);
        if (Case == Reserve) H.Fuel = M.T.DunkCost + 1;
        if (Case == Reversing) H.Velocity = -H.Velocity;
        if (Case == Cutoff) Q.Velocity = Unit(C.At(1, -2)) * M.Speed(C.Point);
        if (Case == Pickup) H.DeadDribble = true;
        auto &Runner = M.Data[C.H];
        // Moving the guard 45 cm closer to the outside lane leaves a
        // small lead. Keep the same finish rating and vary one trait.
        if (Case == Narrow || Case == Cautious || Case == Developing)
            C.Place(C.Point, C.H, Q.P + C.At(0, -.45), Q.Velocity, Q.Face);
        if (Case == Cautious) Runner.Style.Drive = .65f;
        if (Case == Developing || Case == Wide) Runner.Handle = int(M.T.Drive.MoveMinHandle);
        if (Case == Handle) Runner.Handle = int(M.T.Drive.MoveMinHandle) - 1;
        if (Case == Inside)
        {
            Runner.Hidden.BaseFinish = Runner.Finish;
            Runner.Hidden.Close = 35;
        }
        if (Case == Reluctant)
        {
            Runner.Style.Drive = .65f;
            Runner.Style.Inside = .8f;
        }
        if (Case == Help)
        {
            C.Place(C.Help, C.H + 1, C.At(6.7, -3.5), {}, C.At(-1, 0));
            M.A[C.Help].Plant = M.T.PlantTime;
        }
        if (Case == Corner)
        {
            C.Place(C.H, C.Point, C.At(10.9, -7.05), C.At(0, 4), C.At(0, 1));
            C.Place(C.Point, C.H, C.At(10.1, -6.2), {}, C.At(1, -1));
            C.Place(C.Help, C.H + 1, C.At(11.5, -6.05), {}, C.At(-1, -1));
        }
        M.Ball = H.P;
        int K = 0;
        for (int J : M.RivalOrder(C.H)) N.Seen[K++] = M.A[J];
        const FPlanRead R(M, C.H);
        const bool Open = Case == Race || Case == Approach || Case == Narrow || Case == Wide;
        auto Trial = N;
        TestEqual(FString::Printf("Outside race %d side %d wing %.0f", int(Case), Side, Wing),
                  RunShoulder(M, R, Trial), Open);
        if (Case == Handle || Case == Inside || Case == Reluctant)
        {
            for (int J : M.RivalOrder(C.H))
                C.Place(J, M.A[J].Mark, C.At(-5, J - C.Point), {}, C.At(1, 0));
            H.Velocity = Unit(R.Hoop - H.P) * M.Speed(C.H, true);
            TestTrue("Still attack an uncontested breakaway", AttackBreakaway(M, R) &&
                     !N.Edge.Pass && (N.Edge.Shoot || N.Run));
        }
        if (!Open) continue;
        TestFalse("No prior earned step or breakaway", Advantage(M, C.H).Beaten || M.Breakaway(C.H));
        Attack(M, R);
        const V2 In = R.Hoop - H.P;
        TestTrue("Accelerate away from the occupied hip before the defender is beaten",
                 N.Run && N.Urgent && N.DriveMark == C.Point && !N.Edge.Pass && !N.Edge.Shoot &&
                 N.Edge.Flick.IsNearlyZero() && Gap(N.Target, R.Hoop) < In.Size() - M.T.Decision.ArrivalM &&
                 ((N.Target - H.P) ^ In) * ((Q.P - H.P) ^ In) < 0);

        // The scored lane can pass a close hip, never through it. A
        // rotating teammate of the defender keeps the ordinary buffer.
        const V2 Dir = Unit(N.Target - H.P);
        const V2 Edge = H.P + Dir + Across(Dir) * (M.T.Gap + M.T.Drive.HipRoomM * .5);
        const double Pace = M.Speed(C.H, true);
        for (int L = 0; L < 3; ++L) N.Seen[L] = {};
        for (int J : {C.Point, C.Help})
        {
            K = 0;
            for (int L : M.RivalOrder(C.H))
                N.Seen[K++].P = L == J ? Edge : H.P - Dir;
            TestEqual("The room belongs only to the chosen defender",
                      DriveApproachSpeed(M, N, H.P, Dir, Pace) == Pace, J == C.Point);
        }
        for (auto &Seen : N.Seen) Seen.P = H.P + Dir;
        TestTrue("Brake for a real body", DriveApproachSpeed(M, N, H.P, Dir, Pace) < Pace);
    }
    return passed;
}

CORE_TEST(FTransitionCutoffTest, "T3.Policy.Transition.Diagonal")
bool FTransitionCutoffTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    enum ERead { Diagonal, SetPoint, Still, Away, Empty, Pickup };
    for (int Side : {0, 1}) for (double Wing : {-1., 1.})
    for (auto Case : {Diagonal, SetPoint, Still, Away, Empty, Pickup})
    {
        FDriveCourt C(Side, Wing);
        C.Approach();
        auto &M = C.M;
        auto &H = M.A[C.H];
        auto &Call = M.Audit.Trio;
        Call.Retreating = true;
        Call.Stopper = C.Point;
        Call.Protector = C.Help;
        Call.Shooter = C.H + 2;
        const auto R = FPlanRead(M, C.Help);
        if (Case == SetPoint) M.A[C.Point].P = H.P + Unit(R.Hoop - H.P) * 1.5;
        if (Case == Still) H.Velocity = {};
        if (Case == Away) H.Velocity = -H.Velocity;
        if (Case == Pickup) H.DeadDribble = true;
        if (Case == Empty) M.Spend(C.Help, M.A[C.Help].Fuel);
        const V2 Stage = RetreatSpot(M, Call, C.Help);
        const float Fuel = M.A[C.Help].Fuel;
        Guard(M, R, 1.f / 60);
        const auto &N = M.Plans[C.Help];
        if (Case == Diagonal || Case == Empty)
        {
            TestTrue("Rotate ball-side before the driver enters the finishing radius",
                     Gap(H.P, R.Hoop) > M.DunkLimits.RimAttackM && N.Target.Y * Wing < Stage.Y * Wing - .5 &&
                     Gap(N.Target, R.Hoop) < M.DunkLimits.RimAttackM);
            TestEqual("No free fuel for the rotating defender", M.A[C.Help].Fuel, Fuel);
            if (Case == Empty) TestFalse("A tired helper must still pay for Turbo", M.Steer(C.Help, 1.f/60).Turbo);
        }
        else
            TestTrue("Keep existing transition coverage without a live threat", Gap(N.Target, Stage) < .001);
    }
    return passed;
}

CORE_TEST(FDriveReadTest, "T3.Policy.Advantage.SecondRead")
bool FDriveReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    enum ERead { Rotate, Stay, Pocket, Covered };
    for (int Side : {0, 1}) for (double Wing : {-1., 1.})
    for (auto Case : {Rotate, Stay, Pocket, Covered})
    {
        const bool Big = Case == Pocket || Case == Covered;
        FDriveCourt C(Side, Wing, Big ? "amara_okafor" : "kira");
        auto &M = C.M;
        const int To = C.H + 1, Other = C.H + 2;
        const auto Hoop = M.Rim(Side), At = Hoop - C.At(6, 0);
        const auto Help = Hoop + C.At(-2.3, Big ? 1 : 1.75);
        // The same help step frees the arc but closes the pocket pass.
        const bool Closing = Case == Rotate || Case == Covered;
        M.T.Pass.OopAppetite = 0;
        for (int I : M.Players()) { M.A[I].Meter = 0; M.A[I].Fuel = 78; }
        C.Place(C.H, C.Point, At, C.At(4, 0), C.At(1, 0));
        C.Place(C.Point, C.H, At - C.At(2.45, 0), C.At(.5, 0), C.At(1, 0));
        C.Place(C.Help, To, Help, Closing ? C.At(0, -3.5) : V2{}, At - Help);
        const auto Catch = Hoop + (Big ? C.At(-.45, -1.65) : C.At(-4.6, 5.7));
        C.Place(To, C.Help, Catch, {}, C.At(-1, 0));
        C.Place(Other, C.Point - 1, At - C.At(0, 6), {}, C.At(1, 0));
        C.Place(C.Point - 1, Other, At - C.At(0, 5.2), {}, C.At(0, -1));
        M.Ball = At;
        M.A[C.H].Caught = 2;
        auto &N = M.Plans[C.H];
        N.RimRunUntil = M.Live + .3f;
        int K = 0;
        for (int J : M.RivalOrder(C.H)) N.Seen[K++] = M.A[J];
        const FPlanRead R(M, C.H);
        TestTrue("Read the second defender after a speed win", PlayAdvantage(M, R, Advantage(M, C.H)));
        const bool Pass = Case == Rotate || Case == Pocket;
        TestTrue(FString::Printf("Drive outlet %d side %d wing %.0f", int(Case), Side, Wing),
                 Pass ? N.Edge.Pass && N.Edge.PassTarget == To : !N.Edge.Pass && N.Run);
    }

    // Live 276601974, read at 14353. Two chasers remain in pressure
    // range and the third defender has left a safe reset on the wing.
    for (int Side : {0, 1}) for (double Wing : {-1., 1.})
    {
        FDriveCourt C(Side, Wing, "amara_okafor");
        auto &M = C.M;
        const int H = C.H, To = H + 1, Trail = C.Point - 1;
        const V2 At = C.At(6.21, -.40), In = Unit(M.Rim(Side) - At);
        C.Place(H, C.Point, At, In * 4.92, In);
        C.Place(To, C.Help, C.At(6.74, -5.71), C.At(-4.42, -.18), -In);
        C.Place(H + 2, Trail, C.At(3.33, .12), C.At(.61, 3.34), In);
        C.Place(C.Point, H, C.At(4.88, -.84), C.At(4.48, 1.81), In);
        C.Place(Trail, H + 2, C.At(5.08, -.38), C.At(4.06, -.09), In);
        C.Place(C.Help, To, C.At(8.84, -4.19), C.At(-.92, 1.66), -In);
        M.Ball = At;
        M.Clock = 7.8f;
        M.A[H].Caught = .96f;
        M.Data[To].Range = 40;
        M.Data[C.Point].Hidden.CourtInches = 79;
        M.Data[C.Point].Block = 58;
        M.Data[C.Point].Hidden.RimHelp = 62;
        M.Data[Trail].Hidden.CourtInches = 74;
        M.Data[Trail].Block = 54;
        M.Data[Trail].Hidden.RimHelp = 51;
        auto &Help = M.Audit.Help;
        Help.Id = M.Id;
        Help.Handler = H;
        Help.Point = C.Point;
        Help.Helper = C.Help;
        Help.Vacated = To;
        Help.Until = M.Live + 1;
        auto Check = [&](int Inches, int Close, int Contact, bool Pass)
        {
            FMatch Play = M;
            auto &D = Play.Data[H];
            D.Hidden.CourtInches = Inches;
            D.Hidden.BaseFinish = D.Finish;
            D.Hidden.Close = Close;
            D.Hidden.Contact = Contact;
            const FPlanRead R(Play, H);
            const auto Feed = R.DeliveryTo(To);
            TestTrue("The bailout is safe but creates no shot", Feed.ExchangeLane && !Feed.Unsafe &&
                     !Feed.OpenPoints && !Feed.KickEV && Advantage(Play, H).Receiver == To);
            Play.Decide(H, Play, 1.f / Play.T.Decision.Hz);
            const auto &N = Play.Plans[H];
            TestTrue(FString::Printf("Chase read at %d inches, close %d, contact %d, block %d, pass %d",
                     Inches, Close, Contact, Play.Data[Trail].Block, int(Pass)),
                     Pass ? N.Edge.Pass && N.Edge.PassTarget == To :
                            !N.Edge.Pass && N.Run && N.Target == R.Hoop);
        };
        Check(74, 55, 72, false);
        Check(71, 42, 30, true);
        Check(71, 91, 30, false);
        Check(71, 42, 88, false);
        Check(81, 42, 30, false);
        // The same tall defender is a bigger threat with blocking skill.
        M.Data[Trail].Hidden.CourtInches = 79;
        M.Data[Trail].Block = M.Data[Trail].Hidden.RimHelp = 30;
        Check(81, 42, 30, false);
        M.Data[Trail].Block = M.Data[Trail].Hidden.RimHelp = 90;
        Check(81, 42, 30, true);
        const auto Pursuit = M.A[Trail].Velocity;
        M.A[Trail].Velocity = {};
        Check(71, 42, 30, false);
        M.A[Trail].Velocity = Pursuit;
        const FPlanRead R(M, H);
        TestTrue("Keep the pressure on shot reads while declining a reset",
                 !ClearRimRun(R) && CanDeclineReset(R));
        M.A[H].Velocity = {};
        TestFalse("Stationary handlers still feel the double", CanDeclineReset(R));
        M.A[H].Velocity = In * 4.92;
        M.A[Trail].Velocity = In * 7.;
        TestFalse("A pursuer can regain the hip before the next read", CanDeclineReset(R));
        C.Place(Trail, H + 2, At + Across(In), In * 4., In);
        TestFalse("An alongside defender still applies pressure", CanDeclineReset(R));
        C.Place(Trail, H + 2, At + In, {}, -In);
        TestFalse("A real double shuts the lane", CanDeclineReset(R));
    }
    return passed;
}

CORE_TEST(FKickRollbackTest, "T3.Policy.Advantage.KickRollback")
bool FKickRollbackTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    enum EChange { Keep, Veto, Redirect, CutOff, Escape, Retreat };
    struct FPassRule final : FMatchPlugin
    {
        EChange Change{};
        int Proposed = -1;
        void Plan(const FMatch &View, int I, FIntent &N) override
        {
            if (I != View.Owner || !N.Edge.Pass || Proposed >= 0) return;
            Proposed = N.Edge.PassTarget;
            if (Change == Veto) N.Edge.Pass = false;
            if (Change == Redirect || Change == CutOff)
            {
                N.Edge.PassTarget = I + 2;
                N.Edge.Move = Unit(View.A[I + 2].P - View.A[I].P);
            }
        }
    };

    for (int Side : {0, 1}) for (double Wing : {-1., 1.})
    for (auto Case : {Keep, Veto, Redirect, CutOff, Escape, Retreat})
    {
        // The helper leaves Kira for the drive. Redirect to a short outlet
        // or to the same side behind a defender who will cut off the pass.
        FDriveCourt C(Side, Wing, "kira");
        auto &M = C.M;
        const int H = C.H, To = H + 1, Other = H + 2;
        const auto Hoop = M.Rim(Side), At = Hoop - C.At(6, 0), Help = Hoop + C.At(-2.3, 1.75);
        M.T.Pass.OopAppetite = 0;
        for (int I : M.Players()) { M.A[I].Meter = 0; M.A[I].Fuel = 78; }
        C.Place(H, C.Point, At, C.At(4, 0), C.At(1, 0));
        C.Place(C.Point, H, At - C.At(2.45, 0), C.At(.5, 0), C.At(1, 0));
        C.Place(C.Help, To, Help, C.At(0, -3.5), At - Help);
        C.Place(To, C.Help, Hoop + C.At(-4.6, 5.7), {}, C.At(-1, 0));
        C.Place(Other, C.Point - 1, At - C.At(0, Case == CutOff ? 6 : 3.1), {}, C.At(1, 0));
        C.Place(C.Point - 1, Other, At - C.At(0, Case == CutOff ? 5.2 : 4.6), {}, C.At(0, -1));
        M.Ball = At;
        M.A[H].Caught = 2;
        auto &N = M.Plans[H];
        N.Id = M.Id;
        N.Owner = H;
        N.Phase = M.Phase;
        N.Selected = M.Selected;
        N.RimRunUntil = M.Live + 1;
        int K = 0;
        for (int J : M.RivalOrder(H)) N.Seen[K++] = M.A[J];
        auto &Rule = static_cast<FPassRule &>(M.Attach(std::make_unique<FPassRule>(), 1 << H));
        Rule.Change = Case;

        // Prime the decision delay. A recovered tip or an active retreat
        // can take the stick after the pass survives planning.
        constexpr float Dt = 1.f / 60;
        for (int Tick = 1; Tick < 10; ++Tick) M.Step(Dt, {});
        if (Case == Escape)
        {
            M.TipEscapeUntil = M.Live + .46f;
            M.TipEscapeTarget = M.A[H].P - C.At(0, 2);
            M.PassReceiver = To;
        }
        if (Case == Retreat)
        {
            M.Passer = Other;
            M.ThreatState.Move = TripleThreat::EMove::Retreat;
            M.ThreatState.Mark = C.Point;
        }
        M.Step(Dt, {});
        const auto Label = FString::Printf("kick side=%d wing=%.0f case=%d ", Side, Wing, int(Case));
        const bool Throw = Case == Keep || Case == Redirect;
        TestTrue(Label + "original outlet proposed", Rule.Proposed == To);
        TestTrue(Label + "actual throw starts", (M.A[H].Throw.Left > 0) == Throw);
        TestTrue(Label + "only the accepted kick survives", (M.Audit.KickId == M.Id) == (Case == Keep));
        if (!Throw) continue;
        const int Receiver = Case == Keep ? To : Other;
        for (int Tick = 11; Tick <= 60 && M.Owner == H; ++Tick) M.Step(Dt, {});
        TestTrue(Label + "pass arrives", M.Phase == EPlay::Carry && M.Owner == Receiver && M.Passer == H);
        TestTrue(Label + "only the original catch continues the drive", IsKickCatch(M, Receiver) == (Case == Keep));
    }
    return passed;
}

CORE_TEST(FDriveResetTest, "T3.Policy.Advantage.DriveReset")
bool FDriveResetTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side:{0,1}) for (double Wing:{-1.,1.})
    {
        // Two chasers, a late helper and a reset on the opposite wing.
        // Rounded from Live 145026 at 3822, reflected across both axes.
        FDriveCourt C(Side,Wing,"mina_takahashi");
        auto &M=C.M;
        const int H=C.H,To=H+1;
        const V2 In=C.At(1,0), Court=M.Rim(Side);
        C.Place(H,C.Point,C.At(6.28,2.46),C.At(.42,1.09),C.At(.28,.96));
        C.Place(H+2,C.Help,C.At(4.38,1.25),C.At(1.93,.09),In);
        C.Place(To,C.Point-1,C.At(7.04,-6.11),C.At(1.58,-3.24),In);
        C.Place(C.Point,H,C.At(5.30,1.02),C.At(-.03,-.05),-In);
        C.Place(C.Help,H+2,C.At(3.75,1.24),C.At(1.64,-1.19),In);
        C.Place(C.Point-1,To,C.At(9.11,-.61),C.At(-.35,-1.41),-In);
        M.A[H+2].Lock=10;
        M.Data[To].Handle=75;
        M.Data[To].Power=46;
        M.Data[To].Hidden.Long=M.Data[To].Range=30;
        M.Data[H].Handle=86;
        M.Data[H].Power=42;
        M.Data[H].Hidden.Close=M.Data[H].Finish=52;
        M.Ball=M.A[H].P;
        M.Clock=8.15f;
        M.Audit.Set.Trip=M.Id;
        M.Audit.Set.Exit=FSetCall::Freelance;
        const auto Feed=FPlanRead(M,H).DeliveryTo(To);
        TestTrue("A reset can be open without creating points",Feed.Open && !Feed.OpenPoints && !Feed.KickEV);
        M.Decide(H,M,1.f/M.T.Decision.Hz);
        const auto &N=M.Plans[H];
        TestTrue("Turn into open space before resetting outside the arc",
            !N.Edge.Pass && N.Run && N.Target==Court);
        M.Data[H].Handle=35;
        M.Plans[H]={};
        M.Decide(H,M,1.f/M.T.Decision.Hz);
        TestTrue("An exposed weak dribbler can still accept help",N.Edge.Pass && N.Edge.PassTarget==To);
        M.Data[H].Handle=86;
        const V2 Line=Unit(Court-M.A[H].P);
        C.Place(C.Point,H,M.A[H].P+Line*2.1,{},-Line);
        M.Plans[H]={};
        TestFalse("The recovered mark is on the driving line",ClearRimRun(FPlanRead(M,H)));
        M.Decide(H,M,1.f/M.T.Decision.Hz);
        TestTrue("A recovery into the lane restores the outlet",N.Edge.Pass && N.Edge.PassTarget==To);
    }
    return passed;
}

CORE_TEST(FRecoveryOutletTest, "T3.Policy.Transition.OutletLane")
bool FRecoveryOutletTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1}) for (double Wing : {-1., 1.})
    {
        FDriveCourt C(Side, Wing, "kira");
        auto &M = C.M;
        const int H = C.H, To = H + 1, Safety = H + 2;
        const V2 Up = C.At(1, 0), Across = C.At(0, 1);
        M.Transition = M.Live - 1;
        M.BackcourtLeft = 7;
        for (int I : M.Players()) { M.A[I].Meter = 0; M.A[I].Fuel = 80; }
        C.Place(H, C.Point, -Up * 9.2, {}, Up);
        M.A[H].Caught = 1;
        M.Ball = M.A[H].P;
        C.Place(To, C.Help, Up * .5, {}, Up);
        C.Place(Safety, C.Point - 1, C.At(-4, 6), {}, Up);
        C.Place(C.Point - 1, Safety, C.At(-6, 4), {}, Up);
        C.Place(C.Help, To, C.At(-10, -5), {}, Up);

        // The receiver is open either way. A guard crossing the passing
        // lane can plant to intercept before the ball reaches half court.
        C.Place(C.Point, H, -Up * 4.8, Across * 5.1, -Up);
        const FPlanRead R(M, H);
        const auto Plant = R.DeliveryTo(To);
        TestTrue("Respect the plant in the outlet lane", !Plant.ExchangeLane && !Plant.Mandatory &&
                 Plant.Read.Rival == C.Point && Plant.Read.Risk > M.T.Pass.MaxRisk);
        C.Place(C.Point, H, C.At(-4.8, -3), Across * 3.5, -Up);
        const auto Free = R.DeliveryTo(To);
        TestTrue("Still hit the open runner", Free.ExchangeLane && Free.Mandatory && !Free.Unsafe);
    }
    return passed;
}

CORE_TEST(FShowForRecoveryTest, "T3.Policy.Transition.ShowForRecovery")
bool FShowForRecoveryTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    enum ERead { Pressure, Airborne, OneGuard, Retreat, Expired, Escaped };
    for (int Side : {0, 1}) for (double Wing : {-1., 1.})
    for (auto Case : {Pressure, Airborne, OneGuard, Retreat, Expired, Escaped})
    {
        FDriveCourt C(Side, Wing);
        auto &M = C.M;
        const int H = C.H, Short = H + 1, High = H + 2;
        M.Time = 150;
        M.BackcourtLeft = 7;
        M.Transition = M.Live - (Case == Expired ? M.T.Pass.OutletWindowS : .4f);
        const V2 Up = C.At(1, 0), At = C.At(-8, .3);
        C.Place(H, C.Point, At, {}, Up);
        C.Place(Short, C.Help, C.At(-7.2, -1), {}, Up);
        C.Place(High, C.Point - 1, C.At(-2.1, 3), Up * 4., Up);
        C.Place(C.Point, H, At + C.At(1, .45), {}, -Up);
        C.Place(C.Help, Short, At + C.At(2.4, -.65), -Up * 3.6, -Up);
        C.Place(C.Point - 1, High, C.At(1, 6), {}, -Up);
        if (Case == Airborne) M.A[H].Air = .1f;
        if (Case == OneGuard) M.A[C.Help].Stun = .5f;
        if (Case == Retreat) M.A[C.Help].Velocity = Up * 4.;
        if (Case == Escaped)
        {
            M.A[H].Velocity = Up * 5.;
            C.Place(C.Point, H, At - C.At(.8, .4), Up * 3., Up);
            C.Place(C.Help, Short, At - C.At(.9, -.5), Up * 2., Up);
        }
        M.Ball = At;
        for (int I : {Short, High})
        {
            M.Decide(I, M, 1.f / M.T.Decision.Hz);
            const auto &N = M.Plans[I];
            const auto Offset = N.Target - At;
            const bool Showing = N.Run && N.Urgent && (Offset | Up) > 2 && (Offset | Up) < 3.5 &&
                FMath::Abs(Offset.Y) > 1;
            TestEqual(FString::Printf("Short outlet %d receiver %d side %d wing %.0f", int(Case), I, Side, Wing),
                      Showing, I == Short && (Case == Pressure || Case == Airborne));
        }
    }
    return passed;
}
