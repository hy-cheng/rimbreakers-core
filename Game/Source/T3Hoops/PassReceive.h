#pragma once
#include "Match.h"
#include "CarryBounce.h"

// The live catch and the two-hand animation use the same near edge of the
// pass. Only PassFlight can award possession or resolve a defender's hand.
namespace PassReceive
{
constexpr double PocketM=.36;
constexpr double BallRadiusM=CarryBounce::RadiusCm*.01;

inline bool Manual(const FMatch& M)
{
    return M.TeamSize==3 && M.IsTeammate(M.Owner,M.PassReceiver) && M.HumanControlled(M.Owner) &&
        M.CanReceive(M.PassReceiver) && !M.LayLob && !M.MissedLob && !M.Ultimate;
}

inline double Reach(const FMatch& M)
{
    return M.T.Pass.CatchReachM + BallRadiusM;
}

inline float Opens(const FMatch& M)
{
    // Wait for a bounce to rise to knee height, or a high lob to descend.
    if (M.BounceFlight) return .6f+.4f*(.68f-.12f)/(M.T.PassHeight-.12f);
    return M.LobFlight && !M.Underthrown ? .84f : 0.f;
}

inline float ApproachSeconds(const FMatch& M)
{
    const double Gap=V2::Distance(M.A[M.PassReceiver].P,M.Ball)-Reach(M);
    const float Arrival=float(FMath::Max(0.,Gap))/FMath::Max(.01f,M.PassRate);
    return FMath::Max(Opens(M)*M.Duration-M.Elapsed,FMath::Min(M.Duration-M.Elapsed,Arrival));
}
}
