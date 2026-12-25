// r13 native shot regressions (BF1 with AI Advantage, 19 Dec). Thresholds, the horn
// rule (T3.Policy.DriveKick.LastStride) still apply at the final read.
// A last press requires a reachable legal shot on either clock.
//   Branches  deterministic Attack() reads for the pre-horn relief, the must-three
//             step toward the arc and the unchanged final-read release.
//   HornRelease, HornProtect  the final read with the game clock first: a legal
//             look is released (tied or behind); a hopeless one is refused and the
//             handler protects and advances (down two or tied, including Shipping
//             119 189b0263 id6 inside the cap).
//   Backcourt, Pressed  stepped AI possessions from the logged states and lineups
//             (side 1 actual, side 0 a synthetic mirror), asserted on the shot
//             gate's own FBehavior::Decision counts plus per-tick proof that the
//             clock ran and the handler read steered the trip. Ultimates are
//             staged spent; a turnover is told apart from a clock refusal.
#include "AIDriveKick.h"
#include "AIAdvantage.h"
#include "TrioPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
// 3v3 all-AI court with the harness audit on and Side in a live dribble.
// The caller places the players and sets the clocks and score.
void LateCourt(FMatch &M, int Seed, int Side, const FName *Lineup = nullptr)
{
    M.Start(-1, Seed, Lineup, 180, true, FString(), 3);
    M.ConfigureQuickMatch();
    M.Harness = true;
    M.Audit.Seed = Seed;
    M.Gain(M.First(Side));
    M.Phase = EPlay::Carry;
    M.Transition = -100;
    for (int J : M.Players())
    {
        auto &P = M.A[J];
        P.Cancel();
        P.Velocity = {};
        P.Fuel = M.T.MaxTurbo;
        P.Meter = 0;
    }
}

// Deterministic branch reads only: fixed ratings and no lob reads, so the
// geometry alone decides.
void FixedRatings(FMatch &M)
{
    M.T.Pass.OopAppetite = 0;
    for (int J : M.Players())
    {
        M.Data[J].Range = 98;
        M.Data[J].Finish = 60;
    }
}

// A point at an exact radial distance from the rim, Lateral metres to one side.
V2 Radial(const V2 &Rim, const V2 &In, const V2 &Across, double Range, double Lateral)
{
    return Rim + HoopsAI::Unit(-In * Range + Across * Lateral) * Range;
}

void Place(FMatch &M, int J, const V2 &At, const V2 &Face)
{
    auto &P = M.A[J];
    P.P = P.Prev = M.Bound(At);
    P.Velocity = {};
    P.Face = Face;
}

void Clocks(FMatch &M, float Time, float Clock, int Side, int Need)
{
    M.Time = Time;
    M.Clock = Clock;
    M.Live = 180 - Time;
    M.Score[Side] = 7;
    M.Score[1 - Side] = 7 + Need;
}

// Stepped fixtures only. From FirstTrioByS gameplay refills, every frame, any
// 3v3 athlete who has never used her Ultimate, and Auto Ultimates then commit
// ahead of the ordinary read (Match.cpp FirstTrioCredit / ChargeTrioPlay). Stage
// every athlete empty and already spent, as VirtualPad.cpp does, so the case
// measures shot and pass choice. PlayCreditGain then keeps the meter low.
void SpendUltimates(FMatch &M)
{
    for (int J : M.Players())
    {
        M.A[J].Meter = 0;
        M.Economy.Uses[J][1] = FMath::Max(M.Economy.Uses[J][1], 1);
    }
}

// Same-team Gain after Place skips Matchups and keeps the old ControlAt
// (Match.cpp Gain). Refresh both for an exact replay, then pin each defender
// to the attacker it was placed on.
void Stage(FMatch &M, int Owner, const int (&Guard)[3], int Side)
{
    M.Matchups(Owner);
    const int H = M.First(Side);
    for (int K = 0; K < 3; ++K)
    {
        M.A[Guard[K]].Mark = H + K;
        M.A[H + K].Mark = Guard[K];
    }
    M.ControlAt = M.Live;
}

struct FLateOutcome
{
    // ClockTicks: steps that advanced M.Live. Steered: ticks where this side's
    // handler read for the current trip produced a real command outcome.
    // BestLook: the best BestShot().Utility the handler had on any carry tick.
    // A tied refusal is a legitimate decision only if no viable look existed.
    float BestLook = -1;
    // Handler range to the rim (diagnostics for the policy owner): on the
    // first carry tick, the closest on any carry tick (and when), when the
    // nearest rival first came inside HandRange, and on the last carry tick
    // before a release. -1 when never observed; *At is seconds into the run.
    float FirstRange = -1, ClosestRange = -1, ClosestAt = -1, EngageRange = -1, EngageAt = -1, ReleaseRange = -1;
    // Outlet diagnostics, one log line per pass this side throws: receiver
    // and third player range to the rim and nearest-rival gap at the throw.
    TArray<FString> PassLog;
    // Each teammate's range and nearest-rival gap when the run ends, so an
    // outlet that retreats under ordinary spacing is visible.
    FString EndSpots;
    // Outlet reads (DeliveryTo every teammate) on the first carry tick and
    // on the first carry tick after this side's first pass, plus the best
    // viable feed (Value >= 0, LiveLane, !Unsafe, !Risk) on any carry tick
    // while the holder is deep (beyond OrdinaryThreeMaxM), passes or not.
    FString FirstCarry, PostPass, BestFeed = TEXT("none");
    int Frames = 0, ClockTicks = 0, Steered = 0, Shots = 0, Low = 0, Late = 0, Hopeless = 0, Passes = 0, Ultimates = 0, EndPhase = 0, EndTeam = -1;
    float Elapsed = 0;
    // Released only when this side reaches the shot or dunk phase, so a
    // pressed gather that never left the hand is not counted.
    bool Turnover = false, Refused = false, Released = false;
    // Any decision the side actually made: a field goal decision in the
    // harness audit, a thrown pass or an Ultimate start. Counted per tick
    // here because Audit.Shots omits Ultimate starts and Trio.Passes resets
    // on a turnover.
    int Decisions() const { return Shots + Passes + Ultimates; }
    // Reachable legal looks (AI_OVERHAUL_SPEC Shots and late clock): a carry
    // tick where the holder's ordinary or skill BestShot has Utility > 0,
    // EV > 0, !Hopeless and Release + 0.05 s inside the lesser clock; under
    // 2 s a neutral press also counts with EV > 0 and !Hopeless (no floor).
    // A window is a run of such ticks for one holder. It is used when this
    // side releases or throws a pass before it closes, fleeting when it closed
    // inside one perception read (PerceptionS + 1/Hz) and missed otherwise.
    // Ticks where the holder is committed (not Free) are not sampled.
    int LookWindows = 0, MissedLooks = 0, FleetingLooks = 0;
    FString Missed;
    // First completed forward pass (caught nearer the rim than it was
    // thrown): thrown RelayAt s into the run from RelayFrom m, caught at
    // RelayCatch m; AfterCatch is this side's closest carry range after it.
    float RelayAt = -1, RelayFrom = -1, RelayCatch = -1, AfterCatch = -1;
};

// Range to the rim for a logged point, or -1 when it is still the zero
// default (an unset plan target, or a rejected feed's End), so a default
// never reads as the 10.5 m distance from midcourt to the rim.
double RimRange(V2 At, V2 Rim) { return At.IsZero() ? -1. : HoopsAI::Gap(At, Rim); }

// Step until the side loses the ball, the period ends or the shot is away.
FLateOutcome Play(FMatch &M, int Side, float Seconds)
{
    FLateOutcome Out;
    const float Dt = 1.f / M.T.Verification.SimulationHz;
    const float Live0 = M.Live;
    EPlay Was = M.Phase;
    bool WasUltimate = M.Ultimate, Passed = false;
    float BestFeedValue = -1, FirstCarryAt = -1, PostPassAt = -1;
    const float Notice = M.T.Decision.PerceptionS + 1.f / M.T.Decision.Hz;
    bool InLook = false;
    int LookHolder = -1;
    float LookStart = 0;
    auto CloseLook = [&](float At) {
        if (!InLook)
            return;
        InLook = false;
        if (At - LookStart < Notice)
            ++Out.FleetingLooks;
        else
        {
            ++Out.MissedLooks;
            Out.Missed += FString::Printf(TEXT(" %d@%.3f-%.3f"), LookHolder, LookStart, At);
        }
    };
    int RelayTo = -1;
    float ThrowAt = -1, ThrowFrom = -1;
    for (int F = 0; F < FMath::CeilToInt(Seconds / Dt); ++F)
    {
        if (M.Team == Side && (M.Phase == EPlay::Shot || M.Phase == EPlay::Dunk))
        {
            Out.Released = true;
            break;
        }
        if (M.Team != Side || M.Phase == EPlay::Loose)
        {
            Out.Turnover = true;
            break;
        }
        if (M.Phase == EPlay::Final)
        {
            Out.Refused = true;
            break;
        }
        const bool Carry = M.Phase == EPlay::Carry;
        const int Hn = M.Owner, Trip = M.Id, ShotsBefore = M.Audit.Shots;
        float CarryRange = -1;
        bool LookNow = false;
        // A holder who is not Free (Hold, Lay or a pending throw) has already
        // committed and gets no new shot decision (Strategy.cpp, Steering.cpp),
        // so those ticks neither open nor close a look window. The press tick
        // itself is sampled while still Free and is consumed by the Step that
        // counts the shot (Audit.Shots) or reaches the release.
        const bool Sample = Carry && M.IsPlayer(Hn) && M.Team == Side && M.A[Hn].Free();
        if (Sample)
        {
            const float Left = HoopsAI::Deadline(M);
            const HoopsAI::FPlanRead Read(M, Hn);
            auto Legal = [&](const FLook &L, bool Floor) {
                return L.EV > 0 && !L.Hopeless && (!Floor || L.Utility > 0) && L.Release + .05f <= Left;
            };
            LookNow = Legal(Read.BestShot(), true) || Legal(Read.BestShot(true), true);
            if (!LookNow && Left < 2.f)
            {
                FCommands Press;
                Press.Shoot = true;
                LookNow = Legal(Read.Look(Press), false);
            }
        }
        if (Sample || !Carry || M.Team != Side)
        {
            const float At = M.Live - Live0;
            if (InLook && (!LookNow || LookHolder != Hn))
                CloseLook(At);
            if (LookNow && !InLook)
            {
                InLook = true;
                LookHolder = Hn;
                LookStart = At;
                ++Out.LookWindows;
            }
        }
        if (Carry && M.IsPlayer(Hn))
        {
            Out.BestLook = FMath::Max(Out.BestLook, HoopsAI::FPlanRead(M, Hn).BestShot().Utility);
            CarryRange = float(HoopsAI::Gap(M.A[Hn].P, M.Rim(Side)));
            const float At = M.Live - Live0;
            if (Out.FirstRange < 0)
                Out.FirstRange = CarryRange;
            if (M.Team == Side && RelayTo == Hn && Out.RelayAt < 0)
            {
                RelayTo = -1;
                if (CarryRange < ThrowFrom)
                {
                    Out.RelayAt = ThrowAt;
                    Out.RelayFrom = ThrowFrom;
                    Out.RelayCatch = CarryRange;
                }
            }
            if (M.Team == Side && Out.RelayAt >= 0 && (Out.AfterCatch < 0 || CarryRange < Out.AfterCatch))
                Out.AfterCatch = CarryRange;
            if (Out.ClosestRange < 0 || CarryRange < Out.ClosestRange)
            {
                Out.ClosestRange = CarryRange;
                Out.ClosestAt = At;
            }
            double Mark = 1e9;
            for (int D = M.First(1 - Side); D < M.First(1 - Side) + 3; ++D)
                Mark = FMath::Min(Mark, HoopsAI::Gap(M.A[D].P, M.A[Hn].P));
            if (Out.EngageAt < 0 && Mark < M.T.HandRange)
            {
                Out.EngageRange = CarryRange;
                Out.EngageAt = At;
            }
            const bool Deep = CarryRange > M.T.Shot.OrdinaryThreeMaxM;
            const bool LogFirst = FirstCarryAt < 0 || FirstCarryAt == At;
            const bool LogPost = Passed && (PostPassAt < 0 || PostPassAt == At);
            if (M.Team == Side && (LogFirst || LogPost || Deep))
            {
                if (LogFirst)
                    FirstCarryAt = At;
                if (LogPost)
                    PostPassAt = At;
                const HoopsAI::FPlanRead Read(M, Hn);
                for (int J = M.First(Side); J < M.First(Side) + 3; ++J)
                {
                    if (J == Hn)
                        continue;
                    const HoopsAI::FDelivery Feed = Read.DeliveryTo(J);
                    const bool Viable = Feed.Value >= 0 && Feed.LiveLane && !Feed.Unsafe && !Feed.Risk;
                    const FString Line = FString::Printf(TEXT("t=%.3f holder=%d at=%.3f to=%d range=%.3f lead=%.3f planTarget=%.3f value=%.3f live=%d risk=%.3f unsafe=%d open=%d end=%.3f viable=%d"),
                        At, Hn, CarryRange, J, HoopsAI::Gap(M.A[J].P, M.Rim(Side)), HoopsAI::Gap(M.Lead(M.A[J]), M.Rim(Side)), RimRange(M.Plans[J].Target, M.Rim(Side)),
                        Feed.Value, int(Feed.LiveLane), Feed.Risk, int(Feed.Unsafe), int(Feed.Open),
                        RimRange(Feed.End, M.Rim(Side)), int(Viable));
                    if (LogFirst)
                        Out.FirstCarry += (Out.FirstCarry.IsEmpty() ? TEXT("") : TEXT(" | ")) + Line;
                    if (LogPost)
                        Out.PostPass += (Out.PostPass.IsEmpty() ? TEXT("") : TEXT(" | ")) + Line;
                    if (Deep && Viable && Feed.Value > BestFeedValue)
                    {
                        BestFeedValue = Feed.Value;
                        Out.BestFeed = Line + FString::Printf(TEXT(" flight=%.3f"), Feed.Flight);
                    }
                }
            }
        }
        const float LiveBefore = M.Live;
        M.Step(Dt, {});
        ++Out.Frames;
        Out.ClockTicks += M.Live > LiveBefore;
        if (CarryRange >= 0 && M.Team == Side && (M.Phase == EPlay::Shot || M.Phase == EPlay::Dunk))
            Out.ReleaseRange = CarryRange;
        const bool Threw = M.Team == Side && M.Phase == EPlay::Pass && Was != EPlay::Pass;
        if (InLook && M.Team == Side && (Threw || M.Phase == EPlay::Shot || M.Phase == EPlay::Dunk || M.Audit.Shots > ShotsBefore))
            InLook = false; // used
        if (Threw && CarryRange >= 0 && Out.RelayAt < 0)
        {
            RelayTo = M.PassReceiver;
            ThrowAt = LiveBefore - Live0;
            ThrowFrom = CarryRange;
        }
        if (Carry && M.IsPlayer(Hn))
        {
            // Never call Steer again here: it clears Plan.Edge. Read what this
            // Step already did (Match.cpp snapshots Steer's Cmd.Move in ReadMove).
            const auto &Plan = M.Plans[Hn];
            const auto &Q = M.A[Hn];
            const bool Current = Plan.Id == Trip && Plan.Owner == Hn && Plan.Phase == EPlay::Carry &&
                (M.Audit.Coverage & (1 << Hn));
            const bool Acted = !Q.ReadMove.IsNearlyZero() || Q.Throw.Left > 0 || M.Phase == EPlay::Pass ||
                Q.Hold > 0 || Q.Lay > 0 || M.Audit.Shots > ShotsBefore;
            Out.Steered += Current && Acted;
        }
        if (M.Team == Side)
        {
            if (M.Phase == EPlay::Pass && Was != EPlay::Pass)
            {
                const int Rx = M.PassReceiver;
                int Third = -1;
                for (int J = M.First(Side); J < M.First(Side) + 3; ++J)
                    if (J != Hn && J != Rx)
                        Third = J;
                auto Mark = [&](int J) {
                    double Best = 1e9;
                    for (int D = M.First(1 - Side); D < M.First(1 - Side) + 3; ++D)
                        Best = FMath::Min(Best, HoopsAI::Gap(M.A[D].P, M.A[J].P));
                    return Best;
                };
                auto Range = [&](int J) { return J >= 0 ? HoopsAI::Gap(M.A[J].P, M.Rim(Side)) : -1.; };
                Out.PassLog.Add(FString::Printf(TEXT("t=%.3f passer=%d range=%.3f mark=%.3f receiver=%d range=%.3f mark=%.3f third=%d range=%.3f mark=%.3f"),
                    M.Live - Live0, Hn, Range(Hn), Mark(Hn), Rx, Range(Rx), Rx >= 0 ? Mark(Rx) : -1., Third, Range(Third),
                    Third >= 0 ? Mark(Third) : -1.));
            }
            Passed |= M.Phase == EPlay::Pass;
            Out.Passes += M.Phase == EPlay::Pass && Was != EPlay::Pass;
            Out.Ultimates += (M.Ultimate && !WasUltimate) || (M.Phase == EPlay::Tell && Was != EPlay::Tell);
        }
        Was = M.Phase;
        WasUltimate = M.Ultimate;
    }
    for (int J = M.First(Side); J < M.First(Side) + 3; ++J)
    {
        double Mark = 1e9;
        for (int D = M.First(1 - Side); D < M.First(1 - Side) + 3; ++D)
            Mark = FMath::Min(Mark, HoopsAI::Gap(M.A[D].P, M.A[J].P));
        Out.EndSpots += FString::Printf(TEXT(" %d:%.3f/%.3f%s"), J, HoopsAI::Gap(M.A[J].P, M.Rim(Side)), Mark,
                                        J == M.Owner ? TEXT("*") : TEXT(""));
    }
    CloseLook(M.Live - Live0);
    Out.Refused |= !Out.Released && !Out.Turnover;
    Out.Elapsed = M.Live - Live0;
    Out.Shots = M.Audit.Shots;
    Out.Low = M.Audit.Low;
    Out.Late = M.Audit.Late;
    Out.Hopeless = M.Audit.Hopeless;
    Out.EndPhase = int(M.Phase);
    Out.EndTeam = M.Team;
    return Out;
}
}

// The Branches court: the handler at an exact radial Range with the guard
// square on the rim line at Cushion; the wing well inside ordinary range
// (6 m) with its guard behind it toward the baseline, clear of the lane; the
// third attacker in the dunker spot, marked. Clears locks and the plan.
static void HornCourt(FMatch &M, int Side, double Range, double Cushion)
{
    using namespace HoopsAI;
    const int I = M.First(Side), W = I + 1, X = I + 2, G = M.First(1 - Side), GW = G + 1, GX = G + 2;
    const V2 Rim = M.Rim(Side), In = Unit(Rim), Across = V2(-In.Y, In.X);
    Place(M, I, Radial(Rim, In, Across, Range, 2.), In);
    Place(M, G, M.A[I].P + Unit(Rim - M.A[I].P) * Cushion, Unit(M.A[I].P - Rim));
    Place(M, W, Radial(Rim, In, Across, 6., -4.), In);
    Place(M, GW, M.A[W].P + In * 1.6 - Across * .8, -In);
    Place(M, X, Rim - In * 2.5 + Across * 1., In);
    Place(M, GX, M.A[X].P + Unit(Rim - M.A[X].P), -In);
    M.A[I].Caught = 1;
    for (int J : M.Players())
        M.A[J].Lock = 0;
    M.Plans[I] = {};
}

// Keep the native tip, perception delay, set, screens and actual release.
// Stop on the first attempt or change of possession, before any rebound.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateClockOpeningDriveTest, "T3.Policy.LateClock.OpeningDrive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateClockOpeningDriveTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Lineup[] = {"sina_taufa", "mina_takahashi", "ishani_menon",
                            "val_kovacs", "freya_lindqvist", "soraia_vance"};
    FMatch M;
    M.Start(-1, 73, Lineup, 180, true, FString(), 3);
    M.ConfigureQuickMatch();
    M.Harness = true;
    const float Dt = 1.f / 60;
    const float LastRead = M.T.ReadTime + M.T.Shot.LastReleaseBufferS + M.T.Decision.PerceptionS;
    bool Released = false;
    for (int Frame = 0; Frame < 30 * 60 && M.Id <= 1; ++Frame)
    {
        if (M.Phase == EPlay::Carry && M.Clock <= LastRead + Dt && M.A[M.Owner].Free())
        {
            const auto &H = M.A[M.Owner];
            const V2 In = M.Rim(M.Team) - H.P;
            UE_LOG(LogTemp, Display, TEXT("LATECLOCK stride live=%.3f clock=%.3f actor=%d range=%.4f y=%.4f speed=%.3f outside=%d"),
                   M.Live, M.Clock, M.Owner, In.Size(), H.P.Y, H.Velocity | Unit(In),
                   int(M.BeyondThree(In.Size(), H.P.Y)));
        }
        M.Step(Dt, {});
        if (M.Phase == EPlay::Shot || M.Phase == EPlay::Dunk)
        {
            Released = true;
            break;
        }
    }
    UE_LOG(LogTemp, Display, TEXT("LATECLOCK opener id=%d actor=%d live=%.3f clock=%.3f shots=%d low=%d hopeless=%d released=%d"),
           M.Id, M.Owner, M.Live, M.Clock, M.Audit.Shots, M.Audit.Low, M.Audit.Hopeless, int(Released));
    TestTrue(TEXT("Opening possession releases before the shot clock"),
             M.Id == 1 && Released && M.Clock > 0 && M.Audit.Shots > 0);
    TestEqual(TEXT("No hopeless three on the opening drive"), M.Audit.Hopeless, 0);
    TestEqual(TEXT("No early below-floor attempt"), M.Audit.Low, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateClockBranchesTest, "T3.Policy.LateClock.Branches",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateClockBranchesTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    {
        FMatch M;
        LateCourt(M, 119, Side);
        FixedRatings(M);
        const int I = M.First(Side), W = I + 1, X = I + 2, G = M.First(1 - Side), GW = G + 1, GX = G + 2;
        const V2 Rim = M.Rim(Side), In = Unit(Rim), Across = V2(-In.Y, In.X);
        const auto &S = M.T.Shot;
        auto &N = M.Plans[I];
        auto Reset = [&](double Range, double Cushion) { HornCourt(M, Side, Range, Cushion); };

        // c6cf22f2 Shipping 119 id5: down two, guarded outside the arc with 3 s
        // left, no useful shot. The handler gives it up on a zero-risk live lane
        // that ends in ordinary range, or attacks the rim; never a forced shot.
        // Covered relief (Advantage): the on-ball guard presses at 1.4 m on the
        // far side from the pass, turned away on a recovery plant. Proximity
        // still drives the relief read, but a facing defender would add nonzero
        // release error even while locked. The wing is at 7.21 m inside the
        // cap, and the wing mark sits behind the wing away from the rim path
        // (!Denied), first at W - Across * 1.6 and then on a small ring. Both
        // defenders carry a short plant recovery Lock spanning the flight, which
        // isolates the positional predicate from projected interceptions; they
        // still count for Pressure and !Open. 3.0 s leaves Flight + ReturnLockS
        // + Perfect for the swing.
        Reset(9., 1.);
        Place(M, W, Rim - In * 6. - Across * 4., In);
        M.A[I].Face = Unit(M.A[W].P - M.A[I].P);
        Place(M, G, M.A[I].P + Across * 1.4, Across);
        M.A[X].Lock = 3;
        Clocks(M, 3.f, M.T.Possession, Side, 2);
        auto Relief = [&](const FDelivery &Feed) {
            return Feed.Value >= 0 && Feed.LiveLane && !Feed.Unsafe && !Feed.Risk && !Feed.Open &&
                Gap(Feed.End, Rim) <= S.OrdinaryThreeMaxM && !M.LaneCutThreat(I, Feed.End);
        };
        FDelivery Feed;
        bool Found = false;
        TArray<V2> Spots;
        Spots.Add(M.A[W].P - Across * 1.6);
        for (double Ring : {1.2, 1.6, 2.0, 2.4, 2.8})
            for (int Deg = 0; Deg < 360; Deg += 30)
            {
                const V2 At = M.A[W].P + In.GetRotated(double(Deg)) * Ring;
                // Stay behind the wing, out of the rim path, so the lane is not Denied.
                if (((At - M.A[W].P) | In) <= 0)
                    Spots.Add(At);
            }
        for (const V2 &At : Spots)
        {
            Place(M, GW, At, Unit(M.A[W].P - At));
            M.A[G].Lock = M.A[GW].Lock = 1.f;
            Feed = FPlanRead(M, I).DeliveryTo(W);
            Found = Relief(Feed);
            // One line per tried spot, so a miss says which condition failed.
            UE_LOG(LogTemp, Display, TEXT("LATECLOCK branch=reliefTry side=%d gw=%.2f,%.2f live=%d risk=%.3f unsafe=%d open=%d value=%.3f end=%.3f flight=%.3f cut=%d time=%.3f"),
                   Side, (At - M.A[W].P) | In, (At - M.A[W].P) | Across, int(Feed.LiveLane), Feed.Risk, int(Feed.Unsafe),
                   int(Feed.Open), Feed.Value, Gap(Feed.End, Rim), Feed.Flight, int(M.LaneCutThreat(I, Feed.End)), M.Time);
            if (Found)
                break;
        }
        TestTrue(TEXT("A covered wing mark exists that leaves a zero-risk live relief lane into ordinary range"), Found);
        if (Found)
        {
            const FPlanRead R(M, I);
            Attack(M, R);
            UE_LOG(LogTemp, Display, TEXT("LATECLOCK branch=relief side=%d risk=%.3f open=%d end=%.3f value=%.3f pass=%d to=%d shoot=%d run=%d target=%.3f"),
                   Side, Feed.Risk, int(Feed.Open), Gap(Feed.End, Rim), Feed.Value,
                   int(N.Edge.Pass), N.Edge.PassTarget, int(N.Edge.Shoot), int(N.Run), Gap(N.Target, Rim));
            TestFalse(TEXT("No forced shot from 9 m before the final clock"), N.Edge.Shoot);
            TestTrue(TEXT("Relief goes to the covered wing before the final read"), N.Edge.Pass && N.Edge.PassTarget == W);
        }

        // Same read with the wing taken away: attack the rim instead.
        Reset(9., 1.);
        M.A[W].Lock = M.A[X].Lock = 3;
        Clocks(M, 3.f, M.T.Possession, Side, 2);
        Attack(M, FPlanRead(M, I));
        // Square at 1 m, a +-90 degree lane can be the first step, which grows
        // the radial distance without retreating. Require an urgent run whose
        // step never points away from the rim.
        {
            const V2 Delta = N.Target - M.A[I].P;
            TestTrue(TEXT("Without a feed, attack (or escape laterally) instead of shooting or passing"),
                     !N.Edge.Shoot && !N.Edge.Pass && N.Run && N.Urgent && !Delta.IsNearlyZero() &&
                     (Delta | Unit(Rim - M.A[I].P)) >= -UE_KINDA_SMALL_NUMBER);
        }

        // Standard 42 id18: down three at 7.43 m with 1.8 s left. A must-three
        // under 30 percent is not taken while there is room to step to the arc
        // and still hold the release; LastStride below keeps the horn shot.
        Reset(7.43, 2.);
        M.A[W].Lock = M.A[X].Lock = 3;
        M.Data[I].Range = 41; // Mina's logged range rating in 42 id18.
        const float LastRead = M.T.ReadTime + S.LastReleaseBufferS + M.T.Decision.PerceptionS;
        Clocks(M, 1.8f, M.T.Possession, Side, M.T.Outside);
        {
            const FPlanRead R(M, I);
            FCommands Press;
            Press.Shoot = true;
            const auto Neutral = R.Look(Press);
            TestTrue(TEXT("The must-three setup is inside the 7.6 m cap"),
                     Gap(M.A[I].P, Rim) <= S.OrdinaryThreeMaxM && M.Time > LastRead);
            TestTrue(TEXT("A neutral press from 7.43 m is a hopeless three"), Neutral.Hopeless);
            TestTrue(TEXT("No viable quick three either"), R.BestShot().Utility <= 0);
            Attack(M, R);
            UE_LOG(LogTemp, Display, TEXT("LATECLOCK branch=mustThree side=%d p=%.3f hopeless=%d shoot=%d run=%d target=%.3f three=%.3f"),
                   Side, Neutral.Probability, int(Neutral.Hopeless), int(N.Edge.Shoot), int(N.Run), Gap(N.Target, Rim), M.ThreeLine());
            TestTrue(TEXT("Step toward the arc, staying behind the line, instead of a hopeless must-three"),
                     !N.Edge.Shoot && Gap(N.Target, Rim) < Gap(M.A[I].P, Rim) && Gap(N.Target, Rim) > M.ThreeLine());
        }

        // A denied pick near the boundary leaves the handler outside the
        // distance cap. Start getting free before the final read.
        Reset(9., 1.);
        const V2 Sideline = Rim - In * 6. + Across * (M.T.Width * .5 - M.T.Gap * .5);
        Place(M, I, Sideline, In);
        Place(M, G, Sideline + In * 1.2, -In);
        M.A[W].Lock = M.A[X].Lock = 4;
        Clocks(M, 30.f, S.BestLookByS, Side, 0);
        Attack(M, FPlanRead(M, I));
        TestTrue(TEXT("Escape a deep sideline press with a live inboard stride"),
                 !N.Edge.Shoot && !N.Edge.Pass && N.Run && N.Urgent &&
                 FMath::Abs(N.Target.Y) < FMath::Abs(M.A[I].P.Y) && Gap(N.Target, Rim) < Gap(M.A[I].P, Rim));

        // Recovery 3, 73 trip 1. Freya was driving just outside the arc
        // with time for another decision before the shot-clock gather.
        Reset(M.ThreeLine() + .4, 1.);
        M.Data[I].Range = 36;
        M.A[W].Lock = M.A[X].Lock = 3;
        const V2 Downhill = Unit(Rim - M.A[I].P);
        Place(M, G, M.A[I].P + V2(-Downhill.Y, Downhill.X) * 1.05, -Across);
        M.A[I].Velocity = Downhill * M.Speed(I, true);
        Clocks(M, 30.f, LastRead - 1.f / M.T.Verification.SimulationHz, Side, 0);
        Attack(M, FPlanRead(M, I));
        TestTrue(TEXT("Carry the live stride into a two before the shot-clock gather"),
                 N.Run && N.Urgent && !N.Edge.Shoot && !N.Edge.Pass && Gap(N.Target, Rim) < Gap(M.A[I].P, Rim));
        N = {};
        M.Clock = M.T.ReadTime + S.LastReleaseBufferS;
        const FPlanRead Moving(M, I);
        FCommands Pull;
        Pull.Shoot = true;
        TestTrue(TEXT("The guarded moving three fails the probability gate"), Moving.Look(Pull).Hopeless);
        Attack(M, Moving);
        TestTrue(TEXT("A contested three is available on the final possession-clock press"),
                 N.Edge.Shoot && !N.Edge.Pass && N.Hold >= M.T.ReadTime &&
                 Moving.Look(N.Edge,N.Hold).Release + M.T.Decision.ReleaseMarginS <= M.Clock);

        // Same clock and moving handler, now inside the line.
        M.Data[I].Range = 98;
        Reset(M.ThreeLine() - .6, 2.);
        M.A[W].Lock = M.A[X].Lock = 3;
        M.A[I].Velocity = Unit(Rim - M.A[I].P) * M.Speed(I);
        const FPlanRead Inside(M, I);
        const auto Two = Inside.Look(Pull);
        TestTrue(TEXT("The moving two fits the final press"), Two.Points == M.T.Inside && Two.EV > 0 &&
                 Two.Release + M.T.Decision.ReleaseMarginS <= M.Clock);
        Attack(M, Inside);
        const auto Taken = Inside.Look(N.Edge, N.Hold);
        TestTrue(TEXT("A moving shooter still releases on the final shot-clock read"),
                 N.Edge.Shoot && !Taken.Hopeless && Taken.EV > 0 &&
                 Taken.Release + M.T.Decision.ReleaseMarginS <= M.Clock);

        // 73 id17: tied, 7.69 m (just past the 7.6 m cap), at the final read on
        // the last trip. A tie is protected through the horn by advancing; no
        // hopeless three. A shorter shot clock allows a last heave.
        Reset(7.69, 2.);
        M.A[W].Lock = M.A[X].Lock = 3;
        Clocks(M, M.T.ReadTime + S.LastReleaseBufferS, M.T.Possession, Side, 0);
        Attack(M, FPlanRead(M, I));
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK branch=tieHorn side=%d range=%.3f shoot=%d run=%d target=%.3f"),
               Side, Gap(M.A[I].P, Rim), int(N.Edge.Shoot), int(N.Run), Gap(N.Target, Rim));
        TestTrue(TEXT("Tied at 7.69 m at the final read: advance through the horn, no hopeless three"),
                 !N.Edge.Shoot && N.Run);
        Reset(7.69, 2.);
        M.A[W].Lock = M.A[X].Lock = 3;
        Clocks(M, 30.f, M.T.ReadTime + S.LastReleaseBufferS, Side, 0);
        Attack(M, FPlanRead(M, I));
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK branch=tieShotClock side=%d shoot=%d run=%d"), Side, int(N.Edge.Shoot), int(N.Run));
        const auto Heave = FPlanRead(M,I).Look(N.Edge,N.Hold);
        TestTrue(TEXT("An expiring possession allows a reachable heave beyond the cap"),
                 N.Edge.Shoot && !N.Edge.Pass && Heave.Hopeless &&
                 Heave.Release + M.T.Decision.ReleaseMarginS <= M.Clock);
        M.Audit.Decision(M,I,N.Edge,N.Hold);
        TestEqual(TEXT("The heave is outside the early-shot metric"),M.Audit.Hopeless,0);
        TestEqual(TEXT("The heave cannot also fail the early EV metric"),M.Audit.Low,0);
        Reset(7.43, 2.);
        M.A[W].Lock = M.A[X].Lock = 3;
        const FPlanRead Short(M, I);
        const auto Legal = Short.Look(Pull);
        TestTrue(TEXT("The shorter clock still allows a legal three"),
                 !Legal.Hopeless && Legal.Points == M.T.Outside && Legal.EV > 0 &&
                 Legal.Release + M.T.Decision.ReleaseMarginS <= M.Clock);
        Attack(M, Short);
        TestTrue(TEXT("Release a legal three before the shorter shot clock"),
                 N.Edge.Shoot && !Short.Look(N.Edge, N.Hold).Hopeless && N.Hold < M.Clock);

        // Reproduce the last observed budget of the 1073 whistle with
        // no live pass. The archive did not record the handler's position.
        // Stage a covered ordinary three where a short release still fits.
        Reset(7.43, .95);
        M.A[W].Lock = M.A[X].Lock = 3;
        M.Data[I].Range = 41;
        Clocks(M, 74.067f, .333f, Side, 0);
        const FPlanRead Pinned(M,I);
        const auto Last = Pinned.Look(Pull,M.T.ReadTime);
        TestTrue(TEXT("Only a desperate press remains with a third of a second"),
            Last.Hopeless && Last.Contested && !Pinned.DeliveryTo(W).LiveLane &&
            !Pinned.DeliveryTo(X).LiveLane && Last.Release + M.T.Decision.ReleaseMarginS <= M.Clock);
        Attack(M,Pinned);
        const auto Release = Pinned.Look(N.Edge,N.Hold);
        TestTrue(TEXT("The handler releases instead of dribbling out the possession"),
            N.Edge.Shoot && !N.Edge.Pass && N.Hold >= M.T.ReadTime &&
            Release.Points > 0 && Release.Release + M.T.Decision.ReleaseMarginS <= M.Clock);
    }
    return true;
}

// Viable state (LastStride): tied, down two or down three with the game clock
// first, at the final read, holding a legal look (neutral press EV > 0, not
// hopeless, release plus 0.05 s inside the clock). The release is taken and
// beats the horn. Unchanged from the Branches LastStride loop; Range 98 at
// 7.43 m. The tied row pairs with HornProtect's tied rows: a tie keeps a legal
// look and refuses only a hopeless one.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateClockHornReleaseTest, "T3.Policy.LateClock.HornRelease",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateClockHornReleaseTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    for (int Need : {0, 2, 3})
    {
        FMatch M;
        LateCourt(M, 119, Side);
        FixedRatings(M);
        const int I = M.First(Side);
        auto &N = M.Plans[I];
        HornCourt(M, Side, 7.43, 2.);
        M.A[I + 1].Lock = M.A[I + 2].Lock = 3;
        Clocks(M, M.T.ReadTime + M.T.Shot.LastReleaseBufferS, M.T.Possession, Side, Need);
        const FPlanRead R(M, I);
        FCommands Press;
        Press.Shoot = true;
        const auto Neutral = R.Look(Press);
        const FString Tag = Need ? FString::Printf(TEXT("side %d down %d"), Side, Need) : FString::Printf(TEXT("side %d tied"), Side);
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK branch=hornRelease side=%d need=%d p=%.3f ev=%.3f hopeless=%d release=%.3f time=%.3f"),
               Side, Need, Neutral.Probability, Neutral.EV, int(Neutral.Hopeless), Neutral.Release, M.Time);
        TestTrue(*(Tag + TEXT(": the setup holds a legal look that fits before the horn")),
                 Neutral.EV > 0 && !Neutral.Hopeless && Neutral.Release + .05f <= Deadline(M) && M.Time < M.Clock);
        Attack(M, R);
        TestTrue(*(Tag + TEXT(": at the final read the legal look is released before the horn")),
                 N.Edge.Shoot && N.Hold < M.Time);
    }
    return true;
}

// Impossible state: down two or tied with the game clock first at the final
// read, with no legal look and no feed (both teammates locked). A hopeless
// heave stays illegal at the horn: protect and advance instead.
//   Down two and tied: hopeless at 7.43 m on Mina's range 41, or beyond the
//   7.6 m cap at Shipping 119's 13.88 m.
//   Shipping 119 189b0263 id6 (tied 2-2): Ishani (range 66) inside the cap at
//   7.5136 m, contested at 0.7 m, took a 14.4 percent three (hopeless against
//   MinThreeP .48) at the decision 0.367 s before the horn. Run at that clock
//   and at the final read. The expiring shot clock control stays in Branches.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateClockHornProtectTest, "T3.Policy.LateClock.HornProtect",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateClockHornProtectTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    struct FCase
    {
        const TCHAR *Name;
        double Range, Cushion;
        int Rating, Need;
        float Time; // seconds left on the game clock; <= 0 is the final read
    };
    const FCase Cases[] = {
        {TEXT("down 2 at 7.43 m"), 7.43, 2., 41, 2, 0.f},
        {TEXT("down 2 at 13.88 m"), 13.88, 2., 41, 2, 0.f},
        {TEXT("tied at 7.43 m"), 7.43, 2., 41, 0, 0.f},
        {TEXT("tied at 13.88 m"), 13.88, 2., 41, 0, 0.f},
        {TEXT("119 id6 tied at the final read"), 7.5136, .7, 66, 0, 0.f},
        {TEXT("119 id6 tied at 0.367 s"), 7.5136, .7, 66, 0, .367f},
    };
    for (int Side : {0, 1})
    for (const FCase &K : Cases)
    {
        FMatch M;
        LateCourt(M, 119, Side);
        FixedRatings(M);
        const int I = M.First(Side);
        auto &N = M.Plans[I];
        const float Time = K.Time > 0 ? K.Time : M.T.ReadTime + M.T.Shot.LastReleaseBufferS;
        HornCourt(M, Side, K.Range, K.Cushion);
        M.Data[I].Range = K.Rating;
        M.A[I + 1].Lock = M.A[I + 2].Lock = 3;
        Clocks(M, Time, M.T.Possession, Side, K.Need);
        const FPlanRead R(M, I);
        FCommands Press;
        Press.Shoot = true;
        const auto Neutral = R.Look(Press);
        const FString Tag = FString::Printf(TEXT("side %d %s"), Side, K.Name);
        TestTrue(*(Tag + TEXT(": the setup has no legal look")),
                 Neutral.Hopeless && R.BestShot().Utility <= 0 && R.BestShot(true).Utility <= 0 && M.Time < M.Clock);
        for (int J : M.Teammates(I))
            TestTrue(*(Tag + TEXT(": the setup has no feed")), R.DeliveryTo(J).Value < 0);
        const V2 Before = M.A[I].P;
        Attack(M, R);
        const V2 Delta = N.Target - Before;
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK branch=hornProtect side=%d need=%d range=%.3f time=%.3f p=%.3f hopeless=%d shoot=%d pass=%d run=%d target=%.3f"),
               Side, K.Need, Gap(Before, M.Rim(Side)), M.Time, Neutral.Probability, int(Neutral.Hopeless), int(N.Edge.Shoot),
               int(N.Edge.Pass), int(N.Run), Gap(N.Target, M.Rim(Side)));
        TestTrue(*(Tag + TEXT(": no hopeless heave at the horn; protect and advance")),
                 !N.Edge.Shoot && !N.Edge.Pass && N.Run && !Delta.IsNearlyZero() &&
                 (Delta | Unit(M.Rim(Side) - Before)) >= -UE_KINDA_SMALL_NUMBER);
    }
    return true;
}

// Shipping 119 c6cf22f2 id5 (down 2), standard 42 id18 (down 3) and 73 id17
// (tied 4-4): an inbound to a deep catch at 15.9-16.8 m with 3.4-4.6 s left,
// then a solo drive that met the horn at 7.3-7.7 m with a three under 30
// percent. Actual cases use each seed's lineup on side 1 with the logged
// inbounder and receiver; the side 0 mirror swaps the teams and is synthetic.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateClockBackcourtTest, "T3.Policy.LateClock.Backcourt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateClockBackcourtTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    // Relay: the logged state leaves the deep relay as the only way to a legal
    // look (Shipping 119), so the trip must complete an early forward pass
    // and keep advancing after the catch.
    struct FCase { int Seed; int Need; float Time; double Catch; FName Home[3], Away[3]; int Inbound, Receiver, Third; bool Relay; };
    // Time left at the inbounder's first touch, the receiver's catch depth and
    // the logged roles within the attacking (away) trio.
    const FCase Cases[] = {
        {119, 2, 4.1f, 15.889, {"ishani_menon", "mina_takahashi", "sina_taufa"},
         {"ji_yeon_park", "amara_okafor", "luana_ferraz"}, 1, 2, 0, true},
        {42, 3, 4.6f, 16.720, {"dani_reyes", "saran_batbayar", "camille_laurent"},
         {"ji_yeon_park", "nour_el_sayed", "mina_takahashi"}, 0, 2, 1, false},
        {73, 0, 3.4f, 16.813, {"sina_taufa", "mina_takahashi", "ishani_menon"},
         {"val_kovacs", "freya_lindqvist", "soraia_vance"}, 0, 2, 1, false}};
    for (const auto &C : Cases)
    for (int Side : {1, 0})
    {
        const bool Actual = Side == 1;
        FName Lineup[6];
        for (int K = 0; K < 3; ++K)
        {
            Lineup[3 * Side + K] = C.Away[K];
            Lineup[3 * (1 - Side) + K] = C.Home[K];
        }
        FMatch M;
        LateCourt(M, C.Seed, Side, Lineup);
        const int H = M.First(Side), D = M.First(1 - Side);
        const V2 Rim = M.Rim(Side), In = Unit(Rim), Across = V2(-In.Y, In.X);
        // Inbounder behind, receiver at the logged catch depth, third attacker
        // spotted up on the far wing. Each defender sits between man and rim.
        V2 Spots[3];
        double Cushion[3];
        Spots[C.Inbound] = Radial(Rim, In, Across, C.Catch + 4.5, 1.5);
        Spots[C.Receiver] = Radial(Rim, In, Across, C.Catch, -2.5);
        Spots[C.Third] = Radial(Rim, In, Across, 7., 4.);
        Cushion[C.Inbound] = 3.;
        Cushion[C.Receiver] = 2.5;
        Cushion[C.Third] = 1.5;
        for (int K = 0; K < 3; ++K)
        {
            Place(M, H + K, Spots[K], In);
            Place(M, D + K, Spots[K] + In * Cushion[K], -In);
        }
        M.Gain(H + C.Inbound);
        M.Phase = EPlay::Carry;
        SpendUltimates(M);
        Clocks(M, C.Time, M.T.Possession, Side, C.Need);
        const int Guards[3] = {D, D + 1, D + 2};
        Stage(M, H + C.Inbound, Guards, Side);
        const FLateOutcome Out = Play(M, Side, C.Time + .5f);
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK backcourt %s seed=%d side=%d need=%d time=%.3f frames=%d ticks=%d steered=%d bestLook=%.3f first=%.3f closest=%.3f@%.3f engage=%.3f@%.3f releaseRange=%.3f elapsed=%.3f shots=%d passes=%d ultimates=%d low=%d late=%d hopeless=%d released=%d turnover=%d refused=%d endPhase=%d endTeam=%d"),
               Actual ? TEXT("actual") : TEXT("mirror"), C.Seed, Side, C.Need, C.Time, Out.Frames, Out.ClockTicks, Out.Steered, Out.BestLook, Out.FirstRange, Out.ClosestRange, Out.ClosestAt, Out.EngageRange, Out.EngageAt, Out.ReleaseRange,
               Out.Elapsed, Out.Shots, Out.Passes, Out.Ultimates, Out.Low, Out.Late,
               Out.Hopeless, int(Out.Released), int(Out.Turnover), int(Out.Refused), Out.EndPhase, Out.EndTeam);
        for (const FString &Line : Out.PassLog)
            UE_LOG(LogTemp, Display, TEXT("LATECLOCK backcourtPass %s seed=%d side=%d %s"), Actual ? TEXT("actual") : TEXT("mirror"),
                   C.Seed, Side, *Line);
        // id:range/mark per teammate at the end; * marks the ball.
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK backcourtEnd %s seed=%d side=%d spots=%s"), Actual ? TEXT("actual") : TEXT("mirror"),
               C.Seed, Side, *Out.EndSpots);
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK backcourtOutlets %s seed=%d side=%d firstCarry=[%s] postPass=[%s] bestDeep=[%s]"),
               Actual ? TEXT("actual") : TEXT("mirror"), C.Seed, Side, *Out.FirstCarry, *Out.PostPass, *Out.BestFeed);
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK backcourtLooks %s seed=%d side=%d windows=%d missed=%d fleeting=%d at=[%s] relayAt=%.3f from=%.3f catch=%.3f after=%.3f"),
               Actual ? TEXT("actual") : TEXT("mirror"), C.Seed, Side, Out.LookWindows, Out.MissedLooks, Out.FleetingLooks, *Out.Missed,
               Out.RelayAt, Out.RelayFrom, Out.RelayCatch, Out.AfterCatch);
        const FString Tag = FString::Printf(TEXT("%s seed %d side %d need %d"), Actual ? TEXT("actual") : TEXT("mirror"),
                                            C.Seed, Side, C.Need);
        TestTrue(*(Tag + TEXT(": the fixture advances the live clock")), Out.ClockTicks > 0 && Out.Elapsed > 0);
        TestTrue(*(Tag + TEXT(": the handler read steers the current trip")), Out.Steered > 0);
        TestEqual(*(Tag + TEXT(": no hopeless three on the last trip")), Out.Hopeless, 0);
        TestEqual(*(Tag + TEXT(": no early below-EV shot")), Out.Low, 0);
        // Every actionable window with a reachable legal look ends in a release
        // or a pass; none is held until it closes.
        TestEqual(*(Tag + TEXT(": no reachable legal look is bypassed")), Out.MissedLooks, 0);
        // Early: thrown in the first half of the trip's clock. Progress: the
        // side gets at least 2 m nearer the rim after the catch.
        if (C.Relay)
        {
            TestTrue(*(Tag + TEXT(": an early completed forward pass")), Out.RelayAt >= 0 && Out.RelayAt <= C.Time * .5f);
            TestTrue(*(Tag + TEXT(": continued progress after the catch")),
                     Out.RelayCatch >= 0 && Out.AfterCatch >= 0 && Out.AfterCatch <= Out.RelayCatch - 2.f);
        }
        if (!Out.Turnover)
        {
            if (C.Need == 3)
                // LastStride down three is unchanged: the legal three is released.
                TestTrue(*(Tag + TEXT(": down three, the trailing side still releases before the horn")), Out.Released);
            else
                // Down two or tied with the game clock first: release a legal
                // look, or, only when none ever appeared, protect and advance.
                // Expiry alone does not count: the trip must have advanced 2 m.
                TestTrue(*(Tag + TEXT(": releases a legal look, or protects and advances when none appeared")),
                         Out.Released || (Out.Refused && Out.LookWindows == 0 && Out.FirstRange - Out.ClosestRange >= 2.f));
        }
    }
    return true;
}

// Shipping 119 r13Final id5: Amara held 41.0-53.5 against a set on-ball
// press (gap 0.8-1.4 m) with no open kick, then heaved at 0.15 s on the shot
// clock. A pressed handler with no viable look has to give it up in time.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateClockPressedTest, "T3.Policy.LateClock.Pressed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateClockPressedTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    // Shipping 119 lineup. Actual: side 1, Amara (second slot) handles against
    // Sina's press. The side 0 mirror swaps the teams and is synthetic.
    const FName Home[3] = {"ishani_menon", "mina_takahashi", "sina_taufa"};
    const FName Away[3] = {"ji_yeon_park", "amara_okafor", "luana_ferraz"};
    for (int Side : {1, 0})
    for (float Shot : {12.5f, 7.f})
    {
        const bool Actual = Side == 1;
        FName Lineup[6];
        for (int K = 0; K < 3; ++K)
        {
            Lineup[3 * Side + K] = Away[K];
            Lineup[3 * (1 - Side) + K] = Home[K];
        }
        FMatch M;
        LateCourt(M, 119, Side, Lineup);
        const int H = M.First(Side), D = M.First(1 - Side);
        const V2 Rim = M.Rim(Side), In = Unit(Rim), Across = V2(-In.Y, In.X);
        // Amara (slot 1) on the wing at 8.5 m with Sina (slot 2) pressing at
        // 1.0 m; Ji-yeon (slot 0) at 6.5 m marked at 1.4 m; Luana (slot 2) in
        // the dunker spot marked at 1.0 m. Defender K + 1 (mod 3) guards K.
        const V2 Spots[3] = {Radial(Rim, In, Across, 6.5, -4.),
                             Radial(Rim, In, Across, 8.5, 3.),
                             Radial(Rim, In, Across, 2.5, -1.)};
        const double Cushion[3] = {1.4, 1., 1.};
        for (int K = 0; K < 3; ++K)
        {
            Place(M, H + K, Spots[K], In);
            Place(M, D + (K + 1) % 3, Spots[K] + Unit(Rim - Spots[K]) * Cushion[K], -Unit(Rim - Spots[K]));
        }
        M.Gain(H + 1);
        M.Phase = EPlay::Carry;
        SpendUltimates(M);
        // Controlled post-set freelance: the set for this trip already exited
        // denied (SetPlay.cpp), so RunSet does not preempt Attack. Real-set
        // coverage stays in the set and PlayLab tests.
        M.Audit.Set.Trip = M.Id;
        M.Audit.Set.Phase = -1;
        M.Audit.Set.Exit = HoopsAI::FSetCall::Denied;
        M.Time = 20;
        M.Live = 40;
        M.Clock = Shot;
        M.Score[0] = M.Score[1] = 2;
        const int Guards[3] = {D + 1, D + 2, D};
        Stage(M, H + 1, Guards, Side);
        const FLateOutcome Out = Play(M, Side, Shot + .5f);
        UE_LOG(LogTemp, Display, TEXT("LATECLOCK pressed %s side=%d clock=%.3f frames=%d ticks=%d steered=%d elapsed=%.3f shots=%d passes=%d ultimates=%d low=%d late=%d hopeless=%d released=%d turnover=%d refused=%d endPhase=%d endTeam=%d"),
               Actual ? TEXT("actual") : TEXT("mirror"), Side, Shot, Out.Frames, Out.ClockTicks, Out.Steered, Out.Elapsed,
               Out.Shots, Out.Passes, Out.Ultimates, Out.Low, Out.Late,
               Out.Hopeless, int(Out.Released), int(Out.Turnover), int(Out.Refused), Out.EndPhase, Out.EndTeam);
        const FString Tag = FString::Printf(TEXT("%s side %d clock %.1f"), Actual ? TEXT("actual") : TEXT("mirror"), Side, Shot);
        TestTrue(*(Tag + TEXT(": the fixture advances the live clock")), Out.ClockTicks > 0 && Out.Elapsed > 0);
        TestTrue(*(Tag + TEXT(": the handler read steers the current trip")), Out.Steered > 0);
        TestTrue(*(Tag + TEXT(": the side makes an actual decision (shot, pass or Ultimate)")), Out.Decisions() > 0);
        TestEqual(*(Tag + TEXT(": no avoidable early three under pressure")), Out.Hopeless, 0);
        TestEqual(*(Tag + TEXT(": no early below-EV shot")), Out.Low, 0);
    }
    return true;
}
#endif
