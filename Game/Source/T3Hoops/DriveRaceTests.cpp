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

    FDriveCourt(int Side, double Sign) : End(Side ? -1. : 1.), Wing(Sign)
    {
        const FName Players[] = {"val_kovacs", "mina_takahashi", "dani_reyes",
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
    enum ERead { Race, Approach, Cutoff, Help, Empty, Reserve, Reversing, Matched, Corner, Pickup };
    for (int Side : {0, 1}) for (double Wing : {-1., 1.})
    for (auto Case : {Race, Approach, Cutoff, Help, Empty, Reserve, Reversing, Matched, Corner, Pickup})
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
        const bool Open = Case == Race || Case == Approach;
        auto Trial = N;
        TestEqual(FString::Printf("Outside race %d side %d wing %.0f", int(Case), Side, Wing),
                  RunShoulder(M, R, Trial), Open);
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
