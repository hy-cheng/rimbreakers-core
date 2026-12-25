#include "AITripleThreat.h"
#include "ShotOpenness.h"
#include "AIAdvantage.h"
#include "AIDriveKick.h"
#include "AIHelpDefense.h"
#include "Scouting.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
void PerimeterCatch(FMatch &M, int Size, int Team, int Seed = 42)
{
    M.Start(-1, Seed, nullptr, 180, true, FString(), Size);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAITripleCatchTest, "T3.Policy.TripleThreat.Catch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAITripleCatchTest::RunTest(const FString &)
{
    using TripleThreat::EMove;
    constexpr int Size = 3;
        for (int Team : {0, 1})
        {
            FMatch M;
            PerimeterCatch(M, Size, Team);
            const int I = M.Owner, J = M.A[I].Mark;
            FCommands Exit;
            auto Pick = [&]() { return TripleThreat::Choose(M, I, Exit); };
            const int Before = M.BiteRolls.GetCurrentSeed();
            // Every stationary contested receiver plants. Handle now affects
            // how often the read includes a fake, with the same probabilities.
            const auto Initial = M.ThreatState;
            auto Sells = [&](int Handle) {
                M.Data[I].Handle = Handle;
                M.ThreatState = Initial;
                FCommands C;
                TripleThreat::Resolve(M, I, C, 1.f/60);
                return M.ThreatState.Holding() && M.ThreatState.TryFake;
            };
            int High = 0, Low = 0;
            for (int K = 0; K < 128; ++K)
            {
                High += Sells(75);
                Low += Sells(50);
            }
            M.ThreatState = Initial;
            TestTrue(TEXT("Guarded sells favor handlers at the threshold"), High >= 90 && Low <= 26);
            TestEqual(TEXT("Policy leaves gameplay's bite stream alone"), M.BiteRolls.GetCurrentSeed(), Before);
            M.Data[I].Handle = 90;
            M.ThreatRules.HighUse = 1;
            M.Clock = 1;
            TestTrue(TEXT("No setup at the horn"), Pick() == EMove::None);
            M.Clock = M.T.Possession;
            M.Selected = I;
            TestTrue(TEXT("Human receiver keeps control"), Pick() == EMove::None);
            M.Selected = -1;
            M.Audit.KickId = M.Id;
            M.Audit.KickAt = M.Live;
            M.Audit.KickFrom = M.Passer;
            M.Audit.KickTo = I;
            TestTrue(TEXT("An on-time closeout ends the passing advantage"), Pick() == EMove::Settle);
            M.A[J].P = M.Rim(Team);
            TestTrue(TEXT("An open kick continues the advantage"), Pick() != EMove::Settle);
            M.Audit.KickId = -1;
            const auto Open = Pick();
            TestTrue(TEXT("Open catch attacks immediately"), Open == EMove::Rip || Open == EMove::Shoot);
            // Outside the old pass-pressure radius, inside wide-open range.
            M.A[J].P = M.A[I].P + M.A[I].Face * 2.4;
            M.ThreatRules.ReadUse = 1;
            M.A[J].GuardState.Closing = true;
            M.A[J].Velocity = -M.A[I].Face * (M.T.DriveSpeed + M.T.PlantSpeed + 1.);
            const auto Close = Pick();
            TestTrue(TEXT("Act on an open-ish catch without waiting"), Close == EMove::Shoot || Close == EMove::Rip);
            M.A[J].GuardState.Closing = false;
            M.A[J].Velocity = {};
            M.A[J].P = M.A[I].P + M.A[I].Face;
            M.ThreatRules.HighUse = 0;
            const auto Catch = M.ThreatState;
            float Shortest = M.ThreatRules.TrioReadMaxS, Longest = 0;
            for (int K=0; K<16; ++K)
            {
                M.ThreatState = Catch;
                FCommands C;
                constexpr float Dt = 1.f/60;
                const float Start = M.Live;
                TripleThreat::Resolve(M,I,C,Dt);
                const float Wait = M.ThreatState.WaitS;
                TestTrue(TEXT("Guarded stationary catch reads the floor"), M.ThreatState.Holding());
                for (int Frame=1; Frame<=135 && M.ThreatState.Holding(); ++Frame)
                {
                    M.Live = Start+Frame*Dt;
                    TripleThreat::Resolve(M,I,C,Dt);
                }
                TestTrue(TEXT("One draw per read, release within budget"),
                    !M.ThreatState.Holding() && Wait>=1.2f && M.Live-Start>=Wait-.001f &&
                    M.Live-Start<=2.2f+.001f);
                Shortest=FMath::Min(Shortest,Wait);
                Longest=FMath::Max(Longest,Wait);
            }
            TestTrue(TEXT("Catches have distinct reaction times"),Longest-Shortest>.1f);
            M.ThreatState = Catch;
            M.A[I].P = M.Rim(Team) * .75;
            // The guard is still at the perimeter. The receiver has cut
            // past the mark and can gather before the next planner tick.
            Exit = {};
            TestTrue(TEXT("The cut leaves an open interior catch"), HoopsAI::OpenFinish(M));
            TestTrue(TEXT("The open catch immediately requests a rim finish"),
                Pick() == EMove::Shoot && Exit.Shoot && !Exit.Pass && Exit.Turbo &&
                (Exit.Move | M.A[I].Face) > .9);
            const EFinish Finish = M.Choose(I, Exit);
            TestTrue(TEXT("The press selects a layup or dunk"),
                Finish == EFinish::Lay || Finish == EFinish::Auto || Finish == EFinish::Power);

            // Put the guard between the same receiver and the rim.
            M.A[J].P = M.A[I].P + M.A[I].Face;
            Exit = {};
            TestTrue(TEXT("A guarded interior catch with time keeps the dribble live"),
                !HoopsAI::OpenFinish(M) && Pick() == EMove::Settle && !Exit.Shoot);
            M.Clock = M.ThreatRules.QuickClockS;
            TestTrue(TEXT("The guarded interior touch returns to the regular planner at five seconds"),
                Pick() == EMove::None && !Exit.Shoot);
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIStationaryCatchTest, "T3.Policy.TripleThreat.Stationary",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIStationaryCatchTest::RunTest(const FString &)
{
    using TripleThreat::EMove;
    constexpr float Dt = 1.f / 60;
    for (int Team : {0, 1})
    {
        FMatch M;
        PerimeterCatch(M, 3, Team);
        const int I = M.Owner, J = M.A[I].Mark;
        auto &H = M.A[I];
        auto &S = M.ThreatState;
        const auto Initial = S;
        FCommands C;
        H.Velocity = H.Face * .9;
        M.Data[I].Handle = 45;
        M.ThreatRules.LowUse = 0;
        TripleThreat::Resolve(M,I,C,Dt);
        TestTrue(TEXT("Contested catch plants without a handle roll"), S.Holding() && H.Velocity.IsNearlyZero());
        M.Audit.Help.Id = M.Id;
        M.Audit.Help.Handler = I;
        M.Audit.Help.Vacated = I + 1;
        M.Audit.Help.Until = M.Live + 1;
        for (int K=1; K<72; ++K)
        {
            // A stale tag or a queued command alone is not an opening.
            C.Move = H.Face;
            C.Pass = K==2;
            C.Shoot = K==3;
            M.Live += Dt;
            TripleThreat::Resolve(M,I,C,Dt);
            TestTrue(TEXT("Stay planted with the ball live for at least 1.2 seconds"),
                S.Move==EMove::Settle && C.Move.IsNearlyZero() && !C.Pass && !C.Shoot &&
                H.Velocity.IsNearlyZero() && !H.DeadDribble);
        }
        M.Audit.Help = {};
        M.Clock = 5;
        TripleThreat::Resolve(M,I,C,Dt);
        TestFalse(TEXT("Return to the planner at five seconds"), S.Holding());
        M.Clock = M.T.Possession;
        S = Initial;
        H.Velocity = H.Face * 1.4;
        TripleThreat::Resolve(M,I,C,Dt);
        TestTrue(TEXT("A moving receiver also plants against a set defender"),
            S.Move==EMove::Settle && H.Velocity.IsNearlyZero() && S.WaitS>=1.2f && S.WaitS<=2.2f);
        const V2 GuardSpot = M.A[J].P;
        M.A[J].P = M.Rim(Team);
        M.Data[I].Range = 98;
        for (int K=0; K<24 && S.Holding(); ++K)
        {
            M.Live += Dt;
            TripleThreat::Resolve(M,I,C,Dt);
        }
        TestTrue(TEXT("A newly open shot ends the read early"), C.Shoot && !S.Holding());
        S = Initial;
        C = {};
        M.A[J].P = H.P - H.Face * 4.;
        H.Velocity = H.Face * 1.4;
        TripleThreat::Resolve(M,I,C,Dt);
        TestTrue(TEXT("A clear moving catch keeps its stride"), !S.Holding() && !H.Velocity.IsNearlyZero());
        M.A[J].P = GuardSpot;

        // Exercise the actual catch, motor and ball state through the plant.
        FMatch Held;
        PerimeterCatch(Held,3,Team);
        auto &Player = Held.A[I];
        const V2 Start = Player.P, In = Player.Face;
        Player.Face = HoopsAI::Across(In);
        Player.Velocity = In * 1.4;
        Held.Ball = Start;
        Held.TeamReach[1-Team] = Held.T.TeamDelay;
        for (int K : Held.Players())
        {
            Held.A[K].Prev = Held.A[K].P;
            if (K!=I) Held.A[K].Lock = 2.3f;
        }
        for (int K=0; K<66; ++K)
        {
            Held.Step(Dt,{});
            TestTrue(TEXT("No drift, dribble or throw during the live catch pose"),
                Held.Owner==I && Held.Phase==EPlay::Carry && Held.ThreatState.Move==EMove::Settle &&
                !Held.Dribbling && !Player.DeadDribble && !Player.Throw.Left && Player.P.Equals(Start,.01));
        }
        TestTrue(TEXT("The receiver turns from the passer to face the rim"),
            (Player.Face|In)>.9 && Held.ThreatState.Age>1.f);

        M.Selected = I;
        S = Initial;
        H.Velocity = {};
        C = {};
        for (int K=0; K<90; ++K)
        {
            M.Live += Dt;
            TripleThreat::Resolve(M,I,C,Dt);
        }
        TestTrue(TEXT("Idle human holds beyond AI read"), S.Move==EMove::Settle && S.Age>1.4f);
        C.Move = H.Face;
        TestTrue(TEXT("Stick exits immediately and unchanged"),
            !TripleThreat::Resolve(M,I,C,Dt) && S.Move==EMove::None && C.Move==H.Face);
        S = Initial;
        C = {};
        C.Pass = true;
        TestTrue(TEXT("Buffered pass bypasses the pose"), !TripleThreat::Resolve(M,I,C,Dt) && C.Pass && !S.Holding());

        M.Selected = -1;
        M.Clock = 3.9f;
        M.Data[I].Range = 100;
        H.P = M.Rim(Team) - H.Face * 6.55;
        for (bool Wide : {false,true})
        {
            S = Initial;
            C = {};
            M.A[J].P = H.P + H.Face * (Wide ? 4.0 : 2.9);
            M.A[J].Face = H.Face;
            M.A[J].Velocity = H.Face * 2.;
            const auto Space = ShotOpenness::Read(M,I,H.P,EFinish::Jumper);
            TestTrue(TEXT("Graded catch fixture"), Space.Band==(Wide ? ShotOpenness::EBand::WideOpen : ShotOpenness::EBand::OpenIsh));
            TripleThreat::Resolve(M,I,C,Dt);
            UE_LOG(LogTemp,Display,TEXT("TT_STATIONARY team=%d wide=%d shoot=%d held=%d clock=%.2f"),
                Team,int(Wide),int(C.Shoot),int(S.Holding()),M.Clock);
            TestTrue(TEXT("Shoot both open grades at receipt"), C.Shoot && !S.Holding());
            TestEqual(TEXT("Open receipt squares for a normal gather"),
                M.Plans[I].Hold,ShotOpenness::Windows(M,I,Space).TargetS);
        }

        // A closeout may change the decision, never the timing centre.
        M.Samples.Reset();
        M.Passer = I + 1;
        H.Caught = 0;
        H.LastCross = -100;
        for (double Distance : {3., 4., 5.})
        {
            S = Initial;
            auto &Guard = M.A[J];
            Guard.P = Guard.Prev = H.P + H.Face * Distance;
            Guard.Face = -H.Face;
            Guard.Velocity = Guard.Face * 4.;
            const HoopsAI::FPlanRead Read(M,I);
            FCommands Press;
            Press.Shoot = true;
            const auto Shot = Read.CatchJumper();
            const float Target = ShotOpenness::Windows(M,I,ShotOpenness::Read(M,I,H.P,EFinish::Jumper)).TargetS;
            TestEqual(TEXT("Catch quote uses the ordinary timing window"),Shot.Hold,Target);
            TestEqual(TEXT("An old minimum-hold bid cannot undercut the catch"),
                Read.Look(Press,M.T.ReadTime).Hold,Target);
            C = {};
            TripleThreat::Resolve(M,I,C,Dt);
            TestTrue(TEXT("No rushed catch through a closing hand"),
                !C.Shoot || (!Shot.Risk && FMath::IsNearlyEqual(M.Plans[I].Hold,Target)));
            UE_LOG(LogTemp,Display,TEXT("TT_CLOSEOUT team=%d gap=%.1f target=%.3f hold=%.3f shoot=%d risk=%.3f"),
                Team,Distance,Target,Shot.Hold,int(C.Shoot),Shot.Risk);
        }

        // Same stationary reception and defender, only the game clock changes.
        H.P = M.Rim(Team) - H.Face * 15.7;
        H.Velocity = {};
        M.A[J].P = H.P + H.Face;
        M.A[J].Face = -H.Face;
        M.A[J].Velocity = {};
        M.Score[1-Team] = M.Score[Team] + int(M.T.Inside);
        M.Clock = M.T.Possession;
        for (bool Last : {false, true})
        {
            S = Initial;
            M.Time = Last ? 3.4f : M.Clock + 1.f;
            C = {};
            C.Move = H.Face;
            const bool Handled = TripleThreat::Resolve(M,I,C,Dt);
            if (Last)
                TestTrue(TEXT("A deep final relay keeps the advance command"),
                    !Handled && S.Move==EMove::None && C.Move==H.Face);
            else
                TestTrue(TEXT("A guarded relay with time to read still plants"),
                    Handled && S.Move==EMove::Settle && C.Move.IsNearlyZero());
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAISetCounterTest, "T3.Policy.TripleThreat.SetCounter",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAITripleSequenceTest, "T3.Policy.TripleThreat.Sequence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAITripleExitTest, "T3.Policy.TripleThreat.Exit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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
                TGuardValue<bool> ReportSell(M.Harness, true);
                for (int K = 0; K < 180 && !S.Rolled; ++K)
                    TripleThreat::Resolve(M, I, Exit, 1.f / 60);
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
            TestTrue(TEXT("Release kick command within 200 ms with continuation credit"),
                     Exit.Pass && Exit.PassTarget == Mate && M.Audit.KickTo == Mate && !S.Holding());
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAITripleKickTest, "T3.Policy.TripleThreat.HelpKick",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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
        M.Phase = EPlay::Pass;
        M.PassReceiver = To;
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAITripleMatchupTest, "T3.Policy.TripleThreat.Matchup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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
#endif
