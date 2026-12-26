#include "Scouting.h"
#include "AITendencies.h"
#include "AIScreens.h"
#include "AIUltimateSpot.h"
#include "AIPower.h"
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
    auto& K=D.UltimatePrimary;
    V2 RimAt=V.Rim(V.Team), Axis(FMath::Sign(RimAt.X),0);
    auto Run=[&](V2 At) {
        N.Target=V.Bound(At); N.Urgent=true;
        N.JumpAt=N.ReachAt=-1;
        A[I].Route=ERoute::Space;
        return true;
    };
    bool Full=V.CanAfford(I,true);
    const bool Primed = V.Charge(I,true) >= V.ChargeCost(I,true) * T.Ability.PrimeFraction;
    if(!P.Free() || (V.Human==V.TeamOf(I) && I!=V.Selected)) return false;
    const auto Rivals = V.Opponents(I);
    const auto Mates = V.Teammates(I);
    FPlanRead R(V,I);
    const bool Carrying = I == V.Owner && V.Phase == EPlay::Carry;
    const FDelivery Delivery = Carrying ? R.Delivery() : FDelivery{};
    if(Full && R.Ultimate())
    {
        if (Harness && Carrying)
            for (int J : Rivals)
            {
                const auto &Q = V.A[J];
                UE_LOG(LogTemp, Display, TEXT("AI TELL live=%.3f owner=%d guard=%d seen=%.2f now=%.2f closing=%.2f free=%d wait=%.3f shield=%.3f"),
                    V.Live, I, J, Gap(P.P, Q.Prev), Gap(P.P, Q.P), Q.Velocity | Unit(P.P - Q.P),
                    int(Q.Free()), V.TeamReach[V.TeamOf(J)], P.Shield);
            }
        N.Edge.Ultimate=true;
        N.Edge.Move=V.TeamOf(I)==V.Team?Unit(RimAt-P.P):V2::ZeroVector;
        N.Edge.Stance=K=="GateSwat";
        return true;
    }
    if (V.TeamOf(I) != V.Team && OopDefense(*this, R))
        return true;
    if (Delivery.Mandatory)
        return false;
    if (Carrying && Full && K=="ShootingStar" && !V.Grace && !V.Victims &&
        !H.Hold && !H.Lay && !V.UltimateLaunchSpot(I) &&
        Deadline(V)>T.Shot.BestLookByS && (P.Caught<T.Partner.HoldS || Gap(P.P,RimAt)>V.ThreeLine()+1.))
    {
        // Aim halfway through the legal band, with room for the delayed read
        // on either side. Preserve the handler's lane on the way up court.
        const double Radius=V.ThreeLine()+.375;
        const double Wide=V.CornerThreeM>0 ? FMath::Min(Radius*.9,double(V.CornerThreeM)) : Radius*.9;
        const double Y=FMath::Clamp(double(P.P.Y),-Wide,Wide);
        return Run(RimAt-Axis*FMath::Sqrt(Radius*Radius-Y*Y)+V2(0,Y));
    }
    if (Carrying && UsePowerWindow(*this, R, Delivery))
        return true;
    // A banked ultimate without a legal trigger need not strand team POWER.
    const bool SkillReady = V.TeamSize != 3 && V.Ready(I) && (!Full || (PowerAtRisk(V, V.TeamOf(I)) &&
        (!Carrying || (!ProtectLead(V) && Deadline(V) > T.Shot.BestLookByS))));
    if(V.TeamOf(I)!=V.Team)
    {
        // Once the ball threatens the rim, guard it before anticipating an
        // outlet or leading a steal past the baseline. Legal counters above
        // still fire, and an actual pass gets the usual interception read.
        if (V.Phase==EPlay::Carry && (K=="LaneCutOutlet" || K=="FacingSnatch") &&
            (H.Lay || (Gap(H.P,RimAt)<=V.DunkLimits.RimAttackM &&
                (P.Mark==V.Owner || Gap(P.P,H.P)<=T.HandRange))))
            return false;
        // Track the deepest cutter for rim coverage and the assigned
        // receiver for a lane cut. A point defender shades the cutter.
        int Cutter = INDEX_NONE, Support = INDEX_NONE;
        for (int J : Rivals)
            if (J != V.Owner && (Cutter < 0 || Gap(V.A[J].P, RimAt) < Gap(V.A[Cutter].P, RimAt)))
                Cutter = J;
        for (int J : Mates)
            if (Support < 0 || Gap(V.A[J].P, H.P) < Gap(V.A[Support].P, H.P))
                Support = J;
        const int Receiver = P.Mark != V.Owner && Rivals.Contains(P.Mark) ? P.Mark : Cutter;
        // Iron Gate must be planted before contact. A hard drop into a
        // permanent stance leaves the arc uncovered. Track the roll outside
        // the restricted area, then brake as the handler enters the lane.
        if (K == "GateSwat" && Primed && !V.Ultimate && !P.Air)
        {
            const auto Cover = GateCoverage(V, I);
            const bool Flight = V.Phase == EPlay::Dunk || V.Phase == EPlay::Shot;
            const double Range = Gap(Flight ? V.Origin : H.P, RimAt);
            const double Depth = Gap(P.P, RimAt);
            const bool Close = Range <= D.UltimateThreatM;
            if (Full && Flight && Close && Depth <= D.UltimateRadiusM && V.Rising() &&
                (P.Plant > 0 || P.Velocity.Size() <= T.PlantSpeed))
            {
                N.Stance = N.Palm = true;
                N.JumpAt = -1;
                return true;
            }
            if (V.Phase == EPlay::Carry && !H.Lay && !H.Hold && !H.Committed &&
                Range > Cover.DropM)
            {
                const V2 Roll = V.A[Cutter].P;
                const V2 Line = Unit(Unit(H.P - RimAt) + Unit(Roll - RimAt) * Cover.RollWeight);
                const V2 At = RimAt + Line * Cover.ShowM;
                if (Gap(P.P, At) > T.Decision.ArrivalM)
                    return Run(At);
                N.Palm = true;
                return true;
            }
            if (Close && Depth <= D.UltimateRadiusM && V.Phase == EPlay::Carry)
            {
                N.Stance = N.Palm = true;
                N.JumpAt = -1;
                return true;
            }
        }
        if(V.Phase!=EPlay::Carry && V.Phase!=EPlay::Tell) return false;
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
        if(V.Phase==EPlay::Tell && !Full && (V.Data[V.Owner].BreakRadiusM>0) && Gap(P.P,RimAt)<3.5 && Gap(P.P,H.P)>T.StealRange)
            return Run(RimAt+Unit(P.P-RimAt)*4.);
        if (!Full)
            for (int J : Mates)
                if (V.CanAfford(J,true) && V.Data[J].UltimatePrimary == "CageStrip")
                {
                    // Only the nearest free teammate joins the trap.
                    int Helper = INDEX_NONE;
                    for (int L : V.Teammates(J))
                        if (V.A[L].Free() && (Helper < 0 || Gap(V.A[L].P,H.P) < Gap(V.A[Helper].P,H.P)))
                            Helper = L;
                    if (Helper == I)
                        return Run(H.P + Unit(P.P - H.P) * CageGap);
                }
        if (SkillReady && K == "ChasePin" && V.Phase == EPlay::Carry &&
            Gap(P.P, H.P) < 5 && Gap(H.P, RimAt) < 7 &&
            ((H.P - P.P) | (RimAt - H.P)) > 0 && (H.Velocity | Unit(RimAt - H.P)) > T.DriveSpeed)
        {
            N.Edge.Special = true;
            return true;
        }
        if (SkillReady && V.Phase == EPlay::Carry)
        {
            double GapH=Gap(P.P,H.P);
            if((K=="CageStrip" && GapH<5 && Gap(V.A[Support].P,H.P)<3) ||
               (K=="BlackoutPin" && GapH<4.5 && V.Facing(P,H.P) &&
                (H.Hold || (GapH > T.HandRange && Gap(H.P, RimAt) < T.Shot.OrdinaryThreeMaxM &&
                            Gap(H.P, RimAt) >= D.UltimateMinM && H.Velocity.Size() < T.DriveSpeed))) ||
               (K=="ChasePin" && GapH<5 && ((H.P-P.P)|(RimAt-H.P))>0 && (H.Committed || (H.Velocity|(RimAt-H.P))>0) && Gap(H.P,RimAt)<5))
            {N.Edge.Special=true; return true;}
        }
        // Shade the expected trigger before the next stop or shared award.
        // Keep ordinary contests available until the charge actually lands.
        if (Primed && !Full && !H.Hold && !H.Committed && V.Phase == EPlay::Carry)
        {
            if ((K == "GateSwat" || K == "RimCatch") && Gap(P.P, RimAt) > D.UltimateRadiusM)
                return Run(RimAt + Unit(H.P - RimAt) * T.Defense.HelpDepthM);
            if (K == "FacingSnatch" && P.Mark == V.Owner && !V.Ready(I))
                return Run(H.P + (RimAt-H.P).GetClampedToMaxSize(T.HandRange-T.Decision.ArrivalM));
            if (K == "LaneCutOutlet" && Gap(H.P, V.A[Receiver].P) >= D.UltimateMinLengthM)
                return Run(H.P + Unit(V.A[Receiver].P - H.P) * T.Partner.SpaceM);
        }
        if (!Full) return false;
        if(K=="RimCatch" || K=="GateSwat")
        {
            // Against a perimeter handler, cover the high roll first. Drop
            // inside on the perceived gather, with a short recovery step.
            const bool High = K == "RimCatch" && V.Phase == EPlay::Carry && !H.Hold &&
                !H.Committed && !H.Lay && Gap(H.P, RimAt) > T.Arc;
            const double Depth = High ? D.UltimateRadiusM - T.Decision.ArrivalM : T.Defense.HelpDepthM;
            V2 At = RimAt + Unit(H.P - RimAt) * Depth;
            if (Gap(P.P, At) < (High ? T.Decision.ArrivalM : .85) ||
                (K == "GateSwat" && Gap(P.P, RimAt) < 2.8))
            { N.Stance=true; N.Palm=true; return true; }
            return Run(At);
        }
        if (K == "FacingSnatch" && !H.Hold && !H.Lay && !H.Committed &&
            V.Phase == EPlay::Carry)
        {
            // Hijack's zone is 8 m, but the actual steal requires facing
            // the handler within 2 m. Stay in hand range on the strong hip.
            return Run(H.P + (RimAt-H.P).GetClampedToMaxSize(T.HandRange-T.Decision.ArrivalM));
        }
        if (K == "BlackoutPin" && V.Phase == EPlay::Carry)
        {
            // Face the shooting pocket without overrunning a retreat dribble.
            const V2 At = H.P + Unit(RimAt - H.P) * PinGap;
            if (Gap(P.P, At) > T.Defense.RecoveredM)
                return Run(At);
            N.Palm = N.Stance = true;
            return true;
        }
        if (K == "CageStrip")
            return Run(H.P + Unit(RimAt - H.P) * CageGap);
        if(K=="FacingSnatch")
            return Run(H.P+Unit(RimAt-H.P)*1.25);
        if(K=="ChasePin") return Run(H.P-Unit(RimAt-H.P)*TrailGap);
        if (K == "LaneCutOutlet")
        {
            // Shade the receiver half of the remaining segment. The ball
            // travels several metres before a new pass can be perceived.
            V2 Lane = V.Lead(V.A[Receiver]) - H.P;
            if (Lane.Size() < D.UltimateMinLengthM)
                return false;
            return Run(H.P + Lane * LaneShade);
        }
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
    auto SpaceAt = [&](V2 At) { return Gap(At, V.A[ClosestRival(V, I, At)].P); };
    auto Clearance = [&](V2 From, V2 To) {
        double Best = UE_BIG_NUMBER;
        for (int J : Rivals)
            Best = FMath::Min(Best, double(LineGap(V.A[J].P, From, To)));
        return Best;
    };
    auto& Mate=V.A[Partner];
    auto& Other=V.Data[Partner];
    const bool Feed = V.CanAfford(Partner,true) && Other.UltimatePoints &&
        (Other.UltimatePrimary != "SplitLaser" || V.Live - V.Takeaway < Other.UltimateWindowS);
    const bool Prepare = V.Charge(Partner,true) >= V.ChargeCost(Partner,true) * T.Ability.PrimeFraction;
    // First plan the next legal catch. Delivery sweeps the entire flight,
    // advances the defenders and runs the receiver's real Ultimate test.
    if (Carrying && Feed && Delivery.CreatesUltimate && Delivery.Risk <= T.Pass.MaxRisk)
    {
        return PassToPartner();
    }
    const bool BandPlay = K == "BreakawaySwing" || K == "UpAndUnder" || K == "PivotSpinDunk" ||
                          K == "DoubleSpinFade" || K == "ShammgodDunk";
    // If the clock permits only one action or the same defender has
    // contained the setup for a full hold, compare a release, dribble and
    // outlet using normal attack EV before trying another approach.
    if (Carrying && Full && BandPlay &&
        (Deadline(V) <= T.Shot.BestLookByS ||
         (P.Caught >= T.Partner.HoldS &&
          SpaceAt(P.P) <= T.HandRange)))
        return false;
    // Preview a legal catch while the meter is filling. This changes only
    // the receiver's route. The live feed and press still require full charge.
    const bool Stage = Full || (!Carrying && Primed && !Feed && !HoopsAI::Transition(V));
    const int Previous = Audit.EntryId[I] == V.Id ? 0 : Audit.EntrySide[I];
    auto RepeatCost = [&](V2 At) {
        return At.Y * Previous > T.Decision.ArrivalM ? T.Decision.PerceptionS : 0.f;
    };
    // Include both shoulders of a set screen, just as in normal Attack.
    const int Entries = T.Drive.AnglesDeg.Num() + (Mate.Route == ERoute::Set ? 2 : 0);
    if (BandPlay && Stage && !V.Grace && !V.Victims && !H.Hold && !H.Lay &&
        Deadline(V) > D.UltimateTellS + T.Decision.ReleaseMarginS)
    {
        // Find a legal pocket before asking for a feed. Sample both sides
        // of the paint, the gap between helpers and each defender's hip.
        // Gameplay owns the actual pressure, facing and fade-footprint tests.
        FMatch Probe = V;
        // A hypothetical pocket was not the ball location at the last read.
        // Recheck an existing close at the live press, never rewind a forecast.
        Probe.Audit.SampleAge = 0;
        Probe.Owner = I;
        Probe.A[I].Meter = V.ChargeCost(I,true);
        const double Near = D.UltimateMinM + T.Decision.ArrivalM;
        const double Far = D.UltimateMaxM - T.Decision.ArrivalM;
        double Cost = UE_BIG_NUMBER;
        V2 Pocket = P.P;
        auto Consider = [&](V2 SpotAt)
        {
            const V2 At = UltimatePocket(V, I, RimAt + Unit(SpotAt - RimAt) * FMath::Clamp(Gap(SpotAt, RimAt), Near, Far));
            if (V.Bound(At) != At || SpaceAt(At) < T.Gap + T.Drive.PlantBufferM)
                return;
            const double Flight = Carrying ? 0. : Gap(At, H.P) / V.DeliverySpeed(V.Owner,At,false,false,ScreenPassBonus(V,I));
            const double Travel = Gap(P.P, At) / V.Speed(I);
            const double Clear = Clearance(H.P, At);
            // Leave room for the nearest defender to close during the catch
            // read. A short pass which strands the scorer is not the best cut.
            const double Space = SpaceAt(At);
            const double Buffer = T.HandRange + V.Speed(I) * T.Decision.PerceptionS;
            const double Pressure = Carrying ? 0. : FMath::Max(0., Buffer - Space);
            const double Score = Travel + Flight + RepeatCost(At) +
                (Pressure + FMath::Max(0., T.Pass.OpenM - Clear)) / V.Speed(I);
            if (Score >= Cost || (!Carrying && Gap(H.P, At) <= T.Pass.OpenM))
                return;
            Probe.A[I].P = At;
            if (!FPlanRead(Probe, I).Ultimate())
                return;
            Cost = Score;
            Pocket = At;
        };
        Consider(P.P);
        for (int J : Rivals)
            for (int L : Rivals)
                if (J < L) Consider((V.A[J].P + V.A[L].P) * .5);
        for (int Sign : {-1, 1})
        {
            for (const auto* Pair : {&T.Partner.SpotsMWing, &T.Partner.SpotsMCorner, &T.Partner.SpotsMDunker})
                Consider(Spot(V, *Pair, Sign));
            for (int J : Rivals)
            {
                const V2 Rival = V.A[J].P;
                const V2 Out = Unit(Rival - RimAt);
                const double Offset = FMath::Max(double(T.Gap + T.Drive.PlantBufferM),
                                                  double(D.UltimateRangeM - T.Decision.ArrivalM));
                Consider(Rival + Unit(Out + Across(Out) * Sign) * Offset);
            }
        }
        if (Cost < UE_BIG_NUMBER)
        {
            if (!Carrying)
                return Run(Pocket);
            // Recheck at every decision. Never cut through a set body to
            // force an activation. Give a directly usable lane priority.
            double Best = Gap(P.P, Pocket), ReadyCost = UE_BIG_NUMBER;
            V2 Target = P.P;
            const auto Look = R.BestShot();
            if (!Look.Risk && Look.Utility > 0 && Look.EV >= Gate(V, Deadline(V)) &&
                Look.Utility >= Delivery.Value)
                return false;
            for (int Index = 0; Index < Entries; ++Index)
            {
                const auto Lane = R.Lane(Index);
                if (Lane.Index < 0) continue;
                Probe.A[I].P = Lane.Target;
                const double ToPocket = Gap(Lane.Target, Pocket);
                const double CostS = ToPocket / V.Speed(I) + RepeatCost(Lane.Target);
                if (CostS < ReadyCost && FPlanRead(Probe, I).Ultimate())
                {
                    Target = Lane.Target;
                    ReadyCost = CostS;
                }
                if (ReadyCost == UE_BIG_NUMBER && ToPocket + T.Decision.ArrivalM < Best)
                {
                    Target = Lane.Target;
                    Best = ToPocket;
                }
            }
            if (ReadyCost == UE_BIG_NUMBER && Delivery.Open && Delivery.Risk == 0 &&
                Mate.Free() && V.Passer != Partner && !HoopsAI::Transition(V) &&
                Deadline(V) > 2 * Delivery.Flight + T.Pass.ReturnLockS + D.UltimateTellS + Cost &&
                Delivery.Value > FMath::Max(Look.Utility, R.BestShot(true).Utility) &&
                SpaceAt(P.P) <= T.HandRange)
            {
                // Give and go only for a viable cut. Re-evaluate the
                // receiver and the return lane after possession changes.
                return PassToPartner();
            }
            if (Target != P.P)
                return Run(Target);
        }
    }
    if (!Carrying && Stage && D.UltimatePoints && !H.Hold && !H.Lay &&
        (K == "VerticalMonsterDunk" || K == "ApexThree"))
    {
        // Work off the handler's shoulder toward a legal catch point.
        double Best = UE_BIG_NUMBER;
        V2 Target = P.P;
        for (int Side : {-1, 1})
            for (const auto *Pair : {&T.Partner.SpotsMWing, &T.Partner.SpotsMCorner, &T.Partner.SpotsMDunker})
            {
                V2 At = Spot(V, *Pair, Side);
                if (K == "ApexThree" && (V.TeamSize == 3 ? !V.OrbitalRange(At) :
                    Gap(At, RimAt) < D.UltimateArcM + T.Decision.ArrivalM))
                    continue;
                if (K == "VerticalMonsterDunk")
                    At = RimAt + Unit(At - RimAt) * FMath::Min(Gap(At, RimAt), double(D.UltimateMaxM - T.Decision.ArrivalM));
                const double PassM = Gap(At, H.P);
                if (PassM <= T.Pass.OpenM || V.Bound(At) != At)
                    continue;
                const float Arrive = FMath::Max(float(ETA(V, I, At)), float(PassM / V.DeliverySpeed(V.Owner,At,false,false,ScreenPassBonus(V,I)))) + T.Decision.PerceptionS;
                if (Arrive >= Best || Arrive + D.UltimateTellS >= Deadline(V))
                    continue;
                FMatch Catch = V;
                Catch.Audit.SampleAge = 0;
                Catch.Live += Arrive;
                Catch.Time -= Arrive;
                Catch.Clock -= Arrive;
                Catch.Owner = I;
                Catch.A[I].Meter = V.ChargeCost(I,true);
                Catch.A[I].P = At;
                Catch.A[I].Caught = T.Decision.PerceptionS;
                Catch.A[I].Velocity = Unit(At - P.P) * V.Speed(I,true);
                if (!FPlanRead(Catch, I).Ultimate())
                    continue;
                const double Lane = Clearance(H.P, At);
                const double Cost = Arrive + RepeatCost(At) + FMath::Max(0., T.Pass.OpenM - Lane) / V.Speed(I);
                if (Cost < Best)
                {
                    Best = Cost;
                    Target = At;
                }
            }
        if (Best < UE_BIG_NUMBER)
            return Run(Target);
    }
    // React to two bodies on the ball, independent of their kits or meters.
    int Nearby = 0;
    for (int J : Rivals)
        if (Gap(H.P,V.A[J].P) <= TrapRelief && V.A[J].Free()) ++Nearby;
    if (Nearby >= 2 && !H.Hold && Deadline(V) > T.Shot.BestLookByS)
    {
        if (!Carrying && !Full)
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
        if (Other.UltimatePrimary == "BlindGlassLob" || Other.UltimatePrimary == "SplitLaser")
        {
            int Target = V.UltimatePartner(V.Owner, Unit(RimAt - H.P));
            if (Target < 0)
                for (int J : V.Teammates(V.Owner))
                    if (V.A[J].Free() && (Target < 0 || Gap(V.A[J].P,RimAt) < Gap(V.A[Target].P,RimAt)))
                        Target = J;
            if (Target != I) return false;
        }
        // Split Laser expires on the takeaway clock. Outside that window
        // a banked charge must not keep the lob receiver out of the paint.
        if (Feed && Other.UltimatePrimary == "SplitLaser")
            return Run(Spot(V, T.Partner.SpotsMDunker, P.P.Y > 0 ? 1 : -1));
        if (Other.UltimatePrimary == "BlindGlassLob" && (Prepare || V.Ready(V.Owner)) &&
            (!Full || (K == "SplitLaser" && V.Live - V.Takeaway > D.UltimateWindowS)))
        {
            // Sprint to the nearest legal edge of the catch circle. Use
            // the far side only when the near edge is inside pass length.
            const V2 Direction = Unit(P.P - RimAt);
            V2 SpotAt = InsideArcTarget(V, RimAt + Direction * (Other.UltimatePartnerRimM - T.Decision.ArrivalM), T.Decision.ArrivalM);
            if (Gap(SpotAt, H.P) < Other.UltimateMinLengthM + T.Decision.ArrivalM)
                SpotAt = Spot(V, T.Partner.SpotsMDunker, H.P.Y > 0 ? -1 : 1);
            return Run(SpotAt);
        }
        if (!Primed && !Prepare && H.P.X * Axis.X < 0 && !V.BlockedAttempt &&
            !(K == "ApexThree" && V.Ready(I)) &&
            Gap(H.P, RimAt) > T.Shot.OrdinaryThreeMaxM + T.Partner.SpaceM)
        {
            // A trailer should sprint into a clean assist lane, not cross
            // through the handler to reach the opposite wing.
            const int Wing = P.P.Y > H.P.Y ? 1 : -1;
            const bool Perimeter = D.UltimatePoints || K == "FacingSnatch";
            return Run(Spot(V, Perimeter ? T.Partner.SpotsMWing : T.Partner.SpotsMDunker, Wing));
        }
        if ((V.BlockedAttempt || V.Plans[V.Owner].Escapes >= 2) && !Full && !Feed)
            return false;
        if (Prepare && Other.UltimatePrimary == "SplitLaser" && V.Live - V.Takeaway < Other.UltimateWindowS)
            return Run(InsideArcTarget(V, RimAt - Axis * 2. + V2(0, P.P.Y), T.Decision.ArrivalM));
        const double Weak = H.P.Y >= 0 ? -1. : 1.;
        if (V.TeamSize != 3 && (Primed || V.Ready(I)) && K == "ApexThree")
        {
            // A short pop is enough to reset Orbital Three. Stay on the
            // legal side of the arc for Left Margin if still charging.
            V2 Target = Spot(V, T.Partner.SpotsMWing, int(Weak));
            double Merit = -UE_BIG_NUMBER;
            for (int Sign : {int(Weak), -int(Weak)})
                for (const auto *Pair : {&T.Partner.SpotsMWing, &T.Partner.SpotsMCorner})
                {
                    const V2 At = Spot(V, *Pair, Sign);
                    const double Lane = Clearance(H.P, At);
                    const double Value = FMath::Min(Lane, double(T.Pass.OpenM)) - ETA(V, I, At);
                    if (Gap(At, H.P) > T.Pass.OpenM && Value > Merit)
                    {
                        Target = At;
                        Merit = Value;
                    }
                }
            return Run(Target);
        }
        if (Primed && K == "PartnerMonsterDunk")
        {
            const V2 Wing = RimAt - Axis * 7.6 + V2(0, Weak * 4.6);
            // Flash toward the inbound first if the handler is still deep.
            // The carrier can run the rest of the way into her target band.
            if (Full && Gap(H.P, RimAt) > 14 && V.Live - V.ControlAt < T.Partner.HoldS)
                return Run(H.P + Axis * T.Partner.SpaceM + V2(0, Weak * T.Partner.LeakWidthM));
            return Run(UltimatePocket(V, I, Wing));
        }
        if (Primed && K == "BlindGlassLob")
            return Run(UltimatePocket(V, I, RimAt - Axis * 10. + V2(0, Weak * 3.)));
        if (Other.UltimatePrimary == "BlindGlassLob" && V.Ready(Partner) && Gap(H.P, RimAt) < 12)
            return Run(Spot(V, T.Partner.SpotsMDunker, int(Weak)));
        if (Primed && K == "SplitLaser" && V.Live - V.Takeaway < D.UltimateWindowS)
            return Run(Axis * (V.TeamSize == 3 ? T.Partner.SpaceM : -7.) + V2(0, Weak * 4.));
        if (Primed && K == "VerticalMonsterDunk")
        {
            // Start the catch window on an open elbow. Prefer the short
            // return pass when both sides have an equally clear lane.
            V2 Target = RimAt - Axis * 5. + V2(0, Weak * 3.);
            double Best = -UE_BIG_NUMBER;
            for (double Sign : {Weak, -Weak})
                for (double Depth : {3., 5.})
                {
                    const V2 At = RimAt - Axis * Depth + V2(0, Sign * 3.);
                    const double Lane = Clearance(H.P, At);
                    const double Value = FMath::Min(Lane, double(T.Pass.OpenM)) -
                                         ETA(V, I, At) - Gap(H.P, At) / V.DeliverySpeed(V.Owner,At,false,false,ScreenPassBonus(V,I));
                    if (Gap(H.P, At) > T.Pass.OpenM && Value > Best)
                    {
                        Best = Value;
                        Target = At;
                    }
                }
            return Run(Target);
        }
        if (Full && BandPlay)
        {
            // Receive in the live scoring band on the weak side. The
            // carrier still checks pressure and exposure on the catch.
            const V2 Wing = Spot(V, T.Partner.SpotsMWing, int(Weak));
            return Run(UltimatePocket(V, I, RimAt + Unit(Wing - RimAt) * (D.UltimateMaxM - T.Decision.ArrivalM)));
        }
        return false;
    }
    const bool Waiting = !Full || !D.UltimatePoints ||
        (K == "SplitLaser" && V.Live - V.Takeaway > D.UltimateWindowS);
    // A clean scoring feed can fill the finisher and passer together.
    // Do not burn that assist window with a long setup or another dribble.
    if (Feed && !Delivery.CreatesUltimate && Mate.Free() &&
        (Other.UltimatePrimary == "VerticalMonsterDunk" || (V.TeamSize != 3 && Other.UltimatePrimary == "ApexThree")) &&
        P.Caught < T.Ability.ClutchHoldMaxS && Deadline(V) > T.Shot.BestLookByS &&
        !V.Grace && !V.Victims && !Full)
    {
        // Pull the on-ball mark across the passing lane to free the cutter.
        // Use only swept routes and recheck the flight every decision.
        const V2 To = V.Lead(Mate);
        double Best = -UE_BIG_NUMBER;
        V2 Target = P.P;
        for (int Index = 0; Index < T.Drive.AnglesDeg.Num(); ++Index)
        {
            const auto Lane = R.Lane(Index);
            if (Lane.Index < 0) continue;
            const double GapM = Clearance(Lane.Target, To);
            const double Value = FMath::Min(GapM, double(T.Pass.OpenM)) - Gap(Lane.Target, To) / V.DeliverySpeed(V.Owner,To,false,false,ScreenPassBonus(V,Partner));
            if (Value > Best)
            {
                Target = Lane.Target;
                Best = Value;
            }
        }
        if (Best > -UE_BIG_NUMBER)
            return Run(Target);
    }
    // A first assist can build charge without another contested drive.
    // Never restart this play on the catch. Attack owns all reversals.
    if (!Full && !Feed && !V.BlockedAttempt && V.Audit.Trio.Handler == I &&
        !V.Audit.Trio.Passes && Delivery.Open && !Delivery.Risk &&
        Deadline(V) > Delivery.Flight + T.Perfect + T.Decision.PerceptionS)
    {
        const bool Break = Gap(P.P, RimAt) > T.Shot.OrdinaryThreeMaxM &&
            Gap(Delivery.End, RimAt) + V.Speed(I,true) * (Delivery.Flight + T.Pass.BreakAdvantageS) <
            Gap(P.P, RimAt) && Gap(Delivery.End, RimAt) < T.Shot.OrdinaryThreeMaxM + T.Partner.SpaceM;
        // On a live recovery a trailing guard can look valuable simply
        // because the handler is too far out to shoot. Take the open
        // shoulder first. Attack can still find relief if the lane closes.
        const bool Advance = V.TeamSize != 3 || !V.AfterLiveStop(T.Pass.OutletWindowS) ||
            Delivery.OpenPoints || Gap(Delivery.End, RimAt) + T.Pass.AheadM < Gap(P.P, RimAt);
        if (!Advance && !V.InFrontcourt(P.P) && !P.DeadDribble && !P.Hold && !P.Committed &&
            !Crowded(V,I,T.Pass.PressureM) && DriveToRim(R,N,T.DriveSpeed))
            return true;
        if (Break || (Advance && Delivery.Value >= Gate(V, Deadline(V)) &&
            Delivery.Value > R.BestShot().Utility && Delivery.Value > R.BestShot(true).Utility))
            return PassToPartner();
    }
    if (Feed && Waiting && Delivery.Open &&
        (Other.UltimatePrimary != "SplitLaser" ||
         V.Live - V.Takeaway + Delivery.Flight + T.Decision.PerceptionS < Other.UltimateWindowS) &&
        (Other.UltimatePrimary != "VerticalMonsterDunk" || Gap(Delivery.End, RimAt) <= Other.UltimateMaxM))
    {
        return PassToPartner();
    }
    // Create a passing angle before settling for a contested jumper.
    // A moving screen or a late clock must not turn this into a holding loop.
    if (Feed && Waiting && !Delivery.Open &&
        Mate.Free() && P.Caught < T.Ability.ClutchHoldMaxS &&
        Deadline(V) > T.Shot.BestLookByS && !V.Grace && !V.Victims &&
        (Other.UltimatePrimary != "SplitLaser" || V.Live - V.Takeaway < Other.UltimateWindowS))
    {
        const V2 Catch = V.Lead(Mate);
        double Best = Clearance(P.P, Catch) + T.Decision.ArrivalM;
        V2 Aim = P.P;
        for (int Index = 0; Index < T.Drive.AnglesDeg.Num(); ++Index)
        {
            auto Lane = R.Lane(Index);
            if (Lane.Index < 0 || Gap(Lane.Target, RimAt) > Gap(P.P, RimAt) + T.Decision.ArrivalM)
                continue;
            const double Value = Clearance(Lane.Target, Catch);
            if (Value > Best)
            {
                Best = Value;
                Aim = Lane.Target;
            }
        }
        if (Aim != P.P)
            return Run(Aim);
    }
    // A charged handler gets the first safe setup lane before an ordinary
    // signature. Time-limited triggers fall back to normal play on expiry.
    if (Full && D.UltimatePoints && !V.Grace && !V.Victims &&
        Deadline(V) > D.UltimateTellS + T.Decision.RolloutS)
    {
        double Best = -UE_BIG_NUMBER;
        V2 Target = P.P;
        for (int Index = 0; Index < Entries; ++Index)
        {
            const auto Lane = R.Lane(Index);
            if (Lane.Index < 0) continue;
            FMatch End = V;
            End.Audit.SampleAge = 0;
            const float Dt = T.Decision.RolloutS;
            End.Live += Dt;
            End.Time -= Dt;
            End.Clock -= Dt;
            // Roll the mark and help forward as well. A defender moving
            // out of the play may vacate a pocket during our first stride.
            for (int J : Rivals)
                for (float Left = Dt; Left > UE_SMALL_NUMBER; )
                {
                    const float Step = FMath::Min(Left, 1 / T.Verification.SimulationHz);
                    Project(V, J, End.A[J], Step);
                    Left -= Step;
                }
            End.TeamReach[1 - V.Team] = FMath::Max(0.f, V.TeamReach[1 - V.Team] - Dt);
            End.A[I].Shield = FMath::Max(0.f, P.Shield - Dt);
            End.A[I].P = Lane.Target;
            End.A[I].Stationary = 0;
            End.A[I].Caught += Dt;
            End.A[I].Velocity = Unit(Lane.Target - P.P) * V.Speed(I,Lane.Sprint);
            if (!FPlanRead(End, I).Ultimate()) continue;
            const float Value = Lane.Value - (RepeatCost(Lane.Target) > 0 ? T.Decision.SwitchGain : 0.f);
            if (Value > Best)
            {
                Best = Value;
                Target = Lane.Target;
            }
        }
        if (Best > -UE_BIG_NUMBER)
            return Run(Target);
    }
    auto PoweredFeed = [&](const FDelivery &Option) {
        N.Edge.Special = true;
        N.Edge.PassTarget = Option.Receiver;
        N.Edge.Move = Unit(Option.End - P.P);
        return true;
    };
    if (SkillReady && K == "SplitLaser" && V.AfterLiveStop(D.SignatureWindowS) && P.P.X * Axis.X < 0)
    {
        // Riptide chooses its lead point after the exposed wind-up.
        FMatch Release = V;
        Release.Clock -= .18f;
        Release.Time -= .18f;
        for (int J : V.Players())
        {
            if (J == I) continue;
            for (float Left = .18f; Left > UE_SMALL_NUMBER;)
            {
                float Dt = FMath::Min(Left, 1 / T.Verification.SimulationHz);
                Project(V, J, Release.A[J], Dt);
                Left -= Dt;
            }
        }
        auto Pass = FPlanRead(Release, I).Delivery(true);
        if (Pass.Open && Pass.Risk == 0 && Gap(Pass.End, RimAt) + T.Pass.AheadM < Gap(P.P, RimAt))
            return PoweredFeed(Pass);
    }
    if (SkillReady && D.SkillKit() == "luana_ferraz" && V.AfterLiveStop(D.SignatureWindowS) &&
        Gap(P.P, RimAt) > D.SignatureValue)
    {
        for (double Lateral : {0., .6, -.6})
        {
            V2 Dir = Unit(Axis + V2(0, Lateral));
            V2 End = P.P + Dir * D.SignatureValue;
            if (End != V.Bound(End) || Clearance(P.P, End) <= T.Gap + T.Drive.PlantBufferM)
                continue;
            N.Edge.Special = true;
            N.Edge.Move = Dir;
            return true;
        }
    }
    if (SkillReady && K == "BlindGlassLob")
    {
        const auto Lob = R.Delivery(true);
        if (Lob.Open || (Lob.Cut && Lob.Risk == 0))
            return PoweredFeed(Lob);
    }
    if (!Full || !D.UltimatePoints || V.Grace > 0 || V.Victims)
        return false;
    if (((V.TeamSize != 3 && K == "ApexThree") || K == "VerticalMonsterDunk") && P.Caught > D.UltimateCatchS)
    {
        if (Delivery.Open && Delivery.Risk <= T.Pass.MaxRisk &&
            Deadline(V) > 2 * Delivery.Flight + T.Pass.ReturnLockS + D.UltimateTellS)
        {
            return PassToPartner();
        }
        return false;
    }
    // Bound the setup by this touch, including a transfer after a rebound.
    if (P.Caught > T.Pass.OutletWindowS + T.Partner.VInS && K != "PartnerMonsterDunk")
        return false;
    double Side=P.P.Y<0?-1.:1.;
    if (K == "BlindGlassLob")
    {
        // An available lob already fired above. On the final push the
        // receivers sprint ahead. Advance with them while the window forms.
        if (NeedAdvanceTarget(V) || Deadline(V) <= T.Shot.BestLookByS) return false;
        // Preserve the minimum pass length. Space away from the lane
        // defender while the roller gets inside the catch radius.
        const V2 Wing = Unit(P.P - RimAt);
        const double Depth = FMath::Max(double(D.UltimateMinM + T.Decision.ArrivalM),
            Gap(Mate.P, RimAt) + D.UltimateMinLengthM);
        const double TargetDepth = FMath::Clamp(Gap(P.P, RimAt), double(D.UltimateMinM + T.Decision.ArrivalM), Depth);
        return Run(UltimatePocket(V, I, RimAt + Wing * TargetDepth));
    }
    if(K=="SplitLaser" && V.Live-V.Takeaway<D.UltimateWindowS && P.P.X*Axis.X<0)
    {
        if (V.TeamSize == 3) return false; // Ordinary bring-up advances to the legal half.

        const V2 Lead = V.Lead(Mate) - Axis * (D.UltimateLeadM + T.Decision.ArrivalM);
        return Run(V2(FMath::Min(Lead.X * Axis.X, P.P.X * Axis.X) * Axis.X, Side * T.Partner.LeakWidthM));
    }
    if (K == "PartnerMonsterDunk" || BandPlay)
    {
        // Approach the nearest legal band instead of running to a fixed
        // wing behind a defender. Stop searching if no swept route improves it.
        auto BandGap = [&](V2 At) {
            const double Range = Gap(At, RimAt);
            if (V.TeamSize == 3 && V.UltimateDunks(K) &&
                (!V.InsideDunkArc(At) || !V.UltimateNear(I, Range)))
            {
                const V2 Goal = UltimatePocket(V, I, RimAt + Unit(At - RimAt) *
                    FMath::Max(double(Range), double(D.UltimateMinM + T.Decision.ArrivalM)));
                return double(Gap(At, Goal));
            }
            if (V.TeamSize == 3 && K == "ShammgodDunk") return 0.;
            return FMath::Max3(double(D.UltimateMinM) - Range, Range - D.UltimateMaxM, 0.);
        };
        double Best = BandGap(P.P);
        V2 Target = P.P;
        for (int Index = 0; Index < Entries; ++Index)
        {
            const auto L = R.Lane(Index);
            if (L.Index >= 0 && BandGap(L.Target) < Best)
            {
                Best = BandGap(L.Target);
                Target = L.Target;
            }
        }
        return Target != P.P && Run(Target);
    }
    if(K=="VerticalMonsterDunk" && P.Caught<D.UltimateCatchS) return Run(RimAt-Axis*4.+V2(0,Side*2));
    return false;
}
