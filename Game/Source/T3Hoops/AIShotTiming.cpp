#include "AIShotTiming.h"
#include "Scouting.h"
#include "CourtReport.h"

namespace HoopsAI
{
bool CatchGather(const FMatch &M, int I)
{
    const auto &P = M.A[I];
    return M.IsTeammate(I,M.Passer) && P.Caught - P.Hold <= .4f + UE_KINDA_SMALL_NUMBER &&
        P.LastCross <= M.Live - P.Caught;
}

// Only the CPU attacking a player-controlled side. Local multiplayer assigns
// individual slots, while single-controller play can switch defenders.
static bool AgainstPlayer(const FMatch &M, int I)
{
    if (M.TeamSize != 3 || M.HumanControlled(I))
        return false;
    for (int J : M.Opponents(I))
        if (M.HumanControlled(J))
            return true;
    return false;
}

// Extra half-spread in seconds. A full contest adds 180 ms, enough to
// reach red even for elite shooters. A fade adds its own balance cost.
// The meter and the make roll still use the human rules without adjustment.
static float PressureError(float Team, EFinish Finish)
{
    return .18f * Team + (Finish == EFinish::Fade ? .11f : 0.f);
}

float LayReleaseAim(const FMatch &M, int I)
{
    const auto &P = M.A[I];
    const float Spread = M.LayTiming.Spread(M.ZoneRating(I,0,0,true));
    if (!AgainstPlayer(M,I) || Spread <= UE_SMALL_NUMBER)
        return P.LayAim;
    const auto Open = ShotOpenness::Read(M,I,P.P,EFinish::Lay);
    const float Unit = (P.LayAim - P.LaySpan * M.LayTiming.Peak) / Spread;
    return FMath::Clamp(P.LayAim + Unit * PressureError(Open.Team,EFinish::Lay), 0.f, P.LaySpan);
}

static float JumperCenter(const FMatch &M, float Target, float Planned)
{
    // The planner may deliberately shorten a gather to beat a block.
    return Planned >= M.T.ReadTime ? FMath::Min(Planned, Target) : Target;
}

FShotGrade ExpectedJumper(const FMatch &M, int I, V2 At, EFinish Finish, const ShotOpenness::FRead &Open,
                          float Planned, float Latest, bool Comet, bool ProjectedCatch)
{
    const float Range = V2::Distance(At, M.Rim(M.TeamOf(I)));
    const auto W = ShotOpenness::Windows(M, I, Open, Range, At.Y);
    const float Aim = JumperCenter(M, W.TargetS, Planned);
    const float Spread = M.LayTiming.Spread(M.ZoneRating(I,Range,At.Y,false)) +
        (AgainstPlayer(M,I) ? PressureError(Open.Team,Finish) : 0.f);
    const float First = M.T.ReadTime;
    const float Last = FMath::Clamp(Latest, First, M.ShotLimit(I));
    if (Spread <= UE_SMALL_NUMBER)
        return M.Grade(I, At, Finish, FMath::Clamp(Aim, First, Last), 0, Comet, false, &Open, ProjectedCatch);
    // Integrate a uniform draw, including the mass that clamps to the
    // earliest legal press or the deadline. Match the grade's float tolerance.
    auto Within = [&](float Half)
    {
        const float Lo = W.TargetS - Half - .0001f, Hi = W.TargetS + Half + .0001f;
        if (Last < Lo || First > Hi)
            return 0.f;
        const float Begin = First >= Lo ? Aim - Spread : FMath::Max(Aim - Spread, Lo);
        const float End = Last <= Hi ? Aim + Spread : FMath::Min(Aim + Spread, Hi);
        return FMath::Clamp((End - Begin) / (2 * Spread), 0.f, 1.f);
    };
    const float Green = Within(W.GreenS);
    const float InWindow = FMath::Max(Green, Within(W.GoodS));
    // Grade each reachable band separately. Averaging the bonuses before
    // the make cap would overvalue a green at the ceiling.
    auto Grade = [&](float Offset)
    {
        return M.Grade(I, At, Finish, W.TargetS + Offset, 0, Comet, false, &Open, ProjectedCatch);
    };
    auto Result = Grade(0);
    Result.Band = FShotGrade::EBand::Untimed;
    Result.Pct *= Green;
    if (InWindow > Green)
        Result.Pct += (InWindow - Green) * Grade(W.GoodS).Pct;
    if (InWindow < 1)
        Result.Pct += (1 - InWindow) * Grade(FMath::Max(W.GreenS, W.GoodS) + .001f).Pct;
    return Result;
}

float CatchShotPoints(const FMatch &M, int I, V2 At)
{
    const auto Open = ShotOpenness::Read(M, I, At, EFinish::Jumper);
    const auto Grade = ExpectedJumper(M, I, At, EFinish::Jumper, Open, 0, M.ShotLimit(I), false, true);
    return Grade.Points * Grade.Pct / M.T.Decision.RatingScale;
}

bool ReleaseJumper(FMatch &M, int I, float Dt)
{
    const auto &P = M.A[I];
    auto &Timing = M.Audit;
    const bool PlayerDefense = AgainstPlayer(M,I);
    const auto Finish = P.Comet ? EFinish::Jumper : P.Finish;
    if (!Timing.JumperAim)
    {
        // One draw per actual hold. A new tactical read, changes in the
        // contest and the frame rate cannot buy another roll. Keep the
        // make, rebound, layup and other gameplay streams untouched.
        const uint32 Key = HashCombine(GetTypeHash(Timing.Seed), GetTypeHash(++Timing.JumperAttempts));
        FRandomStream Roll(HashCombine(Key, GetTypeHash(I)));
        const auto Open = ShotOpenness::Read(M, I, P.P, Finish);
        const auto W = ShotOpenness::Windows(M, I, Open);
        const int Rating=M.ZoneRating(I,V2::Distance(P.P,M.Rim(M.TeamOf(I))),P.P.Y,false);
        const float Spread = M.LayTiming.Spread(Rating);
        // A stale pull-up plan cannot rush a fresh catch. Keep the
        // ordinary release error and the existing last-press deadline.
        const bool Natural = P.Finish == EFinish::Jumper && !P.Comet && CatchGather(M,I) &&
            Deadline(M) + P.Hold >= W.TargetS + M.T.Decision.ReleaseMarginS;
        const float Aim = (Natural || P.PostTurnS>0) ? W.TargetS : JumperCenter(M, W.TargetS, M.Plans[I].Hold);
        const float Error = Roll.FRandRange(-Spread, Spread);
        Timing.JumperBase = Aim + Error;
        Timing.JumperErrorUnit = Spread > UE_SMALL_NUMBER ? Error / Spread : 0.f;
        Timing.JumperAim = FMath::Clamp(Timing.JumperBase, M.T.ReadTime, M.ShotLimit(I));
        if (M.Harness)
            COURT_REPORT(TEXT("AI JUMPER_AIM id=%d live=%.3f actor=%d try=%u range=%d target=%.4f center=%.4f spread=%.4f error=%.5f aim=%.4f catchNormal=%d left=%.4f"),
                M.Id, M.Live, I, Timing.JumperAttempts, Rating, W.TargetS, Aim, Spread, Error, Timing.JumperAim, int(Natural), Deadline(M));
    }

    // Keep the same signed draw and original plan. A late closeout or
    // earned separation changes the error scale without rerolling it.
    if (PlayerDefense)
    {
        const auto Open = ShotOpenness::Read(M,I,P.P,Finish);
        Timing.JumperAim = FMath::Clamp(Timing.JumperBase + Timing.JumperErrorUnit * PressureError(Open.Team,Finish),
                                       M.T.ReadTime, M.ShotLimit(I));
    }

    // Don't turn an early miss into a pump fake or hold past either clock.
    const float Next = P.Hold + Dt + .0001f;
    return Next >= Timing.JumperAim ||
           (Next >= M.T.ReadTime && Deadline(M) <= Dt + M.T.Decision.ReleaseMarginS);
}
}
