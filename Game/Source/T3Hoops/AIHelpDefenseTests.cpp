#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Scouting.h"
#include "AIAdvantage.h"

// Matched half-court starts. Establish an actual blind screen with G5, then
// let both teams play the entire outgoing possession, including second chances.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHelpPossessions, "T3.Policy.Help.Possessions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHelpPossessions::RunTest(const FString &)
{
    constexpr float Tick = 1.f / 60;
    for (int Size : {2, 3})
    {
        int Trips = 0, Points = 0, Reactive = 0, Clips = 0;
        float Latest = 0, Earliest = UE_BIG_NUMBER;
        int Arrivals = 0, Steps = 0, Over = 0;
        double ArrivalSum = 0, Peak = 0, Excess = 0;
        for (int Seed : {119, 13, 404})
        for (int Team : {0, 1})
        for (bool Shooter : {false, true})
        for (double Side : {-1., 1.})
        {
            FMatch M;
            M.Start(-1, Seed, nullptr, 180, true, FString(), Size);
            M.ConfigureQuickMatch();
            const int H = M.First(Team), D = M.First(1 - Team), S = H + 1;
            M.Gain(H);
            M.Live = 8;
            M.Clock = M.T.Possession - 7;
            const V2 Rim = M.Rim(Team), In = Rim.GetSafeNormal(), Across(0, Side);
            M.Data[H].Range = Shooter ? 95 : 58;
            M.Data[H].Finish = M.Data[H].Power = Shooter ? 58 : 95;
            M.A[H].P = Rim - In * (Shooter ? 6.6 : 5.);
            M.A[D].P = M.A[H].P - In * .35 + Across * 1.1;
            M.A[S].P = M.A[D].P + Across * (M.T.Gap + .01);
            M.A[S].Route = ERoute::Set;
            M.A[S].RouteTime = M.T.Partner.ScreenHoldS;
            M.A[D + 1].P = Rim - In * 3.5 + Across * 2.6;
            if (Size == 3)
            {
                M.A[H + 2].P = Rim - In * 2. - Across * 6.;
                M.A[D + 2].P = Rim - In * 2. - Across * 4.8;
            }
            for (int K = 0; K < Size; ++K)
            {
                M.A[H + K].Mark = D + K;
                M.A[D + K].Mark = H + K;
                M.A[H + K].Face = In;
                M.A[D + K].Face = (M.A[H].P - M.A[D + K].P).GetSafeNormal();
            }
            for (int I : M.Players()) M.A[I].Prev = M.A[I].P;
            M.Ball = M.A[H].P;
            M.Sweep(D, Across * .08, Tick);
            Clips += M.A[D].Bowl.BlindScreen && M.A[D].Stun > 0;
            const int Id = M.Id;
            const float Start = M.Live;
            float Delay = -1;
            bool Arrived = false;
            for (int Frame = 0; Frame < 1800 && M.Id == Id; ++Frame)
            {
                V2 Before[FMatch::MaxPlayers];
                double Cap[FMatch::MaxPlayers], Coasting[FMatch::MaxPlayers];
                float Fuel[FMatch::MaxPlayers];
                for (int J : M.TeamPlayers(1 - Team))
                {
                    Before[J] = M.A[J].P;
                    Cap[J] = M.Speed(J, true);
                    Coasting[J] = FMath::Max(M.Speed(J), M.A[J].Velocity.Size());
                    Fuel[J] = M.A[J].Fuel;
                }
                M.Step(Tick, {});
                if (M.Id != Id || M.Phase != EPlay::Carry || M.Owner != H) continue;
                for (int J : M.TeamPlayers(1 - Team))
                {
                    const auto &P = M.A[J];
                    if (J == D || P.Route != ERoute::Help || !M.Plans[J].Palm) continue;
                    if (Delay < 0) Delay = M.Live - Start;
                    if (!Arrived && HoopsAI::Gap(P.P, M.Plans[J].Target) <= .50)
                    {
                        Arrived = true;
                        ++Arrivals;
                        ArrivalSum += M.Live - Start;
                    }
                    const double Pace = HoopsAI::Gap(P.P, Before[J]) / Tick;
                    // A released sprint can coast only at its incoming speed.
                    if (!P.Sprinting || P.Fuel >= Fuel[J]) Cap[J] = FMath::Min(Cap[J], Coasting[J]);
                    ++Steps;
                    Peak = FMath::Max(Peak, Pace);
                    Excess = FMath::Max(Excess, Pace - Cap[J]);
                    Over += Pace > Cap[J] + .001;
                }
            }
            if (!TestTrue(TEXT("Trip resolves"), M.Id != Id)) continue;
            ++Trips;
            Points += M.Score[Team];
            Reactive += Delay >= .199f && Delay <= .351f;
            Latest = FMath::Max(Latest, Delay);
            if (Delay >= 0) Earliest = FMath::Min(Earliest, Delay);
        }
        UE_LOG(LogTemp, Display, TEXT("HELP RUN size=%d first=%.3f last=%.3f arrivals=%d mean=%.3f peakMps=%.3f steps=%d over=%d excess=%.3f"),
            Size, Earliest, Latest, Arrivals, ArrivalSum / FMath::Max(1, Arrivals), Peak, Steps, Over, Excess);
        UE_LOG(LogTemp, Display, TEXT("HELP TRIAL size=%d trips=%d points=%d clips=%d timely=%d latest=%.3f"),
               Size, Trips, Points, Clips, Reactive, Latest);
        TestEqual(TEXT("All starts are blind screen advantages"), Clips, 24);
        TestEqual(TEXT("React after 200 to 350 ms including perception"), Reactive, Trips);
        TestTrue(TEXT("Measure at least one full closeout"), Arrivals > 0 && Steps > 0);
        TestEqual(TEXT("Every live help step stays within the athlete's sprint cap"), Over, 0);
    }
    return true;
}

namespace HelpTests
{
void Start(FMatch &M, int Size, bool Shooter)
{
    M.Start(-1, 119, nullptr, 180, true, FString(), Size);
    M.Gain(0);
    M.Live = 6;
    M.Data[0].Range = Shooter ? 94 : 67;
    M.Data[0].Finish = 74;
    M.Data[0].Power = 85;
    for (int K = 0; K < Size; ++K)
    {
        M.A[K].Mark = Size + K;
        M.A[Size + K].Mark = K;
        M.A[K].P = M.Rim(0) - V2(6., K == 0 ? 0. : K == 1 ? 4. : -5.);
        M.A[Size + K].P = M.A[K].P + V2(1, 0);
        M.A[Size + K].Face = V2(-1, 0);
    }
    M.A[Size + 1].P = M.A[0].P + V2(1.6, -1.6);
}

void Read(FMatch &M)
{
    HoopsAI::HelpRead(M, M);
    if (M.Audit.Help.Pending >= 0)
    {
        M.Live = M.Audit.Help.LeaveAt;
        HoopsAI::HelpRead(M, M);
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHelpRun, "T3.Policy.Help.VisibleRun",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHelpRun::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (int IQ : {50, 100})
    for (bool Fuel : {false, true})
    {
        FMatch M;
        HelpTests::Start(M, Size, true);
        const int J = Size + 1;
        if (Size == 3) M.A[Size + 2].Lock = 1;
        M.Data[J].Steal = IQ;
        M.ThreatState.Bit = true;
        M.ThreatState.Mark = Size;
        auto &P = M.A[J];
        P.P = M.A[0].P + V2(0, -5);
        P.Face = V2(0, -1);
        P.Fuel = Fuel ? M.T.MaxTurbo : 0;
        M.Audit.SampleAge = M.T.Decision.PerceptionS;
        HelpRead(M, M);
        const float Leave = M.Audit.Help.LeaveAt;
        TestTrue(TEXT("Defensive IQ shortens the full reaction, including perception"),
            FMath::IsNearlyEqual(Leave - M.Live + M.Audit.SampleAge, IQ == 100 ? .20f : .30f, .001f));
        M.Live = Leave - .001f;
        HelpRead(M, M);
        Guard(M, FPlanRead(M, J), .05f);
        TestTrue(TEXT("Stay on the mark through the last pending decision"),
            M.Audit.Help.Pending == J && M.Audit.Help.Helper < 0 && M.Audit.Help.Vacated < 0 &&
            P.Mark == 1 && P.Route == ERoute::Deny && !M.Plans[J].Urgent);
        FMatch Kick = M;
        Kick.Phase = EPlay::Pass;
        Kick.PassReceiver = 1;
        HelpRead(Kick, Kick);
        TestTrue(TEXT("A pass cancels queued help"), Kick.Audit.Help.Pending < 0 && Kick.Audit.Help.Helper < 0);

        M.Live = Leave;
        HelpRead(M, M);
        auto &N = M.Plans[J];
        N = {};
        N.Id = M.Id;
        N.Selected = M.Selected;
        N.Phase = M.Phase;
        N.Owner = M.Owner;
        if (!TestTrue(TEXT("Release after the read"), GuardHelp(M, M, J))) return false;
        constexpr float Dt = 1.f / 60;
        TestTrue(TEXT("Pivot before driving backwards"), M.Steer(J, Dt).Move.IsNearlyZero());
        bool Ran = false;
        for (int K = 0; K < 120 && Gap(P.P, N.Target) > .5; ++K)
        {
            const V2 Start = P.P, Facing = P.Face, Previous = P.Velocity;
            const float Tank = P.Fuel;
            M.Turn(P, N.Target, Dt);
            const auto C = M.Steer(J, Dt);
            M.Act(J, C, Dt);
            const bool Paid = P.Fuel < Tank;
            Ran |= Paid;
            TestTrue(TEXT("Only paid sprint strides"), P.Sprinting == Paid);
            const double Cap = FMath::Max(Previous.Size(), M.Speed(J, Paid));
            TestTrue(TEXT("No extra displacement beyond the shared motor"),
                Gap(Start, P.P) <= Cap * Dt + 1.e-5 && Gap(P.P, Start + P.Velocity * Dt) < 1.e-5);
            const auto &Rules = M.T.SharedReference;
            TestTrue(TEXT("Body yaw respects turn rate"), (Facing | P.Face) + 1.e-5 >=
                FMath::Cos(FMath::DegreesToRadians(Rules.MovementTurnDegPerS * Dt)));
            TestTrue(TEXT("Only normal acceleration and braking"),
                Gap(P.Velocity, M.Motor(J, Previous, C.Move * M.Speed(J, Paid), Dt)) < 1.e-5);
        }
        TestTrue(TEXT("Reach the shoulder with or without fuel"), Gap(P.P, N.Target) <= .5 && Ran == Fuel);
        M.BowlThrough(0, J, V2(1, 0), M.Speed(0));
        TestTrue(TEXT("Collision cancels help before the first forced step"),
            P.Bowl.StumbleSpan > 0 && P.Route == ERoute::Recover && !GuardHelp(M, M, J));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHelpRotations, "T3.Policy.Help.RotateAndRelease",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHelpRotations::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (bool Shooter : {false, true})
    for (int Cause = 0; Cause < 7; ++Cause)
    {
        FMatch M;
        HelpTests::Start(M, Size, Shooter);
        auto &D = M.A[Size];
        switch (Cause)
        {
        case 0: D.NormalJump = true; D.Air = .2f; break;
        case 1: D.Broken = true; break;
        case 2:
        case 3:
            D.Bowl.ScreenId = M.Id;
            D.Bowl.ScreenLeft = .5f;
            D.Bowl.ScreenBy = 1;
            D.Bowl.ScreenResult = Cause == 2 ? EScreenResult::Caught : EScreenResult::LaidOut;
            break;
        case 4: D.Bowl.StumbleSpan = .4f; break;
        case 5: D.P = M.A[0].P - V2(.7, 0); M.A[0].Velocity = V2(M.T.DriveSpeed + 1, 0); break;
        case 6: M.ThreatState.Bit = true; M.ThreatState.Mark = Size; break;
        }
        HelpTests::Read(M);
        const auto Read = M.Audit.Help;
        if (!TestTrue(TEXT("One teammate takes the ball"), Read.Helper > Size && Read.Helper == M.A[0].Mark))
            return false;
        TestTrue(TEXT("Vacated mark visible to shared offense"), Read.Vacated == Read.Helper - Size &&
            Advantage(M, 0).Receiver == Read.Vacated);
        for (int J : M.Opponents(0))
        {
            Guard(M, FPlanRead(M, J), .05f);
            TestEqual(TEXT("Exactly one helper"), M.A[J].Route == ERoute::Help, J == Read.Helper);
            TestEqual(TEXT("Reciprocal marks"), M.A[M.A[J].Mark].Mark, J);
        }
        const auto &N = M.Plans[Read.Helper];
        TestTrue(TEXT("Contest a shoulder without planting"), N.Palm && N.Urgent && !N.Stance &&
            !N.PressureAssist && LineGap(N.Target, M.A[0].P, M.Rim(0)) >= M.T.Gap);
        TestTrue(TEXT("Show on pull-up or concede jumper to defend rim"), Read.Up == Shooter &&
            Gap(N.Target, Shooter ? M.A[0].P : M.Rim(0)) < M.T.HandRange);
        const int Rotate = M.A[Read.Vacated].Mark;
        TestTrue(TEXT("Second rotation covers the vacated assignment"), Size == 2 ?
            Rotate == Size : Rotate == Read.Third && Rotate != Size && Rotate != Read.Helper);
        M.Phase = EPlay::Pass;
        M.Goal = M.A[Read.Vacated].P;
        M.PassReceiver = Read.Vacated;
        M.Duration = .4f;
        M.Elapsed = .399f;
        HelpTests::Read(M);
        for (int J : M.Opponents(0))
        {
            Guard(M, FPlanRead(M, J), .05f);
            TestTrue(TEXT("Kick-out releases every helper"), M.A[J].Route == ERoute::Closeout &&
                M.Audit.Help.Helper < 0 && M.Plans[J].Palm);
        }
        TestTrue(TEXT("Close out to shooter"), M.Plans[Rotate].Urgent &&
            Gap(M.Plans[Rotate].Target, M.Goal) <= M.T.Defense.CloseoutGapM + .001);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHelpStayHome, "T3.Policy.Help.StayHome",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHelpStayHome::RunTest(const FString &)
{
    for (int Size : {2, 3})
    {
        FMatch M;
        HelpTests::Start(M, Size, true);
        HelpTests::Read(M);
        TestTrue(TEXT("No early double"), M.Audit.Help.Helper < 0 && M.A[0].Mark == Size);
        auto &D = M.A[Size];
        D.P = M.A[0].P + V2(.9, 0);
        D.GuardState.Handler = 0;
        D.Stance = M.T.PlantTime;
        M.ThreatState.Bit = true;
        M.ThreatState.Mark = Size;
        HelpTests::Read(M);
        TestTrue(TEXT("Recovered containment supersedes stale bite"), M.IsContained(0) && M.Audit.Help.Helper < 0);
        D.Stance = 0;
        HelpTests::Read(M);
        TestTrue(TEXT("Attached lockdown keeps help home"), M.IsLockedDown(Size) && M.Audit.Help.Helper < 0);
        D.GuardState.Handler = -1;
        M.Selected = Size + 1;
        if (Size == 3) M.A[Size + 2].Lock = .4f;
        HelpTests::Read(M);
        TestTrue(TEXT("Do not take over a human or a locked teammate"), M.Audit.Help.Helper < 0);
        M.Selected = -1;
        auto &Rotator = M.A[Size + 1];
        Rotator.P = M.A[0].P + V2(4, -5);
        HelpTests::Read(M);
        TestTrue(TEXT("Start closing without a cross-court trade"), M.Audit.Help.Helper == Size + 1 &&
            HoopsAI::GuardHelp(M, M, Size + 1) && M.A[0].Mark == Size &&
            M.Audit.Help.Vacated < 0 && HoopsAI::Advantage(M, 0).Receiver < 0);
        M.Live += .05f;
        Rotator.P = M.A[0].P + V2(1, -1);
        HelpTests::Read(M);
        TestTrue(TEXT("Trade in closeout range"), M.A[0].Mark == Size + 1 && M.Audit.Help.Vacated == 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHelpScreenRead, "T3.Policy.Help.BlindAndCalled",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHelpScreenRead::RunTest(const FString &)
{
    using namespace HoopsAI;
    int Blind = 0, Clips = 0;
    for (int Size : {2, 3})
    for (bool Shooter : {false, true})
    for (int Angle : {60, 61, 90, 180})
    for (int Call : {0, 1, 2, 3})
    {
        FMatch M;
        HelpTests::Start(M, Size, Shooter);
        auto &D = M.A[Size], &S = M.A[1], &Q = M.A[Size + 1];
        const V2 Path = D.Face.GetRotated(Angle);
        S.P = D.P + Path * (M.T.Gap + .01);
        S.Route = ERoute::Set;
        S.RouteTime = M.T.Partner.ScreenHoldS;
        S.Stationary = 1.f;
        Q.P = S.P + V2(0, Call == 2 ? 4.01 : 4.);
        Q.Face = V2(0, Call == 0 ? 1 : -1);
        if (Call == 3) Q.Stun = Q.Lock = .2f;
        HelpTests::Read(M);
        const bool Aware = Angle <= 60;
        const auto &Read = M.Audit.Help;
        TestTrue(TEXT("Only the aware screener mark calls"), Read.Called == (Call == 1) && Read.Aware == Aware);
        TestEqual(TEXT("Visible helper can anticipate even outside call radius"), Read.Helper >= 0, Call == 1 || Call == 2);
        auto &N = M.Plans[Size];
        N.Id = M.Id;
        N.Phase = M.Phase;
        N.Owner = M.Owner;
        N.Target = D.P + Path * 2.;
        N.Seen[0] = S;
        TestEqual(TEXT("Pre-commit only on personal sight"), GuardHelp(M, M, Size), Aware);
        const auto C = M.Steer(Size, 1.f / 60);
        TestTrue(TEXT("Hold call and shoulder through command consumption"), C.ScreenCalled == (Call == 1) &&
            C.GoUnder == (Aware && !Shooter));
        if (Aware) continue;
        ++Blind;
        D.Bowl.ScreenCalled = C.ScreenCalled;
        D.Bowl.GoUnder = C.GoUnder;
        M.Sweep(Size, C.Move * .08, 1.f / 60);
        Clips += D.Bowl.BlindScreen && D.Stun > 0;
    }
    UE_LOG(LogTemp, Display, TEXT("HELP BLIND approaches=%d clipped=%d"), Blind, Clips);
    TestTrue(TEXT("Blind pursuit reaches the screen"), Blind > 0 && Clips >= .7 * Blind);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHelpApproach, "T3.Policy.Help.ApproachingPick",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHelpApproach::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    for (bool Shooter : {false, true})
    for (bool Human : {false, true})
    {
        FMatch M;
        HelpTests::Start(M, Size, Shooter);
        if (Human) M.Selected = 1;
        auto &D = M.A[Size], &S = M.A[1], &Q = M.A[Size + 1];
        const V2 Side(0, 1);
        S.P = D.P + Side * (M.T.Defense.SwitchM + M.T.Decision.ArrivalM);
        S.Velocity = -Side * M.Speed(1, true);
        Q.P = D.P + Side;
        Q.Face = Side;
        HelpTests::Read(M);
        if (Human)
        {
            TestTrue(TEXT("A moving human has not declared a pick"), M.Audit.Help.Screen < 0 &&
                !M.Audit.Help.Called && !GuardHelp(M,M,Size));
            S.P = D.P + Side * (M.T.Defense.SwitchM - M.T.Decision.ArrivalM);
            S.Velocity = {};
            S.Stance = M.T.Partner.SetFeetS;
            S.Stationary = 1.f;
            S.Brace = true;
            HelpTests::Read(M);
        }
        const auto Read = M.Audit.Help;
        TestTrue(TEXT("A warning does not reveal an unseen pick"), Read.Called && !Read.Aware &&
            Read.Screen == 1 && Read.Helper == Size + 1 && Read.Up == Shooter);
        TestTrue(TEXT("A show cannot vacate the roller or trade marks"), !Read.Switched &&
            Read.Vacated < 0 && M.A[0].Mark == Size && Advantage(M, 0).Receiver < 0);
        TestFalse(TEXT("No early navigation from the warning"), GuardHelp(M,M,Size));
        TestTrue(TEXT("Show high or protect the rim during approach"), GuardHelp(M,M,Size+1) &&
            Gap(M.Plans[Size+1].Target, Shooter ? M.A[0].P : M.Rim(0)) < M.T.HandRange);
        const V2 Near = Q.P;
        Q.P = S.P - Side * (M.BowlRules.CallRangeM + M.T.Decision.ArrivalM);
        HelpTests::Read(M);
        TestTrue(TEXT("A distant helper can see and show but cannot warn the blind point"),
            GuardHelp(M, M, Size + 1) && !M.Audit.Help.Called && !M.Audit.Help.Aware &&
            !GuardHelp(M, M, Size) && !M.Audit.Help.Switched);
        auto &Plan = M.Plans[Size];
        Plan.Id = M.Id;
        Plan.Owner = M.Owner;
        Plan.Selected = M.Selected;
        Plan.Phase = M.Phase;
        Plan.Edge.ScreenCalled = Plan.Edge.GoUnder = true;
        const auto Blind = M.Steer(Size, 1.f / M.T.Verification.SimulationHz);
        TestTrue(TEXT("A previous call cannot leak into blind pursuit"), !Blind.ScreenCalled && !Blind.GoUnder);
        D.Face = Side;
        HelpTests::Read(M);
        TestTrue(TEXT("Point can read the approach independently without a call"),
            !M.Audit.Help.Called && GuardHelp(M, M, Size) &&
            ((M.Plans[Size].Target.X < S.P.X) == Shooter));
        D.Face = V2(-1, 0);
        Q.P = Near;
        if (Human)
        {
            S.Stance = S.Stationary = 0;
            S.Brace = false;
            S.Velocity = -Side * M.Speed(1, true);
        }
        Q.Face = -Side;
        HelpTests::Read(M);
        TestTrue(TEXT("No anticipation through a blind spot"), M.Audit.Help.Screen < 0);
        Q.Face = Side;
        S.Velocity = -S.Velocity;
        HelpTests::Read(M);
        TestTrue(TEXT("An outbound cut is not a pick"), M.Audit.Help.Screen < 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHelpKickRecovery, "T3.Policy.Help.KickRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHelpKickRecovery::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (bool Shooter : {false, true})
    for (int S : {1, 2})
    {
        FMatch M;
        HelpTests::Start(M, 3, Shooter);
        const int Point = M.A[0].Mark, Show = M.A[S].Mark;
        const int Wing = S == 1 ? 2 : 1, Third = M.A[Wing].Mark;
        const V2 Side(0, S == 1 ? -1. : 1.);
        auto &D = M.A[Point];
        auto &Pick = M.A[S];
        D.Face = Side;
        Pick.P = D.P + Side * (M.T.Defense.SwitchM + M.T.Decision.ArrivalM);
        Pick.Velocity = -Side * M.Speed(S, true);
        M.A[Show].P = D.P + Side;
        M.A[Show].Face = Side;
        HelpTests::Read(M);
        TestTrue(TEXT("Show before a visible pick without abandoning the wing"),
            M.Audit.Help.Helper == Show && M.Audit.Help.Vacated < 0 && M.A[Third].Mark == Wing);
        TestTrue(TEXT("Pick defender shows up or drops by handler rating"),
            GuardHelp(M, M, Show) && Gap(M.Plans[Show].Target, Shooter ? M.A[0].P : M.Rim(0)) < M.T.HandRange);
        if (Shooter)
            TestTrue(TEXT("Show level with the shooting shoulder"),
                FMath::IsNearlyEqual(M.Plans[Show].Target.X, M.A[0].P.X));
        TestTrue(TEXT("Point chooses the correct side before contact"), GuardHelp(M, M, Point) &&
            (M.Plans[Point].Target.X < Pick.P.X) == Shooter);

        D.Bowl.ScreenId = M.Id;
        D.Bowl.ScreenLeft = M.T.Partner.HipTimeS;
        D.Bowl.ScreenBy = S;
        D.Bowl.ScreenResult = Shooter ? EScreenResult::Caught : EScreenResult::LaidOut;
        // A closer third defender must not duplicate a show already in progress.
        M.A[Third].P = M.Plans[Show].Target;
        Pick.Velocity = Unit(M.Rim(0) - Pick.P) * M.Speed(S, true);
        HelpTests::Read(M);
        const auto Read = M.Audit.Help;
        TestTrue(TEXT("Showing guard takes ball and point fills the weak side"),
            Read.Helper == Show && Read.Third == Third && M.A[Point].Mark == Wing && M.A[Third].Mark == S);
        TestTrue(TEXT("Third takes the inside shoulder of the roller"), GuardHelp(M, M, Third) &&
            M.A[Third].Route == ERoute::Recover && M.Plans[Third].Palm &&
            Gap(M.Plans[Third].Target, M.Rim(0)) < Gap(Pick.P, M.Rim(0)) &&
            Gap(M.Plans[Third].Target, Pick.P) <= M.T.Defense.MinCushionM + UE_KINDA_SMALL_NUMBER);

        Pick.Velocity = -Pick.Velocity;
        TestTrue(TEXT("Stay inside a fading shooter"), GuardHelp(M, M, Third) &&
            Gap(M.Plans[Third].Target, M.Rim(0)) + M.T.Defense.MinCushionM <=
                Gap(Pick.P, M.Rim(0)) + UE_KINDA_SMALL_NUMBER);
        M.Phase = EPlay::Pass;
        M.PassReceiver = S;
        M.Goal = M.Lead(Pick);
        M.Duration = M.T.Decision.RolloutS;
        M.Elapsed = M.Duration - UE_KINDA_SMALL_NUMBER;
        for (int Tick = 0; Tick < 2; ++Tick)
        {
            // Model the cost matcher choosing the old guard again in flight.
            M.A[Third].Mark = Wing;
            M.A[Wing].Mark = Third;
            M.A[Point].Mark = S;
            M.A[S].Mark = Point;
            HelpTests::Read(M);
            TestTrue(TEXT("Keep one closeout through the flight"), M.Audit.Help.Closeout == Third &&
                M.Audit.Help.Helper < 0 && M.A[S].Mark == Third && M.A[Point].Mark == Wing);
            for (int J : M.Opponents(0))
            {
                Guard(M, FPlanRead(M, J), 1 / M.T.Decision.Hz);
                const auto &N = M.Plans[J];
                TestTrue(TEXT("All defenders recover with hands up"), N.Palm && N.Urgent &&
                    M.A[J].Route == ERoute::Closeout && M.A[M.A[J].Mark].Mark == J);
                if (J != Third)
                    TestTrue(TEXT("Others recover inside their own shooter"),
                        Gap(N.Target, M.Rim(0)) < Gap(M.A[M.A[J].Mark].P, M.Rim(0)));
            }
        }
        M.Owner = S;
        M.Phase = EPlay::Carry;
        D.Bowl = {};
        HelpTests::Read(M);
        TestEqual(TEXT("Catch releases the old closeout"), M.Audit.Help.Closeout, -1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHelpMatchCoverage, "T3.Policy.Help.SharedCoverage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHelpMatchCoverage::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Size : {2, 3})
    {
        FMatch M;
        HelpTests::Start(M, Size, false);
        const int J = Size + 1;
        M.Data[1].Range = 95;
        M.A[J].P = M.A[1].P - V2(4, 0);
        Guard(M, FPlanRead(M, J), .05f);
        const auto &N = M.Plans[J];
        TestTrue(TEXT("Recover to a shooter with a hand up"), M.A[J].Route == ERoute::Recover &&
            N.Urgent && N.Palm && Gap(N.Target, M.A[1].P) <= M.T.Defense.ShooterGapM + .001);
        const double Tight = Gap(N.Target, M.A[1].P);
        M.Data[1].Range = 50;
        Guard(M, FPlanRead(M, J), .05f);
        TestTrue(TEXT("More space to tag a non-shooter"), Gap(N.Target, M.A[1].P) > Tight);

        auto &S = M.A[1];
        S.Route = ERoute::Set;
        S.RouteTime = M.T.Partner.ScreenHoldS;
        S.P = M.A[Size].P + V2(0, 1);
        M.A[J].P = S.P + V2(1, 0);
        M.A[J].Face = V2(-1, 0);
        HelpTests::Read(M);
        TestTrue(TEXT("Warning alone cannot switch a blind point defender"), M.Audit.Help.Called &&
            !M.Audit.Help.Aware && !M.Audit.Help.Switched && M.A[0].Mark == Size);
        M.A[Size].Face = V2(0, 1);
        HelpTests::Read(M);
        TestTrue(TEXT("A nearby aware guard can take the screen switch"), M.Audit.Help.Switched &&
            M.A[0].Mark == J && M.A[Size].Mark == 1);
        M.Live += .05f;
        HelpTests::Read(M);
        TestTrue(TEXT("No immediate switch back"), M.A[0].Mark == J);

        FMatch Drive;
        HelpTests::Start(Drive, Size, false);
        const auto &B = Drive.T.Defense;
        const V2 Rim = Drive.Rim(0);
        Drive.A[0].P = Rim - V2(B.HelpInM, 0);
        Drive.ThreatState.Bit = true;
        Drive.ThreatState.Mark = Size;
        HelpTests::Read(Drive);
        const int First = Drive.Audit.Help.Helper;
        if (!TestTrue(TEXT("First penetration gets help"), Drive.IsPlayer(First) &&
            Drive.Audit.Help.HelpedDrive && Drive.A[0].Mark == First)) return false;
        Drive.Live += B.HelpCooldownS + 1 / Drive.T.Decision.Hz;
        Drive.ThreatState.Mark = First;
        HelpTests::Read(Drive);
        TestTrue(TEXT("Beating the new guard cannot trigger another stunt on the same drive"),
            Drive.Audit.Help.Helper < 0 && Drive.Audit.Help.HelpedDrive && Drive.A[0].Mark == First);
        Drive.ThreatState.Bit = false;
        Drive.A[0].P = Rim - V2(B.HelpInM + B.RecoveredM + 1., 0);
        HelpTests::Read(Drive);
        TestFalse(TEXT("Retreat resets the drive"), Drive.Audit.Help.HelpedDrive);
        Drive.A[0].P = Rim - V2(B.HelpInM, 0);
        Drive.ThreatState.Bit = true;
        HelpTests::Read(Drive);
        TestTrue(TEXT("A new penetration can draw help again"),
            Drive.Audit.Help.HelpedDrive && Drive.IsPlayer(Drive.Audit.Help.Helper));
    }
    return true;
}
#endif
