#include "AIAdvantage.h"
#include "DriveRead.h"
#include "AIDriveKick.h"
#include "TrioPlay.h"
#include "ShotOpenness.h"
#include "DribbleRead.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
void AdvantageCourt(FMatch &M, int Size, int Side)
{
    M.Start(-1, 119, nullptr, 180, true, FString(), Size);
    M.ConfigureQuickMatch();
    const int I = M.First(Side), J = M.First(1 - Side);
    M.Gain(I);
    M.Clock = M.Live = 10;
    M.Time = 120;
    M.Transition = -100;
    const V2 In = HoopsAI::Unit(M.Rim(Side));
    for (int K : M.Players())
    {
        auto &P = M.A[K];
        P.Cancel();
        P.Mark = (K + Size) % (2 * Size);
        P.Meter = 0;
        P.Used = M.Id;
        P.Fuel = 65;
        P.Velocity = {};
        P.Face = M.TeamOf(K) == Side ? In : -In;
        P.P = M.Rim(1 - Side) + V2(0, K - Size);
    }
    M.A[I].P = M.Rim(Side) - In * 7;
    M.A[J].P = M.A[I].P + In;
    M.A[I].Velocity = In * M.Speed(I);
    M.Data[I].Power = M.Data[J].Power = 65;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDownhillWindowTest, "T3.Policy.Advantage.DownhillWindow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDownhillWindowTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0,1})
    {
        FMatch M;
        AdvantageCourt(M,3,Side);
        const int I = M.Owner, J = M.A[I].Mark;
        const V2 Hoop = M.Rim(Side), In = Unit(Hoop);
        auto &H = M.A[I];
        auto &Q = M.A[J];
        H.P = H.Prev = Hoop - In * 8.5;
        H.Velocity = {};
        M.Ball = H.P;
        Q.P = Q.Prev = H.P - In * 2.;
        for (int K : M.Teammates(I)) M.A[K].Lock = 3;
        M.Data[I].Range = 98;
        TestFalse(TEXT("A stationary catch alone has not won a hip"), Advantage(M,I).Beaten);
        DribbleRead::Earn(M,J+1,true,1);
        TestFalse(TEXT("A different matchup does not create this drive"), Advantage(M,I).Beaten);
        for (bool Severe : {false,true})
        {
            DribbleRead::Earn(M,J,Severe,1);
            const auto Edge = Advantage(M,I);
            TestTrue(TEXT("Use the earned space clock for either tier"),
                Edge.Beaten && Edge.Defender == J && Edge.EarnedUntil == ShotOpenness::Earned(M,J).Until);
            const float Before = M.Live;
            M.Live = Edge.EarnedUntil;
            TestFalse(TEXT("At Until the window is closed"), Advantage(M,I).Beaten);
            M.Live = Before;
        }
        // The same elapsed screen is not a second bite. A cutter's
        // pick is handled only by its intended user.
        Q.EarnedBite = {};
        Q.Bowl.ScreenId = M.Id;
        Q.Bowl.ScreenBy = I + 1;
        Q.Bowl.ScreenLeft = .4f;
        Q.Bowl.ScreenResult = EScreenResult::Caught;
        DribbleRead::Earn(M,J,false,4,.4f);
        auto &Use = M.Audit.Picks[I+1];
        Use.Trip = M.Id;
        Use.User = I + 2;
        TestFalse(TEXT("An off-ball screen window stays with its cutter"), Advantage(M,I).Beaten);
        Use.User = I;
        TestTrue(TEXT("The ball screen carries its earned expiry"), Advantage(M,I).EarnedUntil == Q.EarnedBite.Until);
        Use = {};
        Q.Bowl = {};
        DribbleRead::Earn(M,J,true,1);
        M.ObserveCourt(1.f/60);
        TestTrue(TEXT("The public defender sample includes the resolved window"),
            !M.Samples.IsEmpty() && M.Samples.Last().Player[J].EarnedBite.Until == Q.EarnedBite.Until);
        auto &Call = M.Audit.Set;
        Call.Trip = M.Id;
        Call.Phase = Call.Index = 0;
        Call.Slots[0] = I;
        Call.Slots[1] = I+1;
        Call.Slots[2] = I+2;
        M.Decide(I,M,1.f/M.T.Decision.Hz);
        auto &N = M.Plans[I];
        TestTrue(TEXT("The won lane beats a formation hold even for a shooter"),
            N.Run && N.Urgent && !N.Edge.Pass && !N.Edge.Shoot && N.Edge.Flick.IsNearlyZero() &&
            Gap(N.Target,Hoop) < M.T.Decision.ArrivalM && N.AdvantageUntil == Q.EarnedBite.Until);

        // A set must not reclaim a clear lane as soon as the bite expires.
        {
            FMatch Run = M;
            Run.A[J].EarnedBite = {};
            Run.Live += .5f;
            Run.Plans[I].AdvantageUntil = Run.Live;
            Run.A[I].P = Run.A[I].Prev = Run.Ball = Hoop - In * 8.;
            Run.A[I].Velocity = In * Run.Speed(I,true);
            Run.A[J].P = Run.A[J].Prev = Run.Rim(1-Side);
            Run.Decide(I,Run,1.f/Run.T.Decision.Hz);
            const auto &Plan = Run.Plans[I];
            TestTrue(TEXT("Continue the clear run without extending the bite"),
                !Advantage(Run,I).Beaten && Plan.AdvantageUntil <= Run.Live &&
                Plan.RimRunUntil > Run.Live && Plan.Urgent && Plan.Run &&
                Gap(Plan.Target,Hoop) < Run.T.Decision.ArrivalM);
            Run.A[J+1].P = Run.A[J+1].Prev = Hoop - In * 3.;
            Run.Decide(I,Run,1.f/Run.T.Decision.Hz);
            TestTrue(TEXT("A new help body cancels straight-line pursuit immediately"),
                Run.Plans[I].RimRunUntil <= Run.Live);
        }
        // A legal, open midrange against a planted second body is
        // optional. The chance is stable across repeats of one read.
        H.P = H.Prev = Hoop - In * 5.4;
        M.Ball = H.P;
        Q.P = Q.Prev = H.P - In * 3.;
        // A guard still looking upcourt gives up a different, immediate pull-up.
        TestTrue(TEXT("The trailing guard initially looks away"), TurnedGuard(M,I));
        Q.Face = In;
        TestFalse(TEXT("A recovering guard sees the pull-up"), TurnedGuard(M,I));
        auto &Big = M.A[J+1];
        Big.P = Big.Prev = Hoop - In * .5;
        Big.Face = -In;
        Big.EarnedBite = {};
        M.Clock = 3.f;
        M.Data[I].Finish = 55;
        const FPlanRead Mid(M,I);
        const auto Won = Advantage(M,I);
        int Pulls = 0;
        for (int Draw = 0; Draw < 40; ++Draw)
        {
            M.Audit.Seed = Draw;
            auto Pull = [&]() {
                N = {};
                PlayAdvantage(M,Mid,Won);
                return N.Edge.Shoot && M.Choose(I,N.Edge) == EFinish::Jumper;
            };
            const bool First = Pull();
            TestEqual(TEXT("No per-tick reroll"),Pull(),First);
            Pulls += int(First);
        }
        TestTrue(TEXT("The open pull-up is available but not automatic"), Pulls > 0 && Pulls < 40);
        Big.P = Big.Prev = M.Rim(1-Side);
        H.P = H.Prev = Hoop - In * 1.5;
        M.Ball = H.P;
        H.Velocity = In * M.Speed(I,true);
        Q.P = Q.Prev = H.P - In * 3.;
        N = {};
        const FPlanRead AtRim(M,I);
        TestTrue(TEXT("Take the clean finish immediately"),
            PlayAdvantage(M,AtRim,Advantage(M,I)) && N.Edge.Shoot && !N.Edge.Pass);
        const auto Finish = M.Choose(I,N.Edge);
        TestTrue(TEXT("The common picker supplies the rim finish"),
            Finish == EFinish::Lay || Finish == EFinish::Power || Finish == EFinish::Auto);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenMidrangeTest, "T3.Policy.Advantage.OpenMidrange",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOpenMidrangeTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0,1})
    {
        FMatch M;
        AdvantageCourt(M,3,Side);
        const int I = M.Owner, J = M.A[I].Mark;
        const V2 Hoop = M.Rim(Side), In = Unit(Hoop);
        auto &H = M.A[I];
        auto &Guard = M.A[J];
        auto &Anchor = M.A[J+1];
        H.P = H.Prev = M.Ball = Hoop - In * 5.6;
        H.Velocity = In * M.T.DriveSpeed;
        H.Caught = 2;
        M.Passer = -1;
        Guard.P = Guard.Prev = H.P - In * 8.;
        Anchor.P = Anchor.Prev = Hoop - In * .6;
        Anchor.Face = -In;
        for (int K : M.Teammates(I)) M.A[K].Lock = 3;
        const float Tick = 1.f / M.T.Decision.Hz;
        M.ControlAt = M.Live - 1;
        for (int Rating : {92,38})
        {
            M.Data[I].Range = Rating;
            M.Data[I].Finish = 96;
            M.Clock = Rating == 92 ? 12.f : 3.5f;
            M.Plans[I] = {};
            const FPlanRead R(M,I);
            const auto Mid = R.CatchJumper();
            TestTrue(TEXT("A dribble pull-up can clear the release gate against a paint helper"),
                R.WideMidrange() && !M.Open(I) && !M.Breakaway(I) && !Mid.Risk && !Mid.Contested &&
                Mid.EV >= Mid.Floor && Mid.Points == M.T.Inside);
            M.Decide(I,M,Tick);
            const auto &N = M.Plans[I];
            TestTrue(TEXT("Take the open two on this read at normal timing"),
                N.Edge.Shoot && !N.Edge.Pass && !N.FollowFake && M.Choose(I,N.Edge)==EFinish::Jumper &&
                FMath::IsNearlyEqual(N.Hold,M.ShotTarget(I)));
        }

        M.Clock = 12;
        M.Plans[I] = {};
        const FPlanRead Low(M,I);
        const auto Early = Low.CatchJumper();
        TestTrue(TEXT("The same rim runner cannot waive the early shot floor"),
            Early.EV < Early.Floor && !PlayAdvantage(M,Low,Advantage(M,I)));

        M.Data[I].Range = 92;
        M.Data[I].Finish = 55;
        // Offer a high-rated wide-open three on a clean pass in both
        // slot orders. A rotation to the rim has not closed the pull-up.
        for (int Slot : {1,2})
        {
            FMatch Open = M;
            const int To = I+Slot;
            auto &Wing = Open.A[To];
            Wing.Lock = 0;
            Wing.P = Wing.Prev = Hoop - In*3.5 + V2(0,5.8);
            // A high overall range alone can still belong to a midrange specialist.
            Open.Data[To].Id = "kira";
            Open.Data[To].StarArchetype = "Sharpshooter";
            Open.Data[To].Range = 98;
            Open.A[I].Face = Unit(Wing.P-H.P);
            Open.Audit.Help.Id = Open.Id;
            Open.Audit.Help.Handler = I;
            Open.Audit.Help.Vacated = To;
            Open.Audit.Help.Helper = J+1;
            Open.Audit.Help.Until = Open.Live+1;
            const FPlanRead Choice(Open,I);
            const auto Feed = Choice.DeliveryTo(To);
            TestTrue(TEXT("A real pass to a scoring three is available"),
                Choice.WideMidrange() && OpenOutlet(Open,To) && Feed.ExchangeLane &&
                Feed.KickEV>0 && !Feed.Unsafe && !Choice.Delivery().Mandatory);
            Open.Decide(I,Open,Tick);
            const auto &Cmd = Open.Plans[I].Edge;
            TestTrue(TEXT("Take the safe open two before the arc swing"),
                Cmd.Shoot && !Cmd.Pass && Open.Choose(I,Cmd)==EFinish::Jumper &&
                Choice.Look(Cmd).Points==Open.T.Inside);
            Open.Passer = I+3-Slot;
            Open.A[I].Caught = 0;
            Open.ThreatState.Move = TripleThreat::EMove::Catch;
            FCommands Catch;
            TripleThreat::Resolve(Open,I,Catch,1.f/60);
            TestTrue(TEXT("The same open two on a catch goes straight up"),
                Catch.Shoot && !Catch.Pass && !Open.ThreatState.Holding() &&
                Open.Choose(I,Catch)==EFinish::Jumper);
        }
        // An assigned closeout is still projected even if the press looks open.
        Guard.P = Guard.Prev = H.P + In * 3.2;
        Guard.Face = -In;
        Guard.Velocity = -In * M.Speed(J,true);
        const FPlanRead Closing(M,I);
        const auto CrowdedShot = Closing.CatchJumper();
        TestTrue(TEXT("A closing hand can cancel the apparent window"),
            Closing.WideMidrange() && (CrowdedShot.Contested || CrowdedShot.Risk > 0) &&
            !PlayAdvantage(M,Closing,Advantage(M,I)));

        Anchor.P = Anchor.Prev = M.Rim(1-Side);
        Guard.P = Guard.Prev = H.P - In * .85;
        Guard.Face = In;
        Guard.Velocity = {};
        Guard.Palm = M.T.PalmTime;
        M.Plans[I] = {};
        TestTrue(TEXT("The trailing hand contests the jumper but leaves a lane"),
            ShotOpenness::Read(M,I,H.P,EFinish::Jumper).Band == ShotOpenness::EBand::Contested &&
            ClearRimRun(FPlanRead(M,I)));
        M.Decide(I,M,Tick);
        const auto &Plan = M.Plans[I];
        const bool Drive = !Plan.Edge.Shoot && Plan.Run && Gap(Plan.Target,Hoop) < Gap(H.P,Hoop);
        const bool Gather = Plan.Edge.Shoot && M.AttackingRim(I,Plan.Edge) &&
            M.Choose(I,Plan.Edge) != EFinish::Jumper;
        TestTrue(TEXT("Drive past the contest instead of pulling up"), !Plan.Edge.Pass && (Drive || Gather));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAdvantageReadTest, "T3.Policy.Advantage.Beaten",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAdvantageReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (int Side : {0, 1})
    {
        FMatch M;
        AdvantageCourt(M, Size, Side);
        const int I = M.Owner, J = M.A[I].Mark;
        auto &H = M.A[I], &D = M.A[J];
        auto Lost = [&]() { return Advantage(M, I).Beaten; };
        TestFalse(TEXT("Square"), Lost());
        auto &Other = M.A[J + 1];
        Other.P = H.P + Across(H.Face);
        Other.Down = .4f;
        TestFalse(TEXT("An off-ball fall is not a lost mark"), Lost());
        Other.Down = 0;
        Other.P = M.Rim(1 - Side);
        D.Broken = true;
        TestTrue(TEXT("Bite or ankle break"), Lost());
        D.Broken = false;
        D.Down = .5f;
        TestTrue(TEXT("Trip"), Lost());
        D.Down = 0;
        D.Bowl.StumbleSpan = .5f;
        TestTrue(TEXT("Bowl"), Lost());
        D.Bowl = {};
        D.Bowl.ScreenLeft = .5f;
        D.Bowl.ScreenId = M.Id;
        for (auto Result : {EScreenResult::Over, EScreenResult::Under, EScreenResult::Caught, EScreenResult::LaidOut})
        {
            D.Bowl.ScreenResult = Result;
            TestEqual(TEXT("Only lost screens open the lane"), Lost(),
                Result == EScreenResult::Caught || Result == EScreenResult::LaidOut);
        }
        D.Bowl.ScreenId--;
        TestFalse(TEXT("Old screen"), Lost());
        D.Bowl = {};
        H.TargetMark = J;
        H.GuardState.Burst = true;
        H.CrossAge = .2f;
        TestFalse(TEXT("Paid turbo alone is not a win"), Lost());
        H.Read.Won = true;
        TestTrue(TEXT("Won burst"), Lost());
        H.Cancel();
        M.ThreatState.Mark = J;
        M.ThreatState.Bit = true;
        TestTrue(TEXT("Triple threat"), Lost());
        M.ThreatState = {};
        // Isolate the unassisted drive from a help trade or a long C/G.
        H.P = M.Rim(Side) - H.Face * 10;
        for (int K : M.Teammates(J))
            M.A[K].Lock = 1;
        D.P = H.P - H.Face;
        H.Velocity = H.Face * .1;
        TestFalse(TEXT("A slow switch is not a blow-by"), Lost());
        H.Velocity = H.Face * M.Speed(I);
        TestTrue(TEXT("Trailing hip"), Lost());
        const auto C = M.Bot(I, 1.f / 60);
        TestTrue(TEXT("Drive now without chaining"), (C.Move | H.Face) > 0 && C.Flick.IsNearlyZero() &&
                 !C.Pass && !C.Shoot && M.Plans[I].Urgent);
        M.Phase = EPlay::Loose;
        TestFalse(TEXT("Loose ball"), Lost());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAdvantageHelpTest, "T3.Policy.Advantage.Rotation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAdvantageHelpTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (int Slot = 1; Slot < Size; ++Slot)
    for (int Side : {0, 1})
    {
        FMatch M;
        AdvantageCourt(M, Size, Side);
        const int I = M.Owner, J = M.A[I].Mark, To = I + Slot;
        auto &A = M.Audit;
        auto &Help = A.Help;
        Help.Handler = I;
        Help.Id = M.Id;
        Help.Point = J;
        Help.Helper = J + Slot;
        Help.Vacated = To;
        Help.Until = M.Live + 1;
        M.A[I].Mark = Help.Helper;
        M.A[J].P = M.Rim(1 - Side);
        M.A[J].Broken = true;
        // Keep both endpoints at the same rim depth. Otherwise the passer
        // becomes a mandatory breakaway outlet on the very next read.
        M.A[To].P = M.Rim(Side) - M.A[I].Face.GetRotated(30.) * 7;
        M.A[I].Velocity = {};
        M.T.Pass.OopAppetite = 0;
        if (Size == 3)
        {
            // Exercise the cut with non-shooters. A shooter can hold the arc.
            for (int Mate : M.Teammates(I)) M.Data[Mate].Range = 35;
            // The help call alone leaves the defender at the opposite basket.
            auto &First = M.A[Help.Helper];
            First.P = First.Prev = M.A[I].P + Unit(M.Rim(Side) - M.A[I].P) * 2.;
            M.Ball = M.A[I].P;
            TestFalse(TEXT("The first helper closes the drive"), ClearRimRun(FPlanRead(M,I)));
        }
        Help.Screen = To;
        TestTrue(TEXT("Show before contact keeps the mark"), Advantage(M, I).Receiver < 0);
        Help.Screen = -1;
        auto Edge = Advantage(M, I);
        TestTrue(TEXT("Pre-switch assignment"), Edge.Receiver == To && Edge.Defender == J);
        auto CheckCut = [&](int Receiver) {
            auto &P = M.A[Receiver];
            auto &N = M.Plans[Receiver];
            const V2 Hoop = M.Rim(Side);
            const V2 Line = Unit(Hoop - M.A[M.Owner].P);
            Support(M, FPlanRead(M, Receiver), 1 / M.T.Decision.Hz);
            TestTrue(TEXT("Freed teammate breaks toward the basket"), P.Route == ERoute::Roll &&
                     N.Urgent && Gap(N.Target, Hoop) < Gap(P.P, Hoop));
            TestTrue(TEXT("Cut stays on its side of the driving lane"),
                     ((N.Target - Hoop) ^ Line) * ((P.P - Hoop) ^ Line) >= 0);
        };
        CheckCut(To);
        TestTrue(TEXT("Immediate kick"), PlayAdvantage(M, FPlanRead(M, I), Edge) &&
                 M.Plans[I].Edge.Pass && M.Plans[I].Edge.PassTarget == To && !M.Plans[I].Edge.Lob);
        M.Owner = To;
        if (Size == 3)
        {
            M.Ball = M.A[To].P;
            M.Plans[To] = {};
        }
        M.Passer = I;
        M.A[To].Caught = .2f;
        M.A[J].Broken = false;
        Edge = Advantage(M, To);
        TestTrue(TEXT("Recognize the matching throw"), Edge.Continuation && Edge.Receiver < 0);
        const FPlanRead Catch(M, To);
        TestFalse(TEXT("No compulsory return outlet"), Catch.Delivery().Mandatory);
        TestTrue(TEXT("Receive and drive"), PlayAdvantage(M, Catch, Edge) && M.Plans[To].Urgent);
        if (Size == 3)
        {
            Help.Handler = To;
            Help.Vacated = I + 3 - Slot;
            Help.Helper = J + 3 - Slot;
            auto &Next = M.A[Help.Helper];
            Next.P = Next.Prev = M.A[To].P + Unit(M.Rim(Side) - M.A[To].P) * 2.;
            TestFalse(TEXT("The next helper closes the new lane"), ClearRimRun(FPlanRead(M,To)));
            M.A[Help.Vacated].P = M.A[To].P + M.A[I].Face * 4;
            Edge = Advantage(M, To);
            CheckCut(Help.Vacated);
            TestTrue(TEXT("Second rotation finds third player"), PlayAdvantage(M, FPlanRead(M, To), Edge) &&
                     M.Plans[To].Edge.PassTarget == Help.Vacated);
        }
        M.Id++;
        Edge = Advantage(M, To);
        TestTrue(TEXT("No stale kick or helper"), !Edge.Continuation && Edge.Receiver < 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAdvantageFinishTest, "T3.Policy.Advantage.Finish",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAdvantageFinishTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Lineup[] = {"ishani_menon", "sina_taufa", "luana_ferraz", "soraia_vance"};
    M.Start(-1, 119, Lineup, 180);
    M.Gain(0);
    M.Live = M.Clock = 8;
    for (auto &P : M.A)
    {
        P.Cancel();
        P.Fuel = M.T.MaxTurbo;
        P.Velocity = {};
        P.Meter = 0;
        P.Used = M.Id;
    }
    M.A[0].P = M.Rim(0) - V2(8, 3);
    M.A[1].P = M.Rim(0) - V2(4.2, 0);
    M.A[2].P = M.Rim(1) + V2(1, 4);
    M.A[3].P = M.Rim(1) + V2(1, -4);
    ObserveOops(M);
    const FPlanRead R(M, 0);
    TestTrue(TEXT("G2 open alley"), PlayAdvantage(M, R, {true, false, 2, 1}) &&
        M.Plans[0].Edge.Lob && M.Plans[0].Edge.PassTarget == 1);
    M.Plans[0] = {};
    M.A[0].P = R.Hoop - V2(1.5, 0);
    M.A[0].Face = {1, 0};
    M.A[0].Velocity = M.A[0].Face * M.Speed(0, true);
    M.A[1].Lock = 5;
    TestTrue(TEXT("Finish inside"), PlayAdvantage(M, R, {true, false, 2, -1}) &&
        M.Plans[0].Edge.Shoot && M.Plans[0].Hold >= M.T.ReadTime);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProbeBrakeTest, "T3.Policy.Advantage.ProbeBrake",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FProbeBrakeTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (int Side : {0, 1})
    {
        FMatch M;
        AdvantageCourt(M, Size, Side);
        const int I = M.Owner;
        auto &H = M.A[I];
        auto &N = M.Plans[I];
        M.Clock = M.T.Possession - M.T.Partner.ProbeS + M.T.Partner.HoldS;
        N.Id = M.Id;
        N.Selected = M.Selected;
        N.Owner = I;
        N.Phase = M.Phase;
        const float Dt = 1.f / M.T.Verification.SimulationHz;
        const V2 In = Unit(M.Rim(Side)), Out = Across(In);
        H.P = M.Rim(Side) - In * (M.T.Partner.SetRangeM - M.T.Partner.LaneClearM);
        N.Target = H.P + Out * M.T.Partner.LaneClearM;
        for (auto &Seen : N.Seen) Seen.P = M.Rim(1 - Side);
        auto &Guard = N.Seen[Size - 1];
        Guard.P = H.P + In * (M.T.Gap + M.T.Drive.HipRoomM);
        Guard.Stance = M.T.PlantTime;
        H.Caught = M.T.Partner.SwingS;
        // The stick has already turned sideways, but momentum still carries
        // the handler straight into the defender on the next step.
        H.Velocity = In * M.Speed(I);
        TestTrue(TEXT("Brake into the turn"), M.Steer(I, Dt).Move.IsNearlyZero());
        auto CheckStride = [&](const TCHAR *Label, bool Attack) {
            const V2 Blocked = Guard.P;
            if (Size == 3)
            {
                // The early stride can use daylight, but cannot run through a body.
                TestTrue(TEXT("Brake if the stopping path still crosses a defender"),
                    M.Steer(I, Dt).Move.IsNearlyZero());
                Guard.P = Blocked - Out * (M.T.Gap + .5 * M.T.Drive.HipRoomM);
                if (Attack)
                    TestTrue(TEXT("An attack can use the gap beside the defender"), (M.Steer(I, Dt).Move | Out) > 0);
                else
                    TestTrue(TEXT("A probe leaves hip clearance"), M.Steer(I, Dt).Move.IsNearlyZero());
                Guard.P = Blocked - Out * (M.T.Gap + M.T.Drive.HipRoomM);
            }
            TestTrue(Label, (M.Steer(I, Dt).Move | Out) > 0);
            Guard.P = Blocked;
        };
        N.AdvantageUntil = M.Live + M.T.Partner.HipTimeS;
        CheckStride(TEXT("Keep an earned turn of the corner"), true);
        N.AdvantageUntil = -1;
        M.Clock = M.T.Possession;
        CheckStride(TEXT("Keep the opening outlet stride"), false);
        M.Clock -= M.T.Partner.ProbeS - M.T.Partner.HoldS;
        H.Caught = 0;
        CheckStride(TEXT("Use an immediate catch lane"), true);
        H.Caught = M.T.Partner.SwingS;
        H.Velocity = {};
        TestTrue(TEXT("Resume the lateral dribble from a stop"), (M.Steer(I, Dt).Move | Out) > 0);
        H.Velocity = In * M.Speed(I);
        Guard.P = H.P - In * M.T.Gap;
        TestTrue(TEXT("Leave the trailing hip behind"), (M.Steer(I, Dt).Move | Out) > 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAdvantageContactTest, "T3.Policy.Advantage.Contact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAdvantageContactTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    {
        FMatch M;
        AdvantageCourt(M, Size, 0);
        auto &H = M.A[0], &Q = M.A[Size];
        const FPlanRead R(M, 0);
        TestTrue(TEXT("Won stride advances by the actual bonus distance"),
                 FMath::IsNearlyEqual(WonStepProgress(R, H.P, H.Face), double(M.T.BonusStepM), .0001));
        TestTrue(TEXT("A lateral win earns separation only"), WonStepProgress(R, H.P, Across(H.Face)) <= 0);
        const double Notice = M.T.Decision.PerceptionS + 1 / M.T.Decision.Hz;
        Q.P = H.P + V2(M.Speed(0, true) * Notice, M.T.Gap + M.T.Drive.CushionM + .2);
        Q.Velocity = V2(0, 3);
        TestFalse(TEXT("Clearing the driving lane"), BlockedDrive(R, R.Hoop));
        Q.Velocity = -Q.Velocity;
        TestTrue(TEXT("Closing the gap before the next read"), BlockedDrive(R, R.Hoop));
        Q.Velocity = {};
        Q.P = H.P + V2(1.3, .4);
        H.Velocity = {};
        auto &N = M.Plans[0];
        N.Target = R.Hoop;
        TestTrue(TEXT("No mismatch"), BlockedDrive(R, R.Hoop));
        N.AdvantageUntil = M.Live + .5f;
        N.Seen[0] = Q;
        for (int K = 1; K < Size; ++K)
            N.Seen[K].P = M.Rim(1);
        const double Pace = M.Speed(0, true);
        TestTrue(TEXT("Brake for a set hip"), DriveApproachSpeed(M, N, H.P, H.Face, Pace) < Pace);
        N.Seen[0].P.Y = 3;
        TestEqual(TEXT("A wide defender does not slow a clear exit"),
                  DriveApproachSpeed(M, N, H.P, H.Face, Pace), Pace);
        auto &Slide = N.Seen[0];
        Slide.P = H.P + V2(1.3, M.T.Gap + M.T.Drive.HipRoomM + .1);
        Slide.Stance = M.T.PlantTime;
        Slide.Velocity = V2(0, -3);
        TestTrue(TEXT("A shuffling guard can close the shoulder before the next read"),
                 DriveApproachSpeed(M, N, H.P, H.Face, Pace) < Pace);
        Slide.Stance = 0;
        TestTrue(TEXT("A running helper can plant before the next read"),
                 DriveApproachSpeed(M, N, H.P, H.Face, Pace) < Pace);
        Slide.Velocity = -Slide.Velocity;
        TestEqual(TEXT("A running helper clearing the shoulder leaves a full exit"),
                  DriveApproachSpeed(M, N, H.P, H.Face, Pace), Pace);
        Slide.Stance = M.T.PlantTime;
        TestEqual(TEXT("A shuffling guard leaving the lane does not brake the drive"),
                  DriveApproachSpeed(M, N, H.P, H.Face, Pace), Pace);
        Slide = Q;
        RedirectDrive(M, R);
        TestTrue(TEXT("Turn away or brake"), !BlockedDrive(R, N.Target) && N.Target.Y <= H.P.Y);
        TestTrue(TEXT("First stride gains ground on the clear shoulder"),
                 TurnCorner(R, N, true) && N.Urgent && N.Target.Y < H.P.Y &&
                 Gap(N.Target, R.Hoop) < Gap(H.P, R.Hoop) && !BlockedDrive(R, N.Target));
        M.Data[0].Power = 95;
        TestFalse(TEXT("Power and open rim"), BlockedDrive(R, R.Hoop));
        Q.Broken = true;
        TestTrue(TEXT("A grounded bite still occupies the direct path"), BlockedDrive(R, R.Hoop));
        TestFalse(TEXT("Attack the open shoulder of the beaten guard"),
                  BlockedDrive(R, H.P + V2(1, -2)));
        Q.Broken = false;
        Q.Stun = Q.Bowl.StumbleSpan = .3f;
        TestFalse(TEXT("An active bowl stumble has already cleared the path"), BlockedDrive(R, R.Hoop));
        Q.Stun = Q.Bowl.StumbleSpan = 0;
        M.Data[0].Power = 65;
        Q.Fuel = 25;
        TestFalse(TEXT("Turbo and open rim"), BlockedDrive(R, R.Hoop));
        M.A[Size + 1].P = R.Hoop;
        TestTrue(TEXT("Protected rim"), BlockedDrive(R, R.Hoop));
        M.A[Size + 1].P = M.Rim(1);
        Q.P = H.P + H.Face * (M.DefenseRules.EnterM - .1);
        Q.Stance = M.T.PlantTime;
        TestTrue(TEXT("Containment"), M.IsContained(0) && BlockedDrive(R, R.Hoop));
        M.T.Drive.AnglesDeg.Reset();
        N.Seen[0] = Q;
        N.Target = R.Hoop;
        RedirectDrive(M, R);
        TestTrue(TEXT("No full rollout leaves a clear lateral step"),
                 FMath::Abs(N.Target.Y - H.P.Y) > M.T.Decision.ArrivalM &&
                 FMath::IsNearlyZero((N.Target - H.P) | H.Face) && !BlockedDrive(R, N.Target));
    }
    return true;
}

// Critic ce81e87b, seed 404, trip 19. Frame 45504 is Luana's pass
// arriving after Afterburn. Frame 45628 is the last downhill step, before
// Ji-yeon stopped for the jumper. Test each decision independently.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAdvantageAfterburnCatchTest, "T3.Policy.Advantage.AfterburnCatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAdvantageAfterburnCatchTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Lineup[] = {"ishani_menon", "mina_takahashi", "sina_taufa",
                            "ji_yeon_park", "amara_okafor", "luana_ferraz"};
    struct FPose { V2 Position, Velocity, Face; float Fuel; int Mark; };
    const FPose Frames[][6] = {
        {
            {{6.413006, 1.400811}, {-2.618895, -.955443}, {-.90698, -.42117}, .00944f, 3},
            {{2.339684, .686253}, {-1.172575, -1.055025}, {-.82692, -.56232}, 5.99865f, 5},
            {{1.174258, -.832409}, {.785432, 2.407999}, {-.88887, -.45817}, .00069f, 4},
            {{-3.136257, -3.010188}, {-.448242, -.182011}, {-.92570, .37826}, .03722f, 0},
            {{3.742471, .648612}, {-3.560100, -1.729926}, {-.99895, -.04586}, .01330f, 2},
            {{1.623036, .674582}, {.026270, .001119}, {-.87182, -.48983}, 4.60559f, 1}
        },
        {
            {{5.818877, 1.194744}, {-3.240093, -1.094315}, {-.91786, -.39690}, .00944f, 3},
            {{1.878319, .219787}, {-1.172575, -1.055025}, {-.82692, -.56232}, 12.44025f, 5},
            {{1.082415, -.276880}, {-.747080, 3.106058}, {-.87431, -.48536}, .04930f, 4},
            {{-3.543585, -2.846925}, {-2.977004, 1.218344}, {-.92549, .37876}, .01194f, 0},
            {{3.047002, .294771}, {-2.815370, -1.479773}, {-.99976, -.02208}, .03886f, 2},
            {{1.052249, .880056}, {-3.319857, 1.313000}, {-.99714, -.07555}, .02836f, 1}
        }
    };
    constexpr int I = 3;
    for (int Frame : {0, 1})
    {
        FMatch M;
        M.Start(0, 404, Lineup, 180, false, TEXT("Solstice"), 3);
        M.ConfigureQuickMatch();
        M.Gain(5);
        M.Id = 19;
        M.Selected = 1;
        M.Score[0] = 8;
        M.Score[1] = 13;
        M.Live = Frame ? 162.124695f : 161.695251f;
        M.Time = 180 - M.Live;
        M.Clock = Frame ? 14.67f : 15.10f;
        M.ControlAt = M.Transition = M.Live - (M.T.Possession - M.Clock);
        M.Phase = EPlay::Pass;
        M.PassReceiver = I;
        M.Gain(I);
        if (Frame)
        {
            M.ThreatState = {};
            M.Dribbling = true;
            M.A[I].Caught = M.Live - 161.695251f;
            M.A[I].Exposed = 0;
        }
        for (int J : M.Players())
        {
            auto &P = M.A[J];
            const auto &Pose = Frames[Frame][J];
            P.Prev = P.P = Pose.Position;
            P.Face = Pose.Face;
            P.Velocity = Pose.Velocity;
            P.Fuel = Pose.Fuel;
            P.Mark = Pose.Mark;
            // This late possession replays empty meters after the first use.
            M.Economy.Uses[J][true] = 1;
            P.Meter = 0;
        }
        M.Ball = M.A[I].P;
        const auto &H = M.A[I];
        const V2 Rim = M.Rim(1);
        const double Start = Gap(H.P, Rim);
        const float Dt = 1.f / M.T.Verification.SimulationHz;
        float Stopped = 0;
        double FirstStep = 0;
        FCommands Chase;
        Chase.Move = {-.64, -.58};
        for (int Tick = 0; Tick < 4 * M.T.Verification.SimulationHz && M.Owner == I && M.Phase == EPlay::Carry; ++Tick)
        {
            Chase.Turbo = Frame || Tick * Dt >= .43f;
            const V2 Before = H.P;
            M.Step(Dt, Chase);
            if (Tick * Dt < .5f)
                FirstStep = Start - Gap(H.P, Rim);
            if (H.Free() && Gap(H.P, Rim) > M.T.DunkRadius &&
                Gap(Before, H.P) < M.T.DriveSpeed * Dt)
                Stopped += Dt;
        }
        UE_LOG(LogTemp, Display, TEXT("ADV AFTERBURN frame=%d start=%.3f progress=%.3f stopped=%.3f end=%.3f phase=%d kind=%d"),
            Frame ? 45628 : 45504, Start, FirstStep, Stopped, Gap(H.P, Rim), int(M.Phase), int(H.Finish));
        TestTrue(TEXT("Keep advancing after the catch"), FirstStep >= .5 && Stopped < .25f);
        TestTrue(TEXT("Finish at the rim before the chasers arrive"), M.Owner == I &&
            (M.Phase == EPlay::Dunk || (M.Phase == EPlay::Shot && H.Finish == EFinish::Lay)));
    }
    return true;
}

// Critic 8372910e, seed 73, race7 trip 17, frame 17242. The weak-side
// chaser projects ahead along the diagonal to the rim, 6.63 m behind on X.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAdvantageWideCatchTest, "T3.Policy.Advantage.WideCatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAdvantageWideCatchTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Draft[] = {"ishani_menon", "mina_takahashi", "sina_taufa",
                           "luana_ferraz", "amara_okafor", "ji_yeon_park"};
    struct FPose { V2 Position, Velocity, Face; float Fuel; bool Sprinting; };
    const FPose Catch[] = {
        {{2.411548, .347990}, {0, 0}, {-.88289, -.46958}, 100.f, false},
        {{-.243960, 5.315685}, {-6.210028, -.753569}, {-.55654, -.83082}, 64.74889f, true},
        {{4.198139, -.207716}, {-4.682198, -1.329157}, {-.92992, -.36775}, 64.74889f, true},
        {{1.910192, 3.462667}, {0, 0}, {-.96321, -.26875}, 100.f, false},
        {{-6.318438, 4.890066}, {-2.502101, 1.374099}, {-.65097, -.75910}, 75.07508f, false},
        {{-6.877616, -4.601623}, {0, 0}, {-.61854, .78575}, 75.07508f, false}
    };
    for (int Human : {0, 1})
    for (bool Charged : {false, true})
    {
        auto Slot = [Human](int J) { return (J + 3 * Human) % 6; };
        auto Mirror = [Human](V2 V) { return Human ? -V : V; };
        const int I = Slot(5), Side = 1 - Human;
        FName Lineup[6];
        for (int J = 0; J < 6; ++J)
            Lineup[Slot(J)] = Draft[J];
        FMatch M;
        M.Start(Human, 73, Lineup, 180, false, TEXT("Solstice"), 3);
        M.ConfigureQuickMatch();
        M.Gain(Slot(3));
        M.Id = 17;
        M.Selected = Slot(0);
        M.Score[Human] = 0;
        M.Score[Side] = 16;
        M.Live = 58.246658f;
        M.Time = 180 - M.Live;
        M.Clock = M.T.Possession - 1.928673f;
        M.ControlAt = M.Transition = M.Live - 1.928673f;
        M.Phase = EPlay::Pass;
        M.PassReceiver = I;
        M.Gain(I);
        M.Economy.Power[Side] = Charged ? 2 * M.ChargeRules().Signature.Cost : 0;
        for (int J : M.Players())
        {
            auto &P = M.A[Slot(J)];
            const auto &Pose = Catch[J];
            P.Prev = P.P = Mirror(Pose.Position);
            P.Face = Mirror(Pose.Face);
            P.Velocity = Mirror(Pose.Velocity);
            P.Fuel = Pose.Fuel;
            P.Sprinting = Pose.Sprinting;
            P.Mark = Slot((J + 3) % 6);
            // Reproduce the recorded charge split without fresh first-use awards.
            M.Economy.Uses[Slot(J)][true] = 1;
            P.Meter = Charged && J >= 3 ? M.ChargeCost(Slot(J), true) : 0;
            P.Used = -1;
        }
        const auto &H = M.A[I];
        M.Ball = H.P;
        const V2 Rim = M.Rim(Side);
        auto &Guard = M.A[Slot(1)];
        const V2 Trail = Guard.P;
        Guard.P = (H.P + Rim) * .5;
        TestFalse(TEXT("Help in the lane can still contest"), M.Breakaway(I));
        Guard.P = H.P + (H.P - Rim).GetSafeNormal() * (.9 * M.T.OpenGap);
        TestFalse(TEXT("A close chaser can still contest"), M.Breakaway(I));
        Guard.P = Trail;
        TestTrue(TEXT("A distant weak-side chaser cannot contest"), M.Breakaway(I));

        const double Start = Gap(H.P, Rim);
        const float Dt = 1.f / M.T.Verification.SimulationHz;
        double Best = Start, Retreat = 0, FirstStep = 0;
        float Stopped = 0;
        for (int Tick = 0; Tick < 3 * M.T.Verification.SimulationHz && M.Owner == I && M.Phase == EPlay::Carry; ++Tick)
        {
            const double Before = Gap(H.P, Rim);
            M.Step(Dt, {});
            if (!Tick)
                TestTrue(TEXT("Rip on the catch before the next handler read"), M.ThreatState.Move == TripleThreat::EMove::Rip);
            const double Range = Gap(H.P, Rim);
            if (Tick * Dt < .5f)
                FirstStep = Start - Range;
            if (M.Phase != EPlay::Carry)
                break;
            Best = FMath::Min(Best, Range);
            Retreat = FMath::Max(Retreat, Range - Best);
            if (Range > M.T.DunkRadius && Before - Range < M.T.DriveSpeed * Dt)
                Stopped += Dt;
        }
        UE_LOG(LogTemp, Display, TEXT("ADV WIDE side=%d charged=%d progress=%.3f stopped=%.3f retreat=%.3f end=%.3f owner=%d phase=%d kind=%d"),
            Side, int(Charged), FirstStep, Stopped, Retreat, Gap(H.P, Rim), M.Owner, int(M.Phase), int(H.Finish));
        TestTrue(TEXT("Drive immediately and sustain the attack"), FirstStep >= .5 && Stopped < .25f);
        TestTrue(TEXT("No step back on the open catch"), Retreat <= M.T.Decision.ArrivalM);
        TestTrue(TEXT("Finish before the defense recovers"), M.Owner == I &&
            (M.Phase == EPlay::Dunk || (M.Phase == EPlay::Shot && H.Finish == EFinish::Lay)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCornerReadTest, "T3.Policy.Advantage.CornerExit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCornerReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Team : {0, 1})
    for (double Side : {-1., 1.})
    {
        FMatch M;
        const V2 Out(0, Side);
        auto Reset = [&]()
        {
            AdvantageCourt(M, 3, Team);
            const int I = M.Owner;
            auto &H = M.A[I];
            auto &Q = M.A[H.Mark];
            const V2 Hoop = M.Rim(Team);
            H.Prev = H.P = M.Ball = Hoop - Unit(Hoop) * 2.2 + Out * (M.T.Width * .5 - .85);
            H.Caught = 1.65f;
            H.Velocity = Unit(Hoop) * 2.5;
            H.Face = Unit(Hoop - H.P);
            H.LastCross = M.Live;
            M.Data[I].Handle = 55;
            Q.Prev = Q.P = H.P - Out * 1.05;
            Q.Stance = 1;
            Q.Face = Unit(H.P - Q.P);
            M.Clock = 4;
            for (int K : M.Teammates(I)) M.A[K].Down = 2;
        };
        Reset();
        const int I = M.Owner, J = M.A[I].Mark, Wing = I + 1;
        const V2 Hoop = M.Rim(Team), Front = Unit(Hoop);
        auto Read = [&](int Slot)
        {
            M.Decide(Slot, M, 1.f / M.T.Decision.Hz);
            return M.Plans[Slot].Target - M.A[I].P;
        };
        const V2 Retreat = Read(I);
        TestTrue(TEXT("One guard sealing the middle is enough to turn up the wing"),
            (Retreat | Front) < -1 && (Retreat | Out) < M.T.Decision.ArrivalM && !M.Plans[I].Edge.Shoot);

        Reset();
        auto &H = M.A[I];
        auto &Q = M.A[J];
        Q.Prev = Q.P = H.P - Out * 1.3 + Front * .35;
        Q.Face = Unit(H.P - Q.P);
        H.Velocity = {};
        TestTrue(TEXT("Use the inside diagonal when the hip opens"), (Read(I) | Out) < -1);

        Reset();
        Q.Prev = Q.P = H.P + Out * .7 - Front;
        Q.Face = Unit(H.P - Q.P);
        const V2 Drive = Read(I);
        TestTrue(TEXT("Keep driving past a trailing guard"), (Drive | Front) > 0 && (Drive | Out) < -1);

        Reset();
        auto &A = M.A[Wing];
        A.Down = 0;
        A.Prev = A.P = Hoop - Front * 5. + Out * 1.5;
        const V2 Show = Read(Wing);
        TestTrue(TEXT("A free teammate offers a return pass above the ball"),
            (Show | Front) < -M.T.Pass.OpenM && (Show | Out) < 0 && M.Plans[Wing].Run);

        Reset();
        A.Down = 0;
        A.Prev = A.P = Hoop - Front * 5. + Out * 1.5;
        M.Audit.Set.Trip = M.Id;
        M.Audit.Set.Manual = true;
        const V2 Scripted = Read(Wing);
        TestTrue(TEXT("A manual call keeps its spacing"), Gap(Scripted, Show) > M.T.Decision.ArrivalM);

        Reset();
        A.Down = 0;
        A.Prev = A.P = Hoop - Front * 5. + Out * 4.75;
        A.Face = Unit(H.P - A.P);
        Read(I);
        TestTrue(TEXT("Throw to the safe outlet"), M.Plans[I].Edge.Pass && M.Plans[I].Edge.PassTarget == Wing);

        Reset();
        auto &Fall = M.A[J + 1];
        Fall.Prev = Fall.P = H.P + Front * .9;
        Fall.Down = 2;
        TestTrue(TEXT("A fallen defender cannot hide the guard sealing the lane"), (Read(I) | Front) < -1);

        Reset();
        A.Down = 0;
        A.Prev = A.P = Hoop - Front * 5. + Out * 1.5;
        auto &Cutter = M.A[I + 2];
        Cutter.Down = 0;
        Cutter.Prev = Cutter.P = Hoop - Front * 5. + Out * 4.5;
        Cutter.Cut = 1;
        FMatch Seen = M;
        Seen.A[I + 2].Cut = 0;
        Seen.A[J].P = H.P - Front * 3.;
        M.Decide(Wing, Seen, 1.f / M.T.Decision.Hz);
        TestTrue(TEXT("Do not react to pressure before it is visible"), Gap(M.Plans[Wing].Target - H.P, Show) > M.T.Decision.ArrivalM);
        Seen.A[J].P = Q.P;
        M.Decide(Wing, Seen, 1.f / M.T.Decision.Hz);
        TestTrue(TEXT("The assigned cutter leaves the outlet to the other wing"),
            Gap(M.Plans[Wing].Target - H.P, Show) < M.T.Decision.ArrivalM);

        Reset();
        M.Clock = .36f;
        Read(I);
        TestTrue(TEXT("Get a shot away at the horn"), M.Plans[I].Edge.Shoot);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClearDriveReadTest, "T3.Policy.Advantage.ClearDrive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FClearDriveReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    for (double Wing : {-1., 1.})
    {
        FMatch M;
        AdvantageCourt(M, 3, Side);
        const int I = M.Owner, J = M.First(1 - Side);
        const V2 Hoop = M.Rim(Side), In = Unit(Hoop), Out(0, Wing);
        auto At = [&](int Slot, V2 Spot, V2 V = V2{})
        {
            auto &P = M.A[Slot];
            P.P = P.Prev = Spot;
            P.Velocity = V;
            if (Slot == I)
            {
                P.Caught = 4.f;
                P.Face = Unit(Hoop - Spot);
                M.Ball = Spot;
            }
        };
        auto Read = [&]() { M.Decide(I, M, 1.f / M.T.Decision.Hz); };

        // After a high screen the roller is in range but the passer is
        // outside the arc. Neither shot nor the lob is available.
        M.Data[I].Id = "tala_dizon";
        M.Data[I].StarArchetype = "Scorer";
        M.Data[I].Range = 45;
        At(I, Hoop - In * 7.6 + Out * 1.7, In * 1.2 + Out * 2.7);
        At(I + 1, Hoop - In * 6.4 - Out * .4);
        At(I + 2, Hoop - In * 2 - Out * 6.3);
        At(J, Hoop - In * 6.55 + Out * .42);
        At(J + 1, Hoop - In * 5.2 - Out * .5);
        At(J + 2, Hoop - In * 5.8 - Out * 1.8);
        const FPlanRead High(M, I);
        auto Preview = M.Audit;
        TestTrue(TEXT("Unavailable finishes and lob"), High.BestShot().Utility < 0 &&
            High.BestShot(true).Utility < 0 && OopValue(High, Preview, I + 1) < 0);
        Attack(M, High);
        TestFalse(TEXT("A low lob preference cannot revive an unavailable lob"), M.Plans[I].Edge.Lob ||
            (M.Plans[I].Edge.Pass && M.Plans[I].Edge.PassTarget == I + 1));

        // A trailing guard and a defender well to the side of the drive
        // are both close enough to trigger the old two-body outlet.
        AdvantageCourt(M, 3, Side);
        const V2 Start = Hoop - In * 2.53 + Out * 2.44;
        const V2 Way = Unit(Hoop - Start);
        const V2 Cross = Out * (Way | In) - In * (Way | Out);
        At(I, Start, In * 1.89 - Out * .54);
        At(J, Start - Way * 2.265 - Cross * 1.532, Way * 1.013 + Cross * 2.321);
        At(J + 1, Start + Way * 1.073 - Cross * 3.18, Way * 2.557 + Cross * 3.136);
        At(J + 2, Start + Way * 3.355 - Cross * 3.55, Way * .453 + Cross * 1.957);
        M.Data[I + 1].Id = "amara_okafor";
        M.Data[I + 1].Range = 40;
        At(I + 1, Hoop - In * 5.7);
        At(I + 2, Hoop - In * 1.7 - Out * 6.75);
        M.A[I + 2].Down = 2;
        M.Clock = 7;
        M.Passer = I + 1;
        const FPlanRead Lane(M, I);
        TestTrue(TEXT("Drive just outside gather range is clear despite two nearby defenders"),
            Gap(Start, Hoop) > M.T.DunkRadius && Driving(M) && ClearRimRun(Lane));
        const auto Reset = Lane.DeliveryTo(I + 1);
        TestTrue(TEXT("The screener is available but has no immediate shot"),
            Reset.Open && !Reset.OpenPoints);
        Read();
        const auto &N = M.Plans[I];
        TestTrue(TEXT("Continue instead of passing back to the screener"),
            !N.Edge.Pass && N.Run && N.Urgent && N.Target == Hoop);
        // A safe catch and release remains a scoring pass.
        {
            FMatch Open = M;
            Open.Plans[I] = {};
            Open.Live += .25f;
            Open.Data[I + 1].Range = 98;
            Open.Data[I + 1].Id = "kira";
            Open.Data[I + 1].StarArchetype = "Sharpshooter";
            Open.A[I + 1].P = Open.A[I + 1].Prev = Hoop - In * 4.5 + Out * 5.7;
            const auto Feed = FPlanRead(Open, I).DeliveryTo(I + 1);
            Open.Decide(I, Open, 1.f / Open.T.Decision.Hz);
            TestTrue(TEXT("Keep an open shooting window"), Feed.OpenPoints == 3 &&
                Open.Plans[I].Edge.Pass && Open.Plans[I].Edge.PassTarget == I + 1);
        }
        // A true post seal is an advantage even without a catch-and-shoot grade.
        {
            FMatch Post = M;
            Post.Plans[I] = {};
            Post.Live += .25f;
            auto &H = Post.A[I];
            H.P = H.Prev = Post.Ball = Hoop - In * 6.;
            H.Face = In;
            H.Velocity = In * 3.;
            auto &Roll = Post.A[I + 1];
            Roll.Route = ERoute::PostSeal;
            Roll.RouteTime = 1;
            Roll.P = Roll.Prev = Hoop - In * 1.9 + Out * 2.;
            Post.Passer = -1;
            for (int K : Post.RivalOrder(I))
            {
                Post.A[K].P = Post.A[K].Prev = H.P - In * 3. + Out * (K == J ? 2.5 : -2.5);
                Post.A[K].Velocity = {};
            }
            auto &Mark = Post.A[Roll.Mark];
            Mark.P = Mark.Prev = Roll.P + Unit(Roll.P - H.P) * 1.5;
            const FPlanRead Entry(Post, I);
            const auto Feed = Entry.DeliveryTo(I + 1);
            Post.Decide(I, Post, 1.f / Post.T.Decision.Hz);
            TestTrue(TEXT("Open stride and a guarded receiver with inside position"),
                ClearRimRun(Entry) && Feed.ExchangeLane && Feed.Value >= 0 && !Feed.Open && !Feed.OpenPoints);
            TestTrue(TEXT("Preserve the forward entry pass to a seal"),
                Post.Plans[I].Edge.Pass && Post.Plans[I].Edge.PassTarget == I + 1);
        }
        // A wing defender rotates during the handler's normal movement
        // commitment. Re-read the open catch without waiting out that choice.
        {
            FMatch Turn = M;
            Turn.Live += .25f;
            auto &H = Turn.A[I];
            H.P = H.Prev = Turn.Ball = Hoop - In * 5.9;
            H.Face = In;
            H.Velocity = In * 3.7;
            auto &WingPlayer = Turn.A[I + 1];
            Turn.Data[I + 1].Id = "kira";
            Turn.Data[I + 1].Range = 98;
            Turn.Data[I + 1].StarArchetype = "Sharpshooter";
            WingPlayer.P = WingPlayer.Prev = Hoop - In * 4.5 + Out * 5.7;
            Turn.Passer = -1;
            for (int K : Turn.RivalOrder(I))
            {
                Turn.A[K].P = Turn.A[K].Prev = H.P - In * 2.4 - Out * (K == J ? 0. : 3.);
                Turn.A[K].Velocity = {};
            }
            auto &Helper = Turn.A[J + 1];
            Helper.P = Helper.Prev = WingPlayer.P - Out;
            auto &Plan = Turn.Plans[I];
            Plan.ChoiceRoute = H.Route;
            Plan.ChoiceMark = H.Mark;
            Plan.ChosenAt = Turn.Live;
            Plan.RimRunUntil = Turn.Live + .25f;
            Turn.Live += .05f;
            TestTrue(TEXT("Keep the stride while the wing is covered"), Turn.ContinueChoice(Turn, I));
            Helper.P = Helper.Prev = H.P - In * 1.8 + Out * 2.;
            TestTrue(TEXT("Keep attacking an open rim when the helper trails"), Turn.ContinueChoice(Turn, I));
            Helper.P = Helper.Prev = H.P + In * 2.3 + Out * .55;
            Helper.Velocity = -Out * 3.;
            auto &Help = Turn.Audit.Help;
            Help.Id = Turn.Id;
            Help.Handler = I;
            Help.Point = J;
            Help.Helper = J + 1;
            Help.Vacated = I + 1;
            Help.Until = Turn.Live + 1;
            auto &Guard = Turn.A[J];
            const V2 Trail = Guard.P;
            Guard.P = Guard.Prev = WingPlayer.P - Out * .7;
            TestTrue(TEXT("A defender covering the vacated wing cancels the window"), Turn.ContinueChoice(Turn, I));
            Guard.P = Guard.Prev = Trail;
            const FPlanRead Rotated(Turn, I);
            const auto Feed = Rotated.DeliveryTo(I + 1);
            TestTrue(TEXT("The helper shuts the lane and exposes the three"), !ClearRimRun(Rotated) &&
                Feed.ExchangeLane && !Feed.Unsafe && Feed.ArcCatch && Feed.KickEV > 0);
            TestFalse(TEXT("Read the kick on the first observation of help"), Turn.ContinueChoice(Turn, I));
            Turn.Decide(I, Turn, 1.f / Turn.T.Decision.Hz);
            TestTrue(TEXT("Pass out to the open shooter after drawing help"),
                Plan.Edge.Pass && Plan.Edge.PassTarget == I + 1);
        }
        M.Live += .05f;
        At(J + 1, Start + Way * 1.4);
        Read();
        TestTrue(TEXT("A rotation inside the lane ends the free run"),
            !ClearRimRun(FPlanRead(M, I)) && N.RimRunUntil <= M.Live);

        // One defender trails a beaten hip. The other is closing from
        // outside. Both trigger the double read before either can stop us.
        AdvantageCourt(M, 3, Side);
        const V2 Cut = Hoop - In * 4.45 - Out * 1.84;
        At(I, Cut, In * 4.33 + Out * 1.07);
        At(I + 1, Hoop - In * 5.9 + Out * 1.2, In * 2.44 + Out * 2.34);
        M.Data[I + 1].Range = 40;
        M.A[I + 2].Down = 2;
        At(J, Cut + In * 1.51 - Out * 1.56, -In * 1.35 + Out * 2.11);
        At(J + 1, Cut - In * 1.97 + Out * .76, In * .14 - Out * 1.44);
        At(J + 2, Cut - In * .8 + Out * .1, In * 2.12 - Out);
        for (int K : M.RivalOrder(I)) M.A[K].Face = Unit(Cut - M.A[K].P);
        const FPlanRead Early(M, I);
        const auto Bail = Early.DeliveryTo(I + 1);
        TestTrue(TEXT("The double has a reset but no body in the lane"), ClearRimRun(Early) &&
            Bail.Open && Bail.ExchangeLane && !Bail.Unsafe && !Bail.OpenPoints);
        Read();
        TestTrue(TEXT("Run through the early double before it closes the lane"),
            !N.Edge.Pass && N.Run && N.Urgent && N.Target == Hoop);
        At(J, Cut + Unit(Hoop - Cut) * 1.05);
        M.Containment.Handler = I;
        M.Containment.Age = 1.f;
        M.Containment.GapS = 0;
        Read();
        TestTrue(TEXT("Pass to the same outlet when the double closes"),
            !ClearRimRun(FPlanRead(M, I)) && N.Edge.Pass && N.Edge.PassTarget == I + 1);
    }
    return true;
}

#endif
