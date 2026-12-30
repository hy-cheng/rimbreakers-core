#include "AITripleThreat.h"
#include "ShotOpenness.h"
#include "AIAdvantage.h"
#include "AIDriveKick.h"
#include "AIHelpDefense.h"
#include "Scouting.h"

#include "fixture.h"

namespace
{
void PerimeterCatch(FMatch &M, int Size, int Team, int Seed = 42)
{
    M.Start(-1, Seed, nullptr, 180, true);
    M.ConfigureQuickMatch();
    const int I = M.First(Team), J = M.First(1 - Team);
    M.Gain(I + 1);
    M.Phase = EPlay::Pass;
    M.Gain(I);
    M.Live = 5;
    M.Clock = M.T.Possession;
    M.Transition = -1;
    const V2 In = M.Rim(Team).GetSafeNormal();
    for (int K : M.Players())
    {
        M.A[K].P = In * (K % Size) + V2(0, K % Size == 1 ? -5 : 5);
        M.A[K].Mark = (K + Size) % M.PlayerCount();
        M.A[K].Meter = 0;
    }
    M.A[I].P = M.Rim(Team) - In * 6.;
    M.A[I].Face = In;
    M.A[J].P = M.A[I].P + In;
    M.A[J].Face = -In;
    M.Data[I].Handle = 75;
    M.Data[I].Range = 92;
    M.Data[J].Steal = 75;
    M.ThreatState.Mark = J;
}
}

CORE_TEST(FAISetCounterTest, "T3.Policy.TripleThreat.SetCounter")
bool FAISetCounterTest::RunTest(const FString &)
{
    using TripleThreat::EMove;
    FMatch M;
    PerimeterCatch(M,3,0);
    auto &S = M.ThreatState;
    S.Move = EMove::Jab;
    S.Fakes = 1;
    M.ThreatRules.ChainChance = .4f;
    M.Audit.Set.Trip = M.Id;
    auto Count = [&](int Phase)
    {
        M.Audit.Set.Phase = Phase;
        M.ThreatRolls.Reset();
        int Pumps = 0;
        for (int K=0; K<128; ++K)
        {
            FCommands Exit;
            Pumps += TripleThreat::Choose(M,M.Owner,Exit)==EMove::Pump;
        }
        return Pumps;
    };
    const int Free = Count(-1);
    TestTrue(TEXT("More counters when an early set is developing"),Count(1)>Free);
    M.Clock=4;
    TestEqual(TEXT("No extra chain at the end of the clock"),Count(1),Free);
    M.Clock=M.T.Possession;
    S.Bit=true;
    TestEqual(TEXT("Never add a fake after a bite"),Count(1),0);
    return true;
}

CORE_TEST(FAITripleSequenceTest, "T3.Policy.TripleThreat.Sequence")
bool FAITripleSequenceTest::RunTest(const FString &)
{
    using TripleThreat::EMove;
    constexpr int Size = 3;
    {
        FMatch M;
        PerimeterCatch(M, Size, 0);
        const int I = M.Owner, J = M.A[I].Mark;
        FCommands Exit;
        auto &S = M.ThreatState;
        auto Pick = [&]() { return TripleThreat::Choose(M, I, Exit); };
        S.Move = EMove::Settle;
        auto Pumps = [&](V2 Velocity)
        {
            M.A[J].Velocity = Velocity;
            M.ThreatRolls.Reset();
            int N = 0;
            for (int K = 0; K < 64; ++K)
                N += Pick() == EMove::Pump;
            return N;
        };
        const V2 Close = M.A[J].Face * 3.;
        const int Sliding = Pumps(HoopsAI::Across(Close));
        TestTrue(TEXT("Prefer pump on a closeout over a lateral slide"), Pumps(Close) > Sliding);
        M.Data[J].Steal = 60;
        const int Square = Pumps(V2::ZeroVector);
        TestTrue(TEXT("A credible shooter mixes both sells against a set guard"), Square > 0 && Square < 64);
        M.Data[J].Steal = 75;
        M.A[I].P.X -= 5;
        M.A[J].P.X -= 5;
        TestTrue(TEXT("Range fades far behind the arc"), Pick() == EMove::Jab);
        M.A[I].P.X += 5;
        M.A[J].P.X += 5;
        S.Move = EMove::Jab;
        S.Fakes = 1;
        M.ThreatRules.ChainChance = 1;
        TestTrue(TEXT("Credible counter after a missed jab"), Pick() == EMove::Pump);
        Swap(M.A[J].P, M.A[J + 1].P);
        TestTrue(TEXT("A fresh mark cannot restart the fake chain"), Pick() == EMove::Retreat);
        Swap(M.A[J].P, M.A[J + 1].P);
        M.Data[I].Range = 30;
        TestTrue(TEXT("No empty pump on a disciplined mark"), Pick() == EMove::Retreat);
        S.Move = EMove::Pump;
        TestTrue(TEXT("Jab counters a missed pump"), Pick() == EMove::Jab);
        S.Fakes = 2;
        TestTrue(TEXT("Two misses end the chain"), Pick() == EMove::Retreat);
        S.Move = EMove::Jab;
        S.InitialGap = 1;
        M.A[J].P = M.Rim(0);
        TripleThreat::Resolve(M, I, Exit, 1.f / 60);
        TestTrue(TEXT("Shoot the sag without waiting for the end of the fake"), Exit.Shoot);
    }
    return true;
}

CORE_TEST(FAITripleExitTest, "T3.Policy.TripleThreat.Exit")
bool FAITripleExitTest::RunTest(const FString &)
{
    using TripleThreat::EMove;
    constexpr int Size = 3;
        for (auto Move : {EMove::Jab, EMove::Pump})
        {
            FMatch M;
            PerimeterCatch(M, Size, 1);
            const int I = M.Owner, J = M.A[I].Mark;
            auto &S = M.ThreatState;
            S.Move = Move;
            S.Fakes = 1;
            S.InitialGap = 1;
            FCommands Exit;
            // Start the response clock at Gameplay's actual sell marker.
            // The authored jab can have a different lead-in from JabS.
            {
                // Capture the real jab and pump rolls only. The scripted
                // reactions below are separate policy assertions.
                const bool previous=M.Harness;
                M.Harness=true;
                for (int K = 0; K < 180 && !S.Rolled; ++K)
                    TripleThreat::Resolve(M, I, Exit, 1.f / 60);
                M.Harness=previous;
            }
            TestTrue(TEXT("The fake reached its sell marker"), S.Rolled);
            const auto Sold = S;
            S.Bit = true;
            M.A[J].Broken = true;
            M.ThreatRules.ChainChance = 1;
            TestTrue(TEXT("Take either bite without a second fake"),
                     HoopsAI::PlanTripleThreat(M, I, Exit) == EMove::BlowBy);
            const int Mate = I + Size - 1, Helper = J + Size - 1;
            auto &Help = M.Audit.Help;
            Help.Id = M.Id;
            Help.Handler = I;
            Help.Point = J;
            Help.Helper = Helper;
            Help.Vacated = Mate;
            Help.Until = M.Live + 1;
            M.A[Helper].P = (M.A[I].P + M.Rim(1)) * .5;
            M.A[Mate].Down = 1;
            TestTrue(TEXT("No kick to an unavailable receiver"), TripleThreat::Choose(M, I, Exit) != EMove::Pass);
            M.A[Mate].Down = 0;
            // Separate the helper from the return lane and give the
            // scripted bite its real recovery window for the hand sweep.
            M.A[J].Lock = M.ThreatRules.WindowMaxS;
            M.A[Mate].P = M.A[I].P + V2(0, 4.5);
            M.A[I].Face = HoopsAI::Unit(M.A[Mate].P-M.A[I].P);
            for (int K : M.Players()) M.A[K].Prev = M.A[K].P;
            TestTrue(TEXT("Find the helper's assignment, including the far trio slot"),
                     TripleThreat::Choose(M, I, Exit) == EMove::Pass && Exit.PassTarget == Mate);
            int Tick = 0;
            while (Tick < 12 && !Exit.Pass)
            {
                ++Tick;
                TripleThreat::Resolve(M, I, Exit, 1.f / 60);
            }
            TestTrue(TEXT("The kick command within 200 ms carries the intended outlet"),
                     Exit.Pass && Exit.PassTarget == Mate && Exit.KickTarget == Mate &&
                     M.Audit.KickId != M.Id && !S.Holding());
            M.Act(I,Exit,1.f/60);
            TestTrue(TEXT("The accepted kick earns continuation credit"),
                     M.Audit.KickId == M.Id && M.Audit.KickTo == Mate);
            PerimeterCatch(M, Size, 1);
            S = Sold;
            S.Bit = false;
            S.Fakes = 2;
            Exit = {};
            for (int K = 0; K < 12 && S.Holding(); ++K)
                TripleThreat::Resolve(M, I, Exit, 1.f / 60);
            TestTrue(TEXT("Stay-home answer dribbles away from the hoop"),
                     S.Move == EMove::Retreat && (Exit.Move | (M.Rim(1) - M.A[I].P)) < 0);
            Exit = {};
            TripleThreat::Resolve(M, I, Exit, M.ThreatRules.RetreatS);
            TestTrue(TEXT("Return control to the normal attack after the reset"), S.Move == EMove::None);
        }
    return true;
}

CORE_TEST(FAITripleKickTest, "T3.Policy.TripleThreat.HelpKick")
bool FAITripleKickTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using TripleThreat::EMove;
    constexpr int Size = 3;
    for (int Team : {0, 1})
    for (int Slot = 1; Slot < Size; ++Slot)
    {
        FMatch M;
        PerimeterCatch(M, Size, Team);
        const int I = M.Owner, J = M.A[I].Mark, To = I + Slot, Helper = J + Slot;
        const V2 In = M.A[I].Face;
        const V2 Rim = M.Rim(Team);
        const float Dt = 1.f / M.T.Verification.SimulationHz;
        // Start at the end of a successful sell. Let HelpRead trade the
        // actual marks, including the rotation away from the second wing.
        auto &S = M.ThreatState;
        S.Move = EMove::Jab;
        S.Rolled = S.Bit = true;
        S.Age = M.ThreatRules.JabS + M.ThreatRules.ReadS;
        M.A[J].Broken = true;
        M.A[Helper].P = M.A[I].P + In + Across(In);
        // Isolate the non-shooter's continuation inside the arc. An
        // eligible open three would now require a shot instead of a rip.
        M.A[To].P = Rim - In.GetRotated(-40.) * ((M.ThreatRules.PerimeterM + M.ThreeLine()) * .5);
        M.Data[To].Range = 10;
        HelpRead(M, M);
        TestTrue(TEXT("A pending rotation still covers the outlet"),
            M.Audit.Help.Pending == Helper && M.A[I].Mark == J && Advantage(M, I).Receiver < 0);
        M.Live = M.Audit.Help.LeaveAt;
        HelpRead(M, M);
        const auto Edge = Advantage(M, I);
        TestTrue(TEXT("Bite preserves the original guard through help"),
            Edge.Beaten && Edge.Defender == J && Edge.Receiver == To && M.A[I].Mark == Helper);
        FCommands Cmd;
        M.A[J].Lock = M.ThreatRules.WindowMaxS;
        const V2 Feed = Unit(M.A[To].P - M.A[I].P);
        M.A[I].Face = Feed;
        M.A[Helper].P = M.A[I].P + Feed;
        for (int K : M.Players()) M.A[K].Prev = M.A[K].P;
        TestTrue(TEXT("A vacated target behind the helper is still unsafe"),
            !FPlanRead(M,I).DeliveryTo(To).ExchangeLane && TripleThreat::Choose(M,I,Cmd)!=EMove::Pass);
        M.A[Helper].P = M.A[Helper].Prev = M.A[I].P + In * 2. - Across(In);
        TestTrue(TEXT("Preview leaves the kick uncommitted"),
            TripleThreat::Choose(M, I, Cmd) == EMove::Pass && !Cmd.Pass && M.Audit.KickId != M.Id);
        TripleThreat::Resolve(M, I, Cmd, Dt);
        TestTrue(TEXT("Bite finds the vacated slot on the first exit tick"),
            Cmd.Pass && Cmd.PassTarget == To && Cmd.Move.Equals(Unit(M.A[To].P - M.A[I].P)));
        M.Act(I,Cmd,Dt);
        for (int Tick=1; Tick<=60 && M.A[I].Throw.Left>0; ++Tick)
            M.Act(I,{},Dt);
        TestTrue(TEXT("The outlet actually leaves for the vacated slot"),
            M.Phase==EPlay::Pass && M.PassReceiver==To && M.Audit.KickId==M.Id);
        HelpRead(M, M);
        M.Gain(To);
        TestTrue(TEXT("Open receiver inherits the kick"), Advantage(M, To).Continuation &&
            !TripleThreat::Guarded(M, To));
        Cmd = {};
        TestTrue(TEXT("Non-shooter attacks the open catch without another setup"),
            TripleThreat::Resolve(M, To, Cmd, Dt) && S.Move == EMove::Rip &&
            (Cmd.Move | (Rim - M.A[To].P)) > 0);
        M.Live += M.T.Decision.PerceptionS;
        M.Decide(To, M, 1.f / M.T.Decision.Hz);
        Cmd = M.Steer(To, Dt);
        const FCommands Planned = Cmd;
        TestTrue(TEXT("Yield the first step to the shared advantage plan on its first read"),
            M.Plans[To].AdvantageUntil > M.Live && !TripleThreat::Resolve(M, To, Cmd, Dt) &&
            S.Move == EMove::None && Cmd.Move == Planned.Move && Cmd.Turbo == Planned.Turbo);
        // A pick can also beat a guard during a regular pass. A live
        // advantage timer by itself cannot identify a help kick.
        S.Move = EMove::Rip;
        M.Audit.KickId = -1;
        Cmd = {};
        TestTrue(TEXT("A separate screen win keeps the regular rip"),
            TripleThreat::Resolve(M, To, Cmd, Dt) && S.Move == EMove::Rip);
    }
    return true;
}

// Open receivers dominate Scout. Isolate the guarded catch here and let
// both AIs finish the outgoing possession with normal clocks and bite odds.
CORE_TEST(FAITripleMatchupTest, "T3.Policy.TripleThreat.Matchup")
bool FAITripleMatchupTest::RunTest(const FString &)
{
    using TripleThreat::EMove;
    constexpr float Tick = 1.f / 60;
    constexpr int Size = 3;
    {
        int Catches = 0, Starts = 0, Attempts[2]{}, Bites[2]{}, Fast = 0, Retreats = 0, Trips = 0, Points = 0;
        int Launches = 0, Past = 0, Stayed = 0;
        for (int Seed : {119, 13, 404, 42, 73, 97})
        {
            FRandomStream Stream;
            for (int Team : {0, 1})
            for (int Range : {85, 55})
            {
                FMatch M;
                PerimeterCatch(M, Size, Team, Seed);
                // Advance one uninterrupted fake stream per seed across
                // mirrored starts instead of repeating the same first roll.
                if (Team || Range != 85)
                    M.ThreatRolls = Stream;
                const int I = M.Owner, J = M.A[I].Mark, Id = M.Id;
                M.Data[I].Handle = 90;
                M.Data[I].Range = Range;
                M.Data[J].Steal = 60;
                // Isolate the square guard matchup. A catch inside hand
                // range otherwise induces a poke before the first sell,
                // and a defender recovering from a poke cannot bite.
                M.TeamReach[1 - Team] = M.T.TeamDelay;
                const V2 Rim = M.Rim(Team), In = Rim.GetSafeNormal();
                M.A[J].P = M.A[I].P + In * 1.25;
                for (int K = 1; K < Size; ++K)
                {
                    const double Side = K == 1 ? -1. : 1.;
                    M.A[I + K].P = Rim - In * 3. + V2(0, Side * 5.5);
                    M.A[J + K].P = Rim - In * 3. + V2(0, Side * 4.);
                    M.A[I + K].Face = In;
                    M.A[J + K].Face = -In;
                }
                for (int K : M.Players())
                    M.A[K].Prev = M.A[K].P;
                M.Ball = M.A[I].P;
                ++Catches;
                M.Step(Tick, {});
                Stream = M.ThreatRolls;
                if (!M.ThreatState.Holding())
                    continue;
                ++Starts;
                int BiteFrame = -1;
                bool Attempted = false;
                for (int Frame = 0; Frame < 180 && M.ThreatState.Holding(); ++Frame)
                {
                    const bool Rolled = M.ThreatState.Rolled;
                    M.Step(Tick, {});
                    const auto &S = M.ThreatState;
                    if (!Rolled && S.Rolled)
                    {
                        const int Pump = S.Move == EMove::Pump;
                        Attempted = true;
                        ++Attempts[Pump];
                        if (S.Bit)
                        {
                            ++Bites[Pump];
                            BiteFrame = Frame;
                        }
                    }
                    if (BiteFrame >= 0 && !S.Holding() && Frame - BiteFrame <= 12 &&
                        (S.Move == EMove::BlowBy || S.Move == EMove::Rip || M.A[I].Hold ||
                         M.A[I].Throw.Left || M.Phase == EPlay::Pass))
                        ++Fast;
                }
                Stream = M.ThreatRolls;
                Retreats += M.ThreatState.Move == EMove::Retreat;
                Stayed += Attempted && BiteFrame < 0;
                bool Tracking = M.ThreatState.Move == EMove::BlowBy;
                Launches += Tracking;
                for (int Frame = 0; M.Id == Id && Frame < 2400; ++Frame)
                {
                    M.Step(Tick, {});
                    // Only count crossing the original mark on this first drive.
                    Tracking = Tracking && M.Owner == I && M.ThreatState.Move == EMove::BlowBy;
                    if (Tracking && M.ThreatState.Past)
                    {
                        ++Past;
                        Tracking = false;
                    }
                }
                if (M.Id != Id)
                {
                    ++Trips;
                    Points += M.Score[Team];
                }
            }
        }
        UE_LOG(LogTemp, Display, TEXT("AI TT TRIAL size=%d cooldown=1 catches=%d starts=%d jab=%d jabBit=%d "
               "pump=%d pumpBit=%d fast=%d retreats=%d trips=%d points=%d launches=%d past=%d stayed=%d"),
               Size, Catches, Starts, Attempts[0], Bites[0], Attempts[1], Bites[1], Fast, Retreats, Trips, Points,
               Launches, Past, Stayed);
        TestTrue(TEXT("Guarded catches exercise both fake types"), Starts > 0 && Attempts[0] && Attempts[1]);
        TestEqual(TEXT("Complete every triple-threat possession"), Trips, Starts);
    }
    return true;
}
