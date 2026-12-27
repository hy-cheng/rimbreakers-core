#include "Scouting.h"
#include "AITendencies.h"
#include "AIScreens.h"
#include "AIDriveKick.h"
#include "AIAdvantage.h"

// All positioning and decisions use the same delayed sample as ordinary plays.
bool FMatch::Setup(int I,const FMatch& V)
{
    using namespace HoopsAI;
    auto& N=Plans[I];
    auto& P=V.A[I];
    // A catch setup must not pull the screener out of a live pick.
    // Support delegates the approach, outcome and release to PlayScreen.
    if (V.Phase == EPlay::Carry && V.IsTeammate(V.Owner, I) &&
        (ClearForDrive(V) || ScreenInProgress(P, N) || (P.Free() && IsScreenRoller(V, I) && WantsScreen(*this, V))))
        return false;
    auto& D=V.Data[I];
    auto& H=V.A[V.Owner];
    V2 RimAt=V.Rim(V.Team), Axis(FMath::Sign(RimAt.X),0);
    auto Run=[&](V2 At) {
        N.Target=V.Bound(At); N.Urgent=true;
        N.JumpAt=N.ReachAt=-1;
        A[I].Route=ERoute::Space;
        return true;
    };
    if(!P.Free() || (V.Human==V.TeamOf(I) && I!=V.Selected)) return false;
    const auto Rivals = V.Opponents(I);
    const auto Mates = V.Teammates(I);
    FPlanRead R(V,I);
    const bool Carrying = I == V.Owner && V.Phase == EPlay::Carry;
    const FDelivery Delivery = Carrying ? R.Delivery() : FDelivery{};
    if (V.TeamOf(I) != V.Team && OopDefense(*this, R))
        return true;
    if (Delivery.Mandatory)
        return false;
    if(V.TeamOf(I)!=V.Team)
    {
        // Both defenders may close a stationary tell. Contact, not the press,
        // has to land inside the exposed interval after the delayed read.
        if (V.Phase == EPlay::Tell && !V.TeamReach[V.TeamOf(I)] && !H.Shield &&
            V.Elapsed + T.Poke <= V.Data[V.Owner].UltimatePokeEndS)
        {
            const double TellGap = Gap(P.P, V.Origin);
            if (V.CanPoke(I, V.Origin, T.Poke))
            {
                N.Edge.Reach = true;
                return true;
            }
            if (TellGap <= T.StealRange + V.Speed(I,true) * (V.Data[V.Owner].UltimatePokeEndS - T.Poke - V.Elapsed))
                return Run(V.Origin);
        }
        if(V.Phase==EPlay::Tell && (V.Data[V.Owner].BreakRadiusM>0) && Gap(P.P,RimAt)<3.5 && Gap(P.P,H.P)>T.StealRange)
            return Run(RimAt+Unit(P.P-RimAt)*4.);
        return false;
    }
    if(V.Phase!=EPlay::Carry || Deadline(V)<T.Decision.ReleaseMarginS + T.ReadTime) return false;
    // Price and execute the same receiver. Off ball the partner is the
    // actual handler, even when another teammate has a lower slot number.
    const int Partner = Carrying ? Delivery.Receiver : V.Owner;
    if (!Mates.Contains(Partner)) return false;
    const auto PassToPartner = [&]() {
        N.Edge.Pass = true;
        N.Edge.PassTarget = Partner;
        N.Edge.Move = Unit(Delivery.End - P.P);
        N.Edge.Lob = N.Edge.PlainLob = Delivery.Lob;
        return true;
    };
    // React to two bodies on the ball, independent of their kits or meters.
    int Nearby = 0;
    for (int J : Rivals)
        if (Gap(H.P,V.A[J].P) <= TrapRelief && V.A[J].Free()) ++Nearby;
    if (Nearby >= 2 && !H.Hold && Deadline(V) > T.Shot.BestLookByS)
    {
        if (!Carrying)
        {
            const V2 Side = Across(Axis) * (((P.P - H.P) | Across(Axis)) < 0 ? -1. : 1.);
            return Run(H.P + Side * T.Partner.SpaceM + Axis * T.Partner.LeakWidthM);
        }
        if (Carrying && Delivery.Open && Delivery.Risk == 0 &&
            Deadline(V) > Delivery.Flight + T.Perfect + T.Decision.PerceptionS)
        {
            return PassToPartner();
        }
    }
    if(I!=V.Owner)
    {
        if (!V.BlockedAttempt && !HoopsAI::Transition(V) && !V.InFrontcourt(H.P) &&
            Gap(H.P, RimAt) > T.Shot.OrdinaryThreeMaxM + T.Partner.SpaceM)
        {
            // A trailer should sprint into a clean assist lane, not cross
            // through the handler to reach the opposite wing.
            const int Wing = P.P.Y > H.P.Y ? 1 : -1;
            const bool Perimeter = D.Ratings().ArcTarget() || D.ArcShot() >= D.InsideShot();
            return Run(Spot(V, Perimeter ? T.Partner.SpotsMWing : T.Partner.SpotsMDunker, Wing));
        }
        return false;
    }
    // A deep handler has no shot value. Only compare an open outlet
    // against that shot when it makes progress or creates a scoring look.
    if (!V.BlockedAttempt && V.Audit.Trio.Handler == I &&
        !V.Audit.Trio.Passes && Delivery.Open && !Delivery.Risk &&
        Deadline(V) > Delivery.Flight + T.Perfect + T.Decision.PerceptionS)
    {
        const bool Break = Gap(P.P, RimAt) > T.Shot.OrdinaryThreeMaxM &&
            Gap(Delivery.End, RimAt) + V.Speed(I,true) * (Delivery.Flight + T.Pass.BreakAdvantageS) <
            Gap(P.P, RimAt) && Gap(Delivery.End, RimAt) < T.Shot.OrdinaryThreeMaxM + T.Partner.SpaceM;
        // Keep genuine hit-aheads and let Attack find pressure relief.
        const bool Ahead = Gap(Delivery.End, RimAt) + T.Pass.AheadM < Gap(P.P, RimAt);
        const bool Advance = Delivery.OpenPoints || (V.InFrontcourt(P.P)
            ? !V.AfterLiveStop(T.Pass.OutletWindowS) || Ahead
            : Ahead && (V.InFrontcourt(Delivery.End) || HoopsAI::Transition(V) ||
                        V.Data[Partner].Handle > D.Handle));
        if (!Advance && !V.InFrontcourt(P.P) && !P.DeadDribble && !P.Hold && !P.Committed &&
            !Crowded(V,I,T.Pass.PressureM) && DriveToRim(R,N,T.DriveSpeed))
            return true;
        if (Break || (Advance && Delivery.Value >= Gate(V, Deadline(V)) &&
            Delivery.Value > R.BestShot().Utility))
            return PassToPartner();
    }
    return false;
}
