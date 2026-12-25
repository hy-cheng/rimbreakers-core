#include "Scouting.h"

namespace HoopsAI
{
void ObserveOops(FMatch &G)
{
    auto &A = G.Audit;
    if (!A.OopGameS)
        A.OopGameS = FMath::RoundToFloat(G.Time + G.Live);
    for (int Side : {0, 1})
        for (float At : G.AlleyAttempts[Side])
            if (At > A.OopLast[Side])
            {
                A.OopLast[Side] = At;
                ++A.OopCount[Side];
            }
}

static bool Rip(const FMatch &M, int I, int Receiver, const FAlleyOopPlan &Lob, float Seen,
                float &Wait, V2 &Move)
{
    // Use an isolated ordinary jump to include fatigue, lift and hand reach.
    // Re-evaluate from the next perceived pose while closing on the catch.
    const auto &T = M.T;
    const V2 Catch(Lob.Catch);
    const float Dt = 1 / T.Verification.SimulationHz;
    const float Left = Lob.ToCatch(Seen);
    FMatch Probe = M;
    Probe.Phase = EPlay::Dunk;
    Probe.Owner = Receiver;
    Probe.Elapsed = Seen;
    Probe.Alley = Lob;
    Probe.OnBlockJump.Clear();
    Probe.Harness = false;
    // CanChallenge already budgeted the cost. A simulated jump must
    // neither report a real spend nor emit a real block event.
    Probe.Legs.TurboCost = 0;
    Probe.BeginJump(I, {}, Dt, false);
    auto &Q = Probe.A[I];
    const float Peak = Probe.Windup(Q) + T.Jump * .5f;
    Wait = FMath::Max(0.f, Left - Peak);
    const V2 To = Catch - Q.Face * T.HandOffset - Q.P;
    const double Fly = FMath::Max(0.f, Left - Wait - Probe.Windup(Q)) * Probe.AirSpeed(Q);
    Move = Fly > UE_SMALL_NUMBER ? (To / Fly).GetClampedToMaxSize(1) : V2::ZeroVector;
    Q.P += Move * Fly;
    Q.Air = Left - Wait;
    return Probe.AlleyBlock(I, Lob.Apex);
}

float OopValue(const FPlanRead &R, FBehavior &History, int Receiver, float MinForecast)
{
    const auto &M = R.M;
    const auto &T = R.T;
    const int I = R.I;
    if (Receiver < 0)
        Receiver = M.AlleyOopTarget(I, V2::ZeroVector);
    if (!M.IsTeammate(I, Receiver))
        return -1;
    if (T.Pass.OopAppetite <= 0 || T.Pass.OopSoftCap <= 0)
        return -1;
    // Only price a live cut. Never reuse an old green light after help rotates.
    if (M.Phase != EPlay::Carry || M.Owner != I || !R.P.Free() ||
        M.Live < History.NextOopRead[M.Team] || T.Pass.OopReadHz <= 0)
        return -1;
    FAlleyOopPlan Candidate;
    if (M.OopDecision(I, Receiver, &Candidate) == EOopDecision::Pass || Candidate.ToCatch() + T.Decision.ReleaseMarginS >= Deadline(M))
        return -1;
    History.NextOopRead[M.Team] = M.Live + 1.f / T.Pass.OopReadHz;
    FAlleyOopPlan Lob;
    const float Chance = M.AlleyOopForecast(I, Receiver, FAlleyDefense{}, &Lob);
    if (!Lob.Valid() || Lob.ToCatch() + T.Decision.ReleaseMarginS >= Deadline(M))
        return -1;
    if (Chance < FMath::Max(T.Pass.OopMinForecast, MinForecast))
        return -1;
    // The separate team budget follows regulation length, including short games.
    const float Seconds = History.OopGameS > 0 ? History.OopGameS : M.Time + M.Live;
    const float Budget = T.Pass.OopSoftCap * Seconds / 180.f;
    const float Excess = FMath::Max(0.f, History.OopCount[M.Team] + 1.f - FMath::Max(1.f, Budget));
    const float Value = Chance * M.AlleyRules.Points * T.Pass.OopAppetite -
        T.Drive.TurboWeight * M.AlleyRules.TurboCost / M.TurboCapacity(Receiver) -
        T.Pass.ValueFlightPerS * Lob.ToCatch() - Excess * T.Drive.MoveLossCost;
    return Value > T.Drive.ValueReset ? Value : -1;
}

bool OopDefense(FMatch &G, const FPlanRead &R)
{
    const auto &M = R.M;
    const auto &Lob = M.Alley;
    if (M.Phase != EPlay::Dunk || !Lob.Valid() || M.Elapsed > Lob.Apex || !R.P.Free())
        return false;
    const int I = R.I;
    const float Left = Lob.ToCatch(M.Elapsed);
    auto &N = G.Plans[I];
    N.JumpAt = -1;
    N.Roof = false;
    const V2 Catch(Lob.Catch);
    const V2 From = M.A[M.Owner].P;
    const V2 Lane = FMath::ClosestPointOnSegment2D(R.P.P, From, R.Hoop);
    N.Target = Lane;
    N.Urgent = true;
    if (!CanChallenge(M, I))
        return true;

    float Wait;
    V2 Move;
    if (Rip(M, I, M.Owner, Lob, M.Elapsed, Wait, Move))
    {
        N.Target = R.P.P;
        N.JumpAt = M.Live + Wait;
        N.Arrival = Move;
    }
    else if (ETA(M, I, Catch, M.T.HandOffset) <= Left)
        N.Target = Catch;
    return true;
}
} // namespace HoopsAI
