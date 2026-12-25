#pragma once

#include "Match.h"

namespace HoopsAI
{
// One row per fixed roster slot, even through a pass, switch or camera cut.
// Positions are simulation metres. The help read can lag a live contact.
inline void TraceHelpFrame(TArray<FString> &Rows, const FMatch &M, const FString &Case,
                           uint64 Frame, double Seconds, bool Header)
{
    if (Header)
        Rows.Add(TEXT("case\tframe\tcase_s\tlive_s\ttrip\tphase\toffense\towner\tslot\tathlete\tmark\tx_m\ty_m\tvx_mps\tvy_mps\tface_x\tface_y\trun_cap_mps\tsprint_cap_mps\tsprinting\tfuel\tpoint\tpending\thelper\tthird\tvacated\tscreen\tswitched\thelp_run\trecover\tbowl_s\tscreen_s\tstun_s\tair_s\tlocked_down\tcontained\thot\tchain"));
    const auto &R = M.Audit.Help;
    const bool Current = M.Phase == EPlay::Carry && R.Id == M.Id && R.Handler == M.Owner;
    for (int J : M.Players())
    {
        const auto &P = M.A[J];
        const bool Running = Current && R.Helper == J && P.Route == ERoute::Help && P.Free();
        Rows.Add(FString::Printf(TEXT("%s\t%llu\t%.6f\t%.6f\t%d\t%d\t%d\t%d\t%d\t%s\t%d")
            TEXT("\t%.6f\t%.6f\t%.6f\t%.6f\t%.5f\t%.5f\t%.5f\t%.5f\t%d\t%.5f")
            TEXT("\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%.5f\t%.5f\t%.5f\t%.5f\t%d\t%d\t%d\t%d"),
            *Case, (unsigned long long)Frame, Seconds, M.Live, M.Id, int(M.Phase), M.Team, M.Owner, J,
            *M.Data[J].Id.ToString(), P.Mark, P.P.X, P.P.Y, P.Velocity.X, P.Velocity.Y, P.Face.X, P.Face.Y,
            M.Speed(J), M.Speed(J, true), int(P.Sprinting), P.Fuel, Current ? R.Point : -1,
            Current ? R.Pending : -1, Current ? R.Helper : -1, Current ? R.Third : -1,
            Current ? R.Vacated : -1, Current ? R.Screen : -1, int(Current && R.Switched), int(Running),
            int(P.Route == ERoute::Recover), P.Bowl.StumbleSpan, P.Bowl.ScreenLeft, P.Stun, P.Air,
            int(M.IsLockedDown(J)), int(M.IsContained(J)), int(P.Hot), P.Chain));
    }
}
}
