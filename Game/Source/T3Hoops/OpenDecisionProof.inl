// Included by Strategy.cpp in editor builds only. Report the selected plan,
// never a prediction of which inputs will survive contact or a change of ends.
#include "ShotOpenness.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace HoopsAI::OpenProof
{
static bool Enabled(const FMatch &G)
{
    static const bool Film = FParse::Param(FCommandLine::Get(), TEXT("FullMatchProof"));
    static const bool Scout = FParse::Param(FCommandLine::Get(), TEXT("OpenDecisionProof"));
    return G.TeamSize == 3 && (Film || (G.Harness && Scout));
}

// The band describes an ordinary jumper from the teammate's perceived spot
// now. The delivery forecast separately tests the moving catch and deadline.
static FString Option(const FPlanRead &R, int J, int Slot, int &Flags)
{
    const auto &M = R.M;
    const auto &Q = M.A[J];
    const double Range = Gap(Q.P, R.Hoop);
    const bool Receive = M.CanReceive(J);
    const bool Eligible = Receive && Q.Free() && Range > R.T.Under && Range <= R.T.Shot.OrdinaryThreeMaxM;
    const auto Band = ShotOpenness::Read(M, J, Q.P, EFinish::Jumper).Band;
    const bool Arc = M.BeyondThree(Range, Q.P.Y);
    const auto Feed = Receive ? R.DeliveryTo(J) : FDelivery{};
    const bool Priced = Feed.Value >= 0;
    const bool Safe = Priced && Feed.LiveLane && !Feed.Unsafe && !Feed.Risk;
    Flags = int(Band) | (int(Eligible) << 2) | (int(Safe) << 3) | (int(Feed.LiveLane) << 4) |
        (int(Priced) << 5) | (int(Feed.OpenPoints > 0) << 6) | (int(Arc) << 7);
    return FString::Printf(TEXT(" mate%d=%d band%d=%s eligible%d=%d arc%d=%d range%d=%.3f liveLane%d=%d safe%d=%d priced%d=%d risk%d=%.3f openPts%d=%d spotEV%d=%.3f veto%d=%s exchange%d=%d"),
        Slot,J, Slot,Band == ShotOpenness::EBand::WideOpen ? TEXT("wide") :
        Band == ShotOpenness::EBand::OpenIsh ? TEXT("openish") : TEXT("contested"),
        Slot,int(Eligible), Slot,int(Arc), Slot,Range, Slot,int(Feed.LiveLane), Slot,int(Safe),
        Slot,int(Priced), Slot,Feed.Flight > 0 ? Feed.Risk : -1.f, Slot,Feed.OpenPoints,
        Slot,Feed.Read.SpotEV, Slot,Feed.Read.Reason, Slot,int(Feed.ExchangeLane));
}

static void Report(const FMatch &G, const FPlanRead &R, const FAdvantage &Edge, const TCHAR *Reason)
{
    const auto &M = R.M;
    const auto &N = G.Plans[R.I];
    const auto &C = N.Edge;
    const bool Pass = C.Pass || (C.Special && M.IsTeammate(R.I, C.PassTarget));
    const int To = C.Pass ? M.CommandReceiver(R.I, C) : Pass ? C.PassTarget : -1;
    const bool Press = Pass || C.Shoot || C.Special || C.Ultimate || !C.Flick.IsNearlyZero();
    const bool Advance = Gap(N.Target, R.Hoop) + R.T.Decision.ArrivalM < Gap(R.P.P, R.Hoop);
    const TCHAR *Action = Pass ? TEXT("pass") : C.Shoot ? TEXT("shoot") : C.Ultimate ? TEXT("ultimate") :
        C.Special ? TEXT("special") : !C.Flick.IsNearlyZero() ? TEXT("move") :
        Advance ? TEXT("drive") : TEXT("retain");
    const auto Mates = M.Teammates(R.I);
    int A, B;
    const FString First = Option(R, Mates[0], 0, A);
    const FString Second = Option(R, Mates[1], 1, B);

    // One row for both alternatives. Merge consecutive identical movement
    // reads, but keep distinct button decisions and re-entry after a lock.
    struct FPrevious
    {
        const FMatch *Game;
        int Trip, Holder, FirstFlags, SecondFlags, Vacated;
        float At;
        const TCHAR *Choice, *Branch;
    };
    static thread_local FPrevious Last{};
    const bool ClearPath = ClearRimRun(R);
    A |= int(ClearPath) << 12;
    const bool Repeat = !Press && Last.Game == &G && Last.Trip == G.Id && Last.Holder == R.I &&
        Last.FirstFlags == A && Last.SecondFlags == B && Last.Vacated == Edge.Receiver &&
        Last.Choice == Action && Last.Branch == Reason && G.Live > Last.At &&
        G.Live - Last.At < 1.5f / R.T.Decision.Hz;
    Last = {&G, G.Id, R.I, A, B, Edge.Receiver, G.Live, Action, Reason};
    if (Repeat) return;
    COURT_REPORT(TEXT("AI OPEN_DECISION id=%d live=%.3f team=%d actor=%d action=%s to=%d reason=%s vacated=%d beaten=%d continuation=%d openFinish=%d deadline=%.3f clearPath=%d rimM=%.3f%s%s"),
        G.Id, G.Live, G.Team, R.I, Action, To, Reason, Edge.Receiver, int(Edge.Beaten), int(Edge.Continuation),
        int(OpenFinish(M)), Deadline(M), int(ClearPath), Gap(R.P.P,R.Hoop), *First, *Second);
}
}
