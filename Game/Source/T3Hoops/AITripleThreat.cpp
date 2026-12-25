#include "AITripleThreat.h"
#include "AIAdvantage.h"
#include "AIScreens.h"
#include "AIDriveKick.h"
#include "DriveRead.h"
#include "AIPower.h"
#include "Scouting.h"
#include "SetBook.h"
#include "ShotOpenness.h"
#include "CourtReport.h"

namespace HoopsAI
{
TripleThreat::EMove PlanTripleThreat(const FMatch &M, int I, FCommands &Exit, bool* CanSettle, float* ShotHold)
{
    if (ShotHold) *ShotHold = 0;
    using TripleThreat::EMove;
    const auto &S = M.ThreatState;
    const auto &R = M.ThreatRules;
    const bool Catch = S.Move == EMove::Catch;
    const bool Fake = S.Move == EMove::Jab || S.Move == EMove::Pump;
    if (!Catch && !Fake && S.Move != EMove::Settle)
        return EMove::None;

    // The catch and result of our fake are known. Read the rest of the
    // floor at the normal perception delay, including a helper's assignment.
    FMatch View = M;
    if (!M.Samples.IsEmpty())
    {
        const auto &Seen = M.Samples[0];
        for (int J : M.Players())
            if (J != I)
                View.A[J] = Seen.Player[J];
    }
    const auto Edge = Advantage(View, I);
    const FPlanRead Read(View, I);
    const double Range = Gap(Read.P.P, Read.Hoop);
    // A cutter may lose the open gather before the planner sees the catch.
    // Keep the rimward input and turbo that the shared picker priced.
    float FinishHold = 0;
    if (Catch && TakeOpenPaint(Read, Exit, FinishHold))
    {
        if (ShotHold) *ShotHold = FinishHold;
        return EMove::Shoot;
    }
    // Keep the live advance command on a final relay outside scoring range.
    // Planting here lets the recovering guard close the only route upcourt.
    if (Catch && NeedAdvanceTarget(M))
        return EMove::None;
    // OpenThree is the shared release forecast. A clear catch alone
    // cannot authorize a blocked, late or out-of-range shot.
    const auto ReadyShot = [&](const FLook& Shot) {
        return Shot.Cmd.Shoot && Shot.Finish == EFinish::Jumper && !Shot.Risk && Shot.EV > 0 &&
            Shot.Hold >= M.T.ReadTime && Shot.Release + M.T.Decision.ReleaseMarginS <= Deadline(M) &&
            (Shot.OpenThree || (!Shot.Hopeless && Shot.EV >= Shot.Floor));
    };
    // During the plant, recheck the delayed court at the normal decision
    // rate. Do not play a stale command or treat a help tag as a safe pass.
    if (M.TeamSize == 3 && S.Move == EMove::Settle && S.Age < S.WaitS && !Edge.Beaten)
    {
        // The catch already paid the read. Return a live play to its
        // handler before a stationary setup consumes the entry window.
        if (M.Audit.Set.Trip==M.Id && M.Audit.Set.Phase>=0 && !M.Audit.Set.Manual &&
            S.Age>=R.VisibleS && !Read.P.DeadDribble) return EMove::None;
        if (Deadline(M) <= R.QuickClockS || OpenFinish(View) || ReadScreen(View).Attached())
            return EMove::None;
        if (View.Breakaway(I) || ClearRimRun(Read)) return EMove::Rip;
        if (Range > M.T.Under && Range <= M.T.Shot.OrdinaryThreeMaxM &&
            ShotOpenness::Read(View,I,Read.P.P,EFinish::Jumper).WideOpen)
        {
            const auto Shot = Read.CatchJumper();
            if (ReadyShot(Shot) && !Shot.Contested)
            {
                if (ShotHold) *ShotHold = Shot.Hold;
                return EMove::Shoot;
            }
        }
        for (int J : View.Teammates(I))
        {
            const auto &Mate = View.A[J];
            if (Mate.Route == ERoute::Set && Gap(Mate.P,Read.P.P) <= M.T.Partner.SpaceM)
                return EMove::None;
            if (!Mate.Free() || !View.CanReceive(J) ||
                !ShotOpenness::Read(View,J,Mate.P,EFinish::Jumper).WideOpen) continue;
            const auto Pass = Read.DeliveryTo(J);
            if (!Pass.ExchangeLane || Pass.Unsafe || Pass.Risk > 0 || Pass.OpenPoints <= 0) continue;
            Exit = AimKick(Read,J);
            return EMove::Pass;
        }
        return EMove::Settle;
    }
    if (Catch && !ProtectLead(M))
    {
        // The grade includes earned space and all contesting hands. Guarded()
        // measures proximity only and still governs the choice of fake.
        const auto Space = ShotOpenness::Read(M, I, Read.P.P, EFinish::Jumper);
        if (Space.Band != ShotOpenness::EBand::Contested && Range > M.T.Under &&
            Range <= M.T.Shot.OrdinaryThreeMaxM && !OpenFinish(M) && !View.Breakaway(I))
        {
            const auto Shot = Read.CatchJumper();
            const bool Ready = ReadyShot(Shot);
            if (ShotHold && (M.Harness || M.Audit.CourtFilm))
                COURT_REPORT(TEXT("AI CATCH_READ id=%d live=%.3f actor=%d open3=%d risk=%.3f ev=%.3f hold=%.3f shoot=%d"),
                    M.Id,M.Live,I,int(Shot.OpenThree),Shot.Risk,Shot.EV,Shot.Hold,int(Ready));
            if (Ready)
            {
                if (ShotHold) *ShotHold = Shot.Hold;
                return EMove::Shoot;
            }
        }
        // Receiving a lead pass at speed is not itself a driving advantage.
        // Once a legal catch shot is ruled out, plant against a set lane.
        const bool Contested = Space.Band == ShotOpenness::EBand::Contested;
        const bool Defended = Contested || TripleThreat::Guarded(M,I);
        const bool Settle = M.TeamSize == 3 ?
            Defended && !Edge.Beaten && !View.Breakaway(I) && !OpenFinish(M) && !ClearRimRun(Read) :
            Contested && Read.P.Velocity.Size() < R.StandingMps;
        if (Settle && Deadline(M) > (M.TeamSize == 3 ? R.QuickClockS : M.T.Shot.DesperationBelowS) &&
            !(M.TeamSize == 3 && Transition(View) && Read.Delivery().Mandatory))
        {
            if (CanSettle) *CanSettle = true;
            return EMove::Settle;
        }
        // Keep a rolling finish or an interior catch with the regular picker.
        if (Range < R.PerimeterM && !M.Audit.Set.PopCatch(M.Id,I)) return EMove::None;
    }
    // Bridge the time until the next handler read with the ordinary rip.
    // The shared breakaway planner takes over once it sees the new owner.
    if (View.Breakaway(I))
    {
        if (Catch && !ProtectLead(M) && Deadline(M) > M.T.Shot.DesperationBelowS && !Read.Ultimate())
            return EMove::Rip;
        return EMove::None;
    }
    if (Edge.Beaten && !OpenFinish(M) && M.IsTeammate(I, Edge.Receiver) &&
        View.CanReceive(Edge.Receiver) && View.A[Edge.Receiver].Free() &&
        Read.DeliveryTo(Edge.Receiver).ExchangeLane)
    {
        Exit = AimKick(Read, Edge.Receiver);
        return EMove::Pass;
    }
    if (S.Bit)
    {
        if (S.Move == EMove::Pump)
        {
            // The sell has already revealed the mark's lunge. Keep the
            // delayed view of the other defenders and the usual shot gate.
            View.A[S.Mark] = M.A[S.Mark];
            bool Protected = false;
            for (int J : View.RivalOrder(I))
                if (J != S.Mark && !View.A[J].Down && !View.A[J].Broken &&
                    Gap(View.A[J].P, Read.Hoop) <= M.T.OpenGap)
                    Protected = true;
            const bool Urgent = Deadline(M) <= M.T.Shot.DesperationBelowS;
            if (Protected || Urgent || M.A[I].Fuel < M.DefenseRules.BlowByCost)
            {
                FCommands Jumper;
                Jumper.Shoot = true;
                const auto Shot = Read.Look(Jumper);
                // Under the release deadline take a legal jumper even if
                // the usual expected-points floor would defer the shot.
                if (Shot.Hold >= M.T.ReadTime && (Urgent ||
                    (!Shot.Hopeless && Shot.Utility > 0 && Shot.Utility >= Read.Lane(0).Value)))
                    return EMove::Shoot;
            }
        }
        return EMove::BlowBy;
    }

    const float Left = Deadline(M);
    if (Catch && ProtectLead(M))
        return EMove::None;
    if (Catch && (Read.Ultimate() || Left <= M.T.Shot.DesperationBelowS))
        return EMove::None;
    if (Catch && Transition(View) && Read.Delivery().Mandatory)
        return EMove::None;

    // A safe passing target can still have a defender close enough to
    // contest a shot. Keep the shared shot and advantage reads distinct.
    const bool Open = !TripleThreat::Guarded(M, I);
    const bool Skilled = M.Data[I].Handle >= R.HighHandle;
    const float Budget = FMath::Max(R.JabS, R.PumpS) + R.ReadS + R.RetreatS +
                         M.T.Decision.PerceptionS + M.T.Perfect + M.T.Decision.ReleaseMarginS;
    const auto& Away=M.Audit.Set;
    if (Catch && Away.Trip==M.Id && Away.Phase>=0 && Away.AwayTarget==I)
    {
        FCommands Pocket;
        Pocket.Shoot=true;
        const auto Shot=Read.Look(Pocket);
        const auto Space=ShotOpenness::Read(View,I,Read.P.P,EFinish::Jumper);
        if (M.Harness) COURT_REPORT(TEXT("AI AWAY_POCKET id=%d live=%.3f actor=%d open=%d risk=%.3f ev=%.3f floor=%.3f hold=%.3f"),
            M.Id,M.Live,I,int(Space.Band),Shot.Risk,Shot.EV,Shot.Floor,Shot.Hold);
        if (Away.PopCatch(M.Id,I) && ReadyShot(Shot) && Space.Band!=ShotOpenness::EBand::Contested)
            return EMove::Shoot;
        // A pop can win the catch while the sagging guard still owns the
        // straight line. Carry the clear shoulder through the first stride.
        if (Away.PopCatch(M.Id,I))
        {
            const auto& Q=View.A[ClosestRival(View,I,Read.P.P)];
            if (InDrivePath(Read,Q,Read.Hoop))
            {
                const V2 In=Unit(Read.Hoop-Read.P.P);
                const V2 Cross=Across(In);
                const double Sign=((Q.P-Read.P.P)|Cross)>0 ? -1. : 1.;
                // A sagging guard can recover across a tight shoulder.
                // Take the most direct first stride that preserves room
                // for the gather, then let the normal rim read take over.
                V2 Rip=Unit(In+Cross*(Sign*R.ShoulderBias));
                double Progress=0;
                for (int K=0; K<View.T.Drive.AnglesDeg.Num(); ++K)
                {
                    const auto Lane=Read.Lane(K,true);
                    if (Lane.Index<0) continue;
                    const V2 Dir=Unit(Lane.Target-Read.P.P);
                    if ((Dir|In)<=FMath::Max(Progress,double(UE_SMALL_NUMBER)) || (Dir|Cross)*Sign<=0 ||
                        LineGap(Q.P,Read.P.P,Lane.Target)<View.T.Drive.FullSpaceM ||
                        BlockedDrive(Read,Lane.Target)) continue;
                    Rip=Dir;
                    Progress=Dir|In;
                }
                const V2 To=Read.P.P+Rip*(View.Speed(I,true)*R.ShoulderS);
                if (BlockedDrive(Read,To) || InDrivePath(Read,Q,To)) return EMove::None;
                Exit.Move=Rip;
            }
        }
        return EMove::Rip;
    }
    if (S.Move == EMove::Settle && !S.TryFake && !Edge.Beaten)
        return EMove::None;
    // Keep the regular bring-up and set entry on deep catches.
    if (S.Move == EMove::Settle && Open && !Edge.Beaten && Range > M.T.Shot.OrdinaryThreeMaxM)
        return EMove::None;
    if (Catch && Open && (Edge.Continuation || (!Edge.Beaten && !Transition(View))) &&
        Gap(Read.P.P, Read.Hoop) > M.T.Shot.OrdinaryThreeMaxM)
        return EMove::None;

    // A completed entry pass is a handover to the next role. A catch
    // outside the pass-pressure radius alone is not a free lane or shot.
    const auto &Call=M.Audit.Set;
    if (Call.Trip==M.Id && Call.Phase>=0 && Call.Index>=0 &&
        Call.Phase+1<Book::Sets[Call.Index].Count && !Edge.Beaten && !Edge.Continuation &&
        Edge.Receiver<0 && Open && !ShotOpenness::Read(M,I,Read.P.P,EFinish::Jumper).WideOpen)
        return EMove::None;

    // The kick records the advantage at release. A guard may have closed
    // out during the flight. Only continue straight through an open catch
    // or a beaten defender, never assume the pass itself won the matchup.
    if (Edge.Beaten || Open)
    {
        FCommands Jumper;
        Jumper.Shoot = true;
        const auto Shot = Read.Look(Jumper);
        if (Catch && PowerAtRisk(View, View.Team) && View.CanSpendPower(I) &&
            PowerShot(Read.BestShot(true), Read.BestShot()))
            return EMove::None;
        if (ReadyShot(Shot))
            return EMove::Shoot;
        // Take the first step on the catch tick, including after a help kick.
        return EMove::Rip;
    }

    if (Catch) return EMove::None;

    const float Threat = TripleThreat::Threat(M, I);
    const bool Credible = Threat >= .5f;
    if (Fake)
    {
        // A live set gives the off-ball screen time to develop. Counter
        // only a failed fake, and preserve the authored 0/1 endpoints.
        const auto &Set = M.Audit.Set;
        const bool Building = Set.Trip == M.Id && Set.Phase >= 0 && Left > Budget + Book::MinStartS &&
            !Transition(View) && !ProtectLead(M) && Edge.Receiver < 0;
        const float Chain = Building ? R.ChainChance + Book::CounterBonus*R.ChainChance*(1-R.ChainChance)
                                     : R.ChainChance;
        // Gameplay counts repeats per defender. End the sequence on a
        // switch so a fresh mark cannot restart the two-fake budget.
        if (S.Fakes >= 2 || !Skilled || Left < Budget || M.NearestOpponent(I) != S.Mark ||
            (S.Move == EMove::Jab && !Credible) || M.ThreatRolls.FRand() >= Chain)
            return EMove::Retreat;
        return S.Move == EMove::Jab ? EMove::Pump : EMove::Jab;
    }

    if (!Credible)
        return EMove::Jab;
    const int J = M.IsPlayer(S.Mark) ? S.Mark : ClosestRival(View, I, Read.P.P);
    const auto &Q = View.A[J];
    const V2 ToBall = Unit(Read.P.P - Q.P);
    const double Closing = Q.Velocity | ToBall;
    const double Sliding = FMath::Abs(Q.Velocity ^ ToBall);
    // Prefer the jab when the guard has already shifted laterally. A
    // downhill closeout is the best time to show a credible jumper.
    float Pump = R.PumpChance * Threat;
    const bool Impatient = View.Data[J].Steal < R.DisciplineGuard;
    if (Sliding > FMath::Max(Closing, double(M.DefenseRules.MotionMps)) || (M.TeamSize != 3 && Impatient))
        Pump *= .5f;
    if (Closing > FMath::Max(Sliding, double(M.DefenseRules.MotionMps)))
        Pump = FMath::Lerp(Pump, Threat, .5f);
    else if (M.TeamSize == 3 && Impatient && Q.Velocity.Size() <= M.DefenseRules.MotionMps)
        // After a long plant a square guard can still bite on a credible shot.
        Pump = FMath::Lerp(Pump, Threat, .25f);
    return M.ThreatRolls.FRand() < Pump ? EMove::Pump : EMove::Jab;
}
} // namespace HoopsAI
