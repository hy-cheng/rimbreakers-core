#pragma once
#include "Match.h"

namespace HoopsAI
{
// Against a faster backcourt, crowd the first dribble and keep the
// anchor deeper to cover the roll. Otherwise show high on the pull-up.
struct FGateCoverage
{
    double ShowM, DropM, PressureM, RollWeight;
};
inline FGateCoverage GateCoverage(const FMatch &M, int Anchor)
{
    int Attack=0, Cover=0;
    for (int J:M.Opponents(Anchor)) Attack=FMath::Max(Attack,int(M.Data[J].Pace));
    for (int J:M.Teammates(Anchor)) Cover=FMath::Max(Cover,int(M.Data[J].Pace));
    return Attack>Cover ? FGateCoverage{3.2, 6., 1.15, .6} : FGateCoverage{3.9, 6.2, 1.45, .3};
}
inline constexpr double TrapRelief = 3.4, CageGap = 1.5, PinGap = 2.8, TrailGap = 1.2;
inline constexpr double ProtectDepth = 7., HelpStep = 1.;
// Shade the receiver side of the lane to arrive before the passing window closes.
inline constexpr double LaneShade = .65;
inline constexpr float BankCap = 48.f;

inline double Gap(V2 A, V2 B)
{
    return V2::Distance(A, B);
}
inline V2 Unit(V2 A)
{
    return A.GetSafeNormal();
}
inline V2 Across(V2 A)
{
    return {-A.Y, A.X};
}
inline double LineGap(V2 P, V2 A, V2 B)
{
    return FMath::PointDistToSegment(FVector(P, 0), FVector(A, 0), FVector(B, 0));
}
// Component toward the finite pass segment, including the end caps.
inline double LaneClosingSpeed(V2 From, V2 To, V2 Hip, V2 Velocity)
{
    const V2 Axis = To - From;
    const double U = FMath::Clamp(((Hip - From) | Axis) /
        FMath::Max(Axis.SizeSquared(), double(UE_SMALL_NUMBER)), 0., 1.);
    return FMath::Max(0., Velocity | Unit(From + Axis * U - Hip));
}
inline int ClosestRival(const FMatch &M, int I, V2 At)
{
    int Best = -1;
    for (int J : M.RivalOrder(I))
        if (Best < 0 || Gap(M.A[J].P, At) < Gap(M.A[Best].P, At))
            Best = J;
    return Best;
}
inline bool Crowded(const FMatch &M, int I, double Radius)
{
    int Count = 0;
    for (int J : M.RivalOrder(I))
        Count += !M.A[J].LaidOutByScreen() && Gap(M.A[I].P, M.A[J].P) <= Radius;
    return Count >= 2;
}
inline bool Front(const FMatch &M, const FHooper &Q, V2 Start, V2 End, float Time)
{
    return !Q.Air && !Q.Lock && Q.Plant > 0 && Q.Plant + Time >= M.T.PlantTime && M.Facing(Q, Start) &&
           ((End - Start) | (Q.P - Start)) > 0 && LineGap(Q.P, Start, End) < M.T.Gap + M.T.Drive.PlantBufferM;
}
// Budget the next jump from visible fatigue and turbo. Preserve the existing
// free turbo benefit and leave skill decisions to their own readiness checks.
float HuntStrength(const FMatch& M,int J);
float HuntBite(const FMatch& M,int J,float Base);
inline bool CanChallenge(const FMatch& M,int J)
{
    const auto& Q=M.A[J];
    const int Load=Q.Blocks.Next(M.Live,M.Legs);
    return !M.OffCourt(J) && (!M.Legs.MaxStacks || Load<M.Legs.MaxStacks) &&
           (Q.Hot || Q.Fuel>=M.Legs.TurboCost+Load*M.Legs.ReservePerStack);
}

// Use only the delayed court sample and the caller's own execution state.
// Skywire, alley-oops and scoring Ultimates cannot trigger a poster.
inline bool PosterThreat(const FMatch &M, int J)
{
    const auto &H = M.A[M.Owner];
    const bool Dunk = M.Phase == EPlay::Dunk ? !M.Sky && !M.OopFinish :
        M.Phase == EPlay::Carry && H.Committed && (H.Finish == EFinish::Auto || H.Finish == EFinish::Power);
    const auto& Q=M.A[J];
    const float Fuel=Q.Hot || Q.Air ? Q.Fuel : FMath::Max(0.f,Q.Fuel-M.Legs.TurboCost);
    return Dunk && M.PosterRange() && !M.Ultimate && !M.PosterLocked && M.PosterFuel(H.Fuel+M.Data[M.Owner].PosterEdge(M.Data[J]),Fuel);
}

inline bool Bravado(const FMatch &M, int J)
{
    // One stable decision per matchup and possession. Replans and shot
    // previews must never advance the gameplay RNG or retry a failed roll.
    const float Rate = FMath::Clamp(M.T.Defense.BravadoChallengeRate, 0.f, 1.f);
    const float Chance = Rate * FMath::Clamp((.625f*M.Data[J].Block+.375f*M.Data[J].Power) / 80.f, .35f, 1.15f);
    uint32 Key = uint32(M.Id) * 16u + uint32(M.Owner) * 4u + uint32(J);
    Key ^= Key >> 16;
    Key *= 0x7feb352du;
    Key ^= Key >> 15;
    Key *= 0x846ca68bu;
    Key ^= Key >> 16;
    return (Key >> 8) * (1.f / 16777216.f) < Chance;
}

// Reserve only when there is a real edge after payment. The nearest
// protector is the first obstacle. Both hands still get a release check.
inline float RimReserve(const FMatch &M, int I)
{
    const V2 Hoop = M.Rim(M.Team);
    int J = ClosestRival(M, I, Hoop);
    const auto &P = M.A[I];
    const float Payment = P.Hot ? 0.f : M.T.DunkCost;
    if (Gap(M.A[J].P, Hoop) > ProtectDepth || !M.PosterFuel(P.Fuel - Payment + M.Data[I].PosterEdge(M.Data[J]), M.A[J].Fuel))
        return 0;
    return Payment + M.A[J].Fuel + FMath::Max(.001f, M.T.MaxTurbo * M.PosterMarginPct * .01f);
}

// An idle protector can regain turbo before contact. Keep enough
// for a power gather and a full flight of regeneration when possible.
inline float RimBank(const FMatch &M, int I)
{
    const float Payment = RimReserve(M, I);
    if (M.A[I].Hot || M.Clock < M.T.Shot.BestLookByS || M.Time < M.T.Shot.BestLookByS)
        return Payment;
    const V2 Hoop = M.Rim(M.Team);
    const int J = ClosestRival(M, I, Hoop);
    if (Gap(M.A[J].P, Hoop) > ProtectDepth || M.A[J].Fuel + M.T.DunkCost >= BankCap)
        return Payment;
    const float Need = M.T.DunkCost + M.A[J].Fuel + M.PosterMarginPct * M.T.MaxTurbo * .01f;
    return FMath::Max(Payment, FMath::Min(BankCap, Need + M.T.DunkTime * M.T.Regen));
}

inline float Deadline(const FMatch &M)
{
    return FMath::Min(M.Clock, M.Time);
}
inline bool LastTrip(const FMatch &M)
{
    return M.Time < M.Clock;
}
inline float ThreeTargetRange(const FMatch &M)
{
    return FMath::Max(M.T.Arc, M.ThreeLine()) + M.T.Decision.ArrivalM;
}
// A trailing team still outside scoring range needs a receiver upcourt
// before the final pass, not another high screen near the ball.
inline bool NeedAdvanceTarget(const FMatch &M)
{
    return M.Phase == EPlay::Carry && LastTrip(M) && M.Time <= M.T.Shot.LateGameS &&
           M.Score[M.Team] < M.Score[1 - M.Team] &&
           Gap(M.A[M.Owner].P, M.Rim(M.Team)) > M.T.Shot.OrdinaryThreeMaxM;
}
// Budget a full attacking trip and the intervening reply for each
// additional score. The handler and the motor must agree when to push.
inline bool ChasingMultipleScores(const FMatch &M)
{
    const int Deficit = M.Score[1 - M.Team] - M.Score[M.Team];
    if (Deficit <= M.T.Outside) return false;
    const int Baskets = FMath::DivideAndRoundUp(Deficit, int(M.T.Outside));
    // Reserve the last 90 seconds for chasing a multi-score deficit, even
    // when the shot clock is shorter. Keep the earlier trigger for large gaps.
    return M.Time <= FMath::Max(90.f, (2 * Baskets - 1) * M.T.Possession);
}
inline bool ProtectLead(const FMatch &M)
{
    return LastTrip(M) && M.Score[M.Team] > M.Score[1 - M.Team];
}
inline bool Transition(const FMatch &M)
{
    return M.Transition >= 0 && M.Live - M.Transition < M.T.Pass.OutletWindowS;
}
inline V2 Spot(const FMatch &M, const TArray<float> &Pair, int Side)
{
    return M.Bound(M.Rim(M.Team) + V2((M.Team ? 1 : -1) * Pair[0], Side * Pair[1]));
}
// A receiver coasts until the pass becomes visible, then brakes hard if
// already level with the catch point. Use the same stick request in forecasts.
FCommands Receive(const FMatch &M, int I, const FHooper &P, V2 To, float Left, float Dt);
void Project(const FMatch &M, int I, FHooper &P, float Dt, const V2 *Target = nullptr);
float ETA(const FMatch &M, int I, V2 At, float Radius = 0);
float BiteChance(const FHoopsDefense &B, float Guard, float Range);
int PumpMark(const FMatch &M, bool React = false);
int PumpTarget(const FMatch &M);
bool PumpRoll(const FMatch &Game, int Actor, float Chance);
bool Tired(const FMatch &M, int J);
float Gate(const FMatch &M, float Time);
// A pull-up from a live dribble pays for the stop before the gather.
// Catch-and-shoot, authored hops and urgent releases have their own timing.
float JumperPlant(const FMatch& M,int I,V2& Drift);
// Match the live gather assignment when projecting a jumper. Other
// defenders still travel and can contest, intercept or block.
inline bool ClosesOnGather(const FMatch &M, const FHooper &Guard, int Shooter, V2 At)
{
    return Guard.Mark == Shooter || Gap(Guard.P,At) < M.T.HandRange;
}
inline float GatherGap(const FMatch& M,int Shooter,V2 At)
{
    const auto& B=M.T.Defense;
    const double Range=Gap(M.Rim(M.TeamOf(Shooter)),At);
    return M.ZoneRating(Shooter,Range,At.Y,false)>=B.ShooterRange ? B.MinCushionM : B.CloseoutGapM;
}
// Carry actual expected points (including delivery loss for a swing)
// through the comparison. A clean finish is never a contested alternative.
inline bool BeatsContestedTwo(float ThreeEV, const FLook &Other, int Inside)
{
    return ThreeEV > 0 && (Other.Utility <= 0 ||
        (Other.Contested && Other.Points == Inside && ThreeEV > Other.EV));
}
// Keep a failed quote separate from the playable delivery. Flight=0 also
// occurs after a clean sweep when the receiver or the follow-up is ruled out.
struct FDeliveryRead
{
    const TCHAR *Reason = TEXT("ineligible");
    float ClearM = -1, Risk = -1, ReleaseS = -1, ClosingMps = 0;
    // Price at the observed slot before testing flight. Never authorizes a throw.
    float SpotEV = -1;
    int Rival = -1, Motion = -1;
    bool OpenAtCatch = false; // Space at the projected catch, independent of interception risk.
};
struct FDelivery
{
    float Risk = 1, Flight = 0, Value = -1;
    bool Lob = false, Mandatory = false, Unsafe = false, Open = false, Cut = false;
    V2 End{};
    bool CreatesUltimate = false;
    int Receiver = -1;
    int OpenPoints = 0; // Safe ordinary catch and release before the deadline.
    float PowerValue = 0; // Safe catch signature, discounted for delivery time.
    bool LiveLane = false; // Reachable catch clear of the observed defensive motion.
    bool ExchangeLane = false; // Also clears the full turn, recovery and interception budget.
    float OpenEV = 0; // Priced ordinary catch and shot, without pass or play bonuses.
    bool ArcCatch = false; // Safe, open jump shot at the projected catch and release.
    float KickEV = 0; // Open three less expected turnover cost after the complete lane sweep.
    FDeliveryRead Read{};

    float VacatedValue(const FMatch &M) const
    {
        if (Read.SpotEV <= 0 || !ExchangeLane || Unsafe || Risk > M.T.Pass.MaxRisk ||
            Value <= 0 || Read.ReleaseS <= 0 || Read.ReleaseS + M.T.Decision.ReleaseMarginS >= Deadline(M))
            return 0;
        return KickEV > 0 ? KickEV : FMath::Min(Value,Read.SpotEV);
    }
};
struct FLane
{
    int Index = -1;
    V2 Target{};
    float Value = -1;
    bool Sprint = false, Screen = false;
};
// Evaluate the ordinary delivery to a planted shooter, stopping before
// shot utility. At release the pass has already paid its turn and bonus.
struct FOutletProbe
{
    int Helper;
    V2 Spot;
    bool Released = false;
    float HelperM = -UE_BIG_NUMBER;
    float Risk = 1;
};
struct FPlanRead
{
    const FMatch &M;
    int I;
    const FCourtRules &T;
    const FHooper &P;
    const FAthleteRow &D;
    V2 Hoop;
    FPlanRead(const FMatch &View, int Actor)
        : M(View), I(Actor), T(M.T), P(M.A[I]), D(M.Data[I]), Hoop(M.Rim(M.Team))
    {
    }
    // The help runner and the block sweep describe the same potential stop.
    float HelpRisk(float Seconds, int Helper = -1) const;
    FLook Look(FCommands C, float Hold = 0) const;
    FLook CatchJumper() const;
    bool WideMidrange() const;
    FLook BestShot(bool Signature = false) const;
    bool SignatureDunk(FCommands &Press) const;
    bool ShortenThree(const FLook &Shot, V2 &Target) const;
    FDelivery Delivery(bool Powered = false, int MinPoints = 0) const;
    FDelivery DeliveryTo(int Mate, bool Powered = false, FOutletProbe *Probe = nullptr,
                         float JumpWindupS = -1, bool HighOutlet = false) const;
    FLane Lane(int Index, bool FirstStep = false) const;
    bool Block(int J, bool Roof, float &Start, V2 &Move) const;
    bool Signature(FCommands &C) const;
    bool Ultimate() const;
};
FName NextCross(const FMatch &M, int I);
FName GatherClip(const FMatch &M, int I, float Hold);
bool EuroApproach(const FPlanRead &R, const FLane &L, const FLook &Shot);
bool Dribble(const FPlanRead &Read, FIntent &Plan, const FLook &Shot, const FLane &Lane, float *Utility = nullptr);
struct FPlainPressure
{
    int Guard = -1;
    float Risk = 0;
};
FPlainPressure PlainPressure(const FMatch &Game, const FPlanRead &Read);
bool PassAheadUnderPressure(const FPlanRead &Read, FCommands &Command);
void Attack(FMatch &Game, const FPlanRead &Read, float PlainRisk = 0);
bool AttackBreakaway(FMatch &Game, const FPlanRead &Read);
void Support(FMatch &Game, const FPlanRead &Read, float Dt);
void Guard(FMatch &Game, const FPlanRead &Read, float Dt);
void Board(FMatch &Game, const FPlanRead &Read);
float OopValue(const FPlanRead &Read, FBehavior &History, int Receiver = -1, float MinForecast = 0);
bool OopDefense(FMatch &Game, const FPlanRead &Read);
void ObserveOops(FMatch &Game);
} // namespace HoopsAI
