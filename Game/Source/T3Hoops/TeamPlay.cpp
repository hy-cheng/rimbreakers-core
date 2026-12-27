#include "AITendencies.h"
#include "AITravel.h"
#include "RimProtection.h"
#include "DunkFlight.h"
#include "TrioPlay.h"
#include "FinishRead.h"
#include "AIScreens.h"
#include "AIAdvantage.h"
#include "AIShotTiming.h"
#include "AIDriveKick.h"
#include "CourtReport.h"

namespace HoopsAI
{
// The wide receiver advances on a diagonal, checks back level with the
// handler during the probe, then releases again. Prefer an open lane.
V2 OutletSpot(const FMatch &M, const FTrioCall &Call)
{
    const auto &B = M.T.Partner;
    const V2 Hoop = M.Rim(M.Team);
    const V2 Ball = M.A[M.Owner].P;
    if (Gap(Ball, Hoop) <= B.SetRangeM + B.SpaceM)
        return Spot(M, B.SpotsMCorner, Call.Side);
    const float Age = M.Live - Call.Started;
    const V2 Level = Ball + V2(0, Call.Side * B.SpaceM);
    if (Age >= B.ProbeS && Age < B.AttackS)
        return M.Bound(Level);
    for (float Lead : {B.SpaceM, B.LaneClearM})
    {
        const V2 At = M.Bound(Level + Unit(Hoop) * Lead);
        bool Open = true;
        for (int J : M.RivalOrder(M.Owner))
            if (Gap(M.A[J].P, At) <= M.T.Pass.OpenM || LineGap(M.A[J].P, Ball, At) <= B.DenyLaneM)
                Open = false;
        if (Open) return At;
    }
    return M.Bound(Level + Unit(Hoop) * B.LaneClearM);
}

// Read the runner's path, not the passing lane. A cut can draw a tag
// even when the passer has no lob, no angle or no free hand yet.
int OpenRimCutter(const FMatch &G, const FMatch &M)
{
    const auto &T = M.T;
    const auto &B = T.Partner;
    const auto &Set = G.Audit.Set;
    if (M.Phase != EPlay::Carry || M.Ultimate || M.BlockedAttempt ||
        (Set.Trip == M.Id && Set.Phase >= 0 && Set.Exit == FSetCall::None) ||
        Transition(M) || NeedAdvanceTarget(M) || Deadline(M) <= T.Shot.BestLookByS ||
        (LastTrip(M) && M.Score[1 - M.Team] - M.Score[M.Team] == T.Outside))
        return INDEX_NONE;

    const auto &H = M.A[M.Owner];
    const V2 Rim = M.Rim(M.Team);
    const auto Mates = M.Teammates(M.Owner);
    const double Range = Gap(H.P, Rim);
    if (H.Hold || H.Committed || H.Lay || H.Post.Active || !M.InFrontcourt(H.P) ||
        Range > B.SetRangeM || Range <= T.Defense.HelpInM || Driving(M))
        return INDEX_NONE;
    for (int J : Mates)
        if (ScreenInProgress(G.A[J], G.Plans[J])) return INDEX_NONE;

    // The defense closing the window is a successful rotation. Finish the
    // run and let the handler re-evaluate, instead of reversing into a pick.
    const int Active = G.Audit.RimCutter;
    if (M.IsTeammate(M.Owner, Active) && !G.HumanControlled(Active) &&
        G.Plans[Active].Id == M.Id && G.Plans[Active].Owner == M.Owner &&
        G.A[Active].Route == ERoute::Backdoor && G.A[Active].Cut > 0 &&
        M.CanReceive(Active) && !M.A[Active].Stun)
        return Active;
    if (ClearForDrive(M)) return INDEX_NONE;

    // Leave the first step to the handler, even before it reaches drive
    // speed. A stationary dribble move still gives the cutter a head start.
    const double Advance = (H.Velocity | Unit(Rim - H.P)) * T.Decision.MinHoldS;
    if (!H.DeadDribble && (Advance > T.Decision.ArrivalM || (H.Free() && M.Open(M.Owner))))
        return INDEX_NONE;

    int Best = INDEX_NONE;
    for (int I : Mates)
    {
        const auto &P = M.A[I];
        const auto &D = M.Data[I];
        const auto &Role = G.A[I];
        const auto &Other = M.A[Mates[0] == I ? Mates[1] : Mates[0]];
        if (Role.Cut || (Role.RouteTime > 0 && Role.Route != ERoute::Space && Role.Route != ERoute::Leak) ||
            Gap(P.P, Rim) < B.SpaceM) return INDEX_NONE;
        if (G.HumanControlled(I) || !P.Free() || P.Stun || P.Sealed || Role.Cool ||
            !M.CanReceive(I) || !M.InFrontcourt(P.P) || Gap(P.P, Rim) > M.ThreeLine() + B.LaneClearM ||
            P.Velocity.Size() > T.DriveSpeed || D.InsideShot() < 75 || D.ArcShot() >= T.Defense.ShooterRange ||
            Gap(P.P, H.P) < B.SpaceM || LineGap(H.P, P.P, Rim) < B.LaneClearM ||
            LineGap(Other.P, P.P, Rim) < B.LaneClearM ||
            !M.Open(I) || Gap(P.P, M.A[ClosestRival(M, I, P.P)].P) < T.Defense.LowGapM ||
            G.ContinueChoice(M, I))
            continue;
        if (Best < 0 || D.InsideShot() > M.Data[Best].InsideShot()) Best = I;
    }
    return Best;
}

bool RunRimCut(FMatch &G, const FPlanRead &R)
{
    const auto &M = R.M;
    const int I = R.I, Cutter = G.Audit.RimCutter;
    if (Cutter < 0 || M.Phase != EPlay::Carry || !M.IsTeammate(M.Owner, I) ||
        !M.IsTeammate(M.Owner, Cutter) || !R.P.Free() || R.P.Stun || G.HumanControlled(I))
        return false;
    auto &P = G.A[I];
    auto &N = G.Plans[I];
    const auto &B = R.T.Partner;
    const auto &H = M.A[M.Owner];
    if (I != Cutter)
    {
        // Keep a spaced outlet available. Don't arrest another player's run.
        if (Gap(P.P, R.Hoop) < B.SpaceM || Gap(P.P, H.P) < B.SpaceM ||
            P.Velocity.Size() > R.T.DriveSpeed) return false;
        N.Target = P.P;
        N.FeedFacing = Unit(H.P - P.P);
        return true;
    }
    if (P.Route != ERoute::Backdoor || !P.Cut)
    {
        // Time the entry to the visible end of a dribble move, including a
        // read by the passer. Recheck the opening until the first real step.
        const V2 To = Unit(R.Hoop - P.P);
        if (H.CrossAge > 0)
        {
            const double Run = TravelTime(M, I, P.Velocity | To, Gap(P.P, R.Hoop) - B.SpaceM, P.Fuel);
            const double Ready = M.MoveTiming(H.MoveClip).BreakResolveS - H.CrossAge;
            if (Ready + R.T.Decision.PerceptionS > Run)
            {
                N.Target = P.P;
                N.FeedFacing = Unit(H.P - P.P);
                return true;
            }
        }
        P.Route = ERoute::Backdoor;
        P.Destination = R.Hoop - To * B.LaneClearM;
        P.RouteTime = P.Cut = FMath::Max(B.CutS, ETA(M, I, P.Destination) + R.T.Decision.PerceptionS);
        P.Cool = P.Cut + B.CutCooldownS;
    }
    N.Target = P.Destination;
    N.Urgent = N.Run = true;
    return true;
}

void Support(FMatch &G, const FPlanRead &R, float Dt)
{
    auto &M = R.M;
    auto &T = M.T;
    auto &B = T.Partner;
    int I = R.I;
    auto &N = G.Plans[I];
    auto &P = G.A[I];
    auto &H = M.A[M.Owner];
    auto &Q = M.A[P.Mark];
    V2 Hoop = R.Hoop, Dir = Unit(Hoop - H.P), Side = Across(Dir);
    const auto &Call = M.Audit.Trio;
    const auto Mates = M.Teammates(M.Owner);
    const bool Roller = IsScreenRoller(M, I);
    const bool High = Roller && M.IsPlayer(Call.Wing);
    const int Weak = High ? -Call.Side : Call.Side;
    V2 Home = High ? Call.High : Call.Wide;
    const V2 Far = Spot(M, B.SpotsMDunker, Weak);
    const double Range = Gap(H.P, Hoop);
    const bool Drive = Driving(M);
    if (M.Phase == EPlay::Pass)
    {
        if (M.PassReceiver==I && P.Route==ERoute::PostSeal && P.RouteTime>0 &&
            Gap(P.P,M.Goal)<=T.Pass.CatchReachM)
        {
            N.Target=P.P;
            N.Run=N.Urgent=false;
            return;
        }
        const bool StayInside=InsideFirst(M,I) && !ScreenInProgress(P,N) &&
            M.InFrontcourt(H.P) && !P.Cut && Gap(P.P,Hoop)<4.6 && Gap(P.P,M.Goal)>2.7;
        N.Target = M.PassReceiver == I ? M.Goal : StayInside ? P.P : Home;
        N.Urgent = M.PassReceiver == I && Gap(P.P, M.Goal) > T.Pass.CatchReachM;
        return;
    }
    auto Start = [&](ERoute Role, V2 At, float Duration) {
        P.Route = Role;
        P.Destination = M.Bound(At);
        P.RouteTime = Duration;
    };
    // Resolve a committed pick before generic drive spacing can pull the
    // screener away from a guard navigating the shoulder.
    if (M.Phase==EPlay::Carry && P.Route==ERoute::Set &&
        PlayScreen(G,R,false,Far,Call.High,T.Pass.PressureM,B.PopEdge)) return;
    // The traded mark now belongs to the recovering defender. Follow the
    // original helper's assignment, even on a second rotation after a kick.
    const auto Edge = Advantage(M, M.Owner);
    if (SpaceDrive(G, R, Edge)) return;
    if (Edge.Receiver == I && P.Route != ERoute::Set && !N.CalledPick && M.CanReceive(I) && !NeedAdvanceTarget(M))
    {
        // Cut down the same side. Preserve a passing lane beside the drive,
        // and never send a receiver already under the basket back outside.
        const double Offset = (P.P - H.P) | Side;
        const double Flank = Offset < 0 ? -1. : 1.;
        const V2 Pocket = Hoop + Side * (Flank * B.LaneClearM);
        Start(ERoute::Roll, Gap(P.P, Hoop) > B.LaneClearM ? Pocket : P.P, B.CutS);
        N.Target = P.Destination;
        N.Urgent = N.Run = true;
        return;
    }
    double GuardGap = Gap(Q.P, P.P);
    auto Lane = [&](V2 At) {
        double Clear = UE_BIG_NUMBER;
        for (int J : M.RivalOrder(I))
            Clear = FMath::Min(Clear, LineGap(M.A[J].P, At, H.P));
        return Clear;
    };
    // On a settled recovery, one guard stays within a short diagonal
    // pass. Leave a live run, a pressure screen and a last shot alone.
    if (M.Phase==EPlay::Carry && M.IsTeammate(M.Owner,I) &&
        M.Data[M.Owner].Pace<60 && !M.InFrontcourt(H.P) && InsideFirst(M,M.Owner) &&
        G.Initiator==I && R.D.Handle>=M.Data[M.Owner].Handle+15 &&
        P.Free() && !P.Cut && !ScreenInProgress(P,N) && !M.Audit.Trio.BackcourtPress &&
        !NeedAdvanceTarget(M) && !LastTrip(M) && !M.InFrontcourt(P.P) &&
        Gap(H.P,P.P)>4.5 && !M.Breakaway(M.Owner))
    {
        const V2 Up=Unit(Hoop);
        const V2 AcrossCourt=Across(Up);
        const double Flank=((P.P-H.P)|AcrossCourt)>=0 ? 1. : -1.;
        const V2 At=M.Bound(H.P+Up*2.+AcrossCourt*(Flank*2.5));
        if (Lane(At)>T.Gap)
        {
            N.Target=At;
            N.Urgent=true;
            return;
        }
    }
    const auto &Kit = M.Data[M.Owner];
    const bool PrepareTell = Kit.UltimatePoints &&
        M.Charge(M.Owner) >= M.ChargeCost(M.Owner) * T.Ability.PrimeFraction;
    const bool ShowPick = !Drive && !Transition(M) && ((!Call.Screens && Range <= B.SetRangeM &&
        Range > T.Defense.HelpInM) || (PrepareTell && Gap(M.A[H.Mark].P, H.P) <= T.HandRange));
    // A failed advance still needs a short outlet and another screen.
    // Flash to the rim only after the ball has reached the frontcourt.
    const bool Deep = Range > B.SetRangeM + B.SpaceM;
    const bool Reset = M.BlockedAttempt || (!Deep && M.Plans[M.Owner].Escapes >= 2);
    const bool Double = Crowded(M, M.Owner, T.HandRange);
    // Keep the emergency outlet and punish a committed double with a cut.
    // An explicit call or a screen already in progress still owns its release.
    const bool Screening = ScreenInProgress(P, N);
    const bool NeedThree = M.Score[1 - M.Team] - M.Score[M.Team] == T.Outside;
    if (NeedAdvanceTarget(M) && !Screening)
    {
        // Stay on the near side to avoid crossing the handler. Split the
        // receivers when a wing is available and keep the pass lane short.
        const int Flank = Mates.Num() > 1 ? Weak : (P.P.Y >= H.P.Y ? 1 : -1);
        const bool Cut = Roller && !NeedThree && R.D.InsideShot() >= R.D.ArcShot();
        V2 Target = Spot(M, Cut ? B.SpotsMDunker : B.SpotsMWing, Flank);
        if (NeedThree && Gap(Target, Hoop) < ThreeTargetRange(M))
            Target = Hoop + Unit(Target - Hoop) * ThreeTargetRange(M);
        Start(Cut ? ERoute::Roll : ERoute::Space, Target, B.CutS);
        N.Target = P.Destination;
        N.Urgent = N.Run = true;
        return;
    }
    const auto Bias = FPlayerTendency::Read(M,I);
    const auto& Style=R.D.Style;
    const bool Personal=Bias.Hero && !Drive && !Reset && !Double && !Screening && !PrepareTell;
    // Use the weak side of the current formation, never plant in the
    // handler's driving lane or on top of the other outlet.
    V2 Pocket=Home;
    // Pull a perimeter outlet inside when its midrange advantage is substantial.
    const bool StepIn=!NeedThree && (Style.Spot==FHeroStyle::Wing || Style.Spot==FHeroStyle::Corner) &&
        R.D.MidShot()>=R.D.ArcShot()+15 && R.D.MidShot()>R.D.InsideShot();
    switch (StepIn ? FHeroStyle::Elbow : Style.Spot)
    {
        case FHeroStyle::Rim: Pocket=Far; break;
        case FHeroStyle::Block: Pocket=Hoop-Unit(Hoop)*1.9+V2(0,Weak*2.15); break;
        case FHeroStyle::Elbow: Pocket=Hoop-Unit(Hoop)*4.25+V2(0,Weak*2.25); break;
        case FHeroStyle::Top: Pocket=Spot(M,B.SpotsMTop,Weak); break;
        case FHeroStyle::Wing: Pocket=Spot(M,B.SpotsMWing,Weak); break;
        case FHeroStyle::Corner: Pocket=Spot(M,B.SpotsMCorner,Weak); break;
        default: break;
    }
    Pocket=M.Bound(Pocket);
    bool Available=Personal && Gap(H.P,Pocket)>=B.SpaceM && LineGap(Pocket,H.P,Hoop)>=B.LaneClearM;
    for (int J:Mates)
        if (J!=I && Gap(M.A[J].P,Pocket)<B.SpaceM) Available=false;
    if (Available && !Transition(M)) Home=Pocket;
    // Give a contained guard a pick once the defence is set, without
    // requiring a swing pass or waiting out the full isolation probe.
    const bool Stalled = !Drive && !Transition(M) && !Double && !Reset &&
        M.Live-Call.Started>=B.SwingS && M.InFrontcourt(H.P) &&
        Range>T.Defense.HelpInM && Range<=B.SetRangeM+B.LaneClearM &&
        H.Velocity.Size()<T.DriveSpeed && Gap(M.A[H.Mark].P,H.P)<=M.DefenseRules.EngageM;
    const bool ReadyPick = Stalled || Call.Passes || M.Live - Call.Started >= B.ProbeS || PrepareTell || Bias.EarlyPick(M,I);
    const bool NeedOutlet = Reset || Double;
    const bool CanHelp = Roller && (!NeedOutlet || (!M.BlockedAttempt && HasScreenOutlet(M, I)));
    // If the ball is stalled, let the designated roller help before
    // posting up. Keep a live cut, an existing seal or a roll intact.
    if (Stalled && Roller && !Screening && !P.Cut && P.Free() &&
        (P.Route==ERoute::Space || !P.RouteTime) &&
        PlayScreen(G,R,true,Far,Call.High,T.Pass.PressureM,B.PopEdge)) return;
    // A post player who caught outside needs a guard to show for a return
    // pass, even when the guard isn't open for an immediate shot.
    if (!Screening && !NeedOutlet && !Drive && !P.Cut && P.Free() &&
        R.D.Handle>=M.Data[M.Owner].Handle+15 && M.InFrontcourt(H.P) &&
        Range>4.8 && InsideFirst(M,M.Owner) && !InsideFirst(M,I) &&
        Gap(P.P,Hoop)>3.5 && (P.Route==ERoute::Space || !P.RouteTime) &&
        (GuardGap<T.Pass.OpenM || Lane(P.P)<T.Gap || Gap(P.P,H.P)>5.5))
    {
        double Best=-UE_BIG_NUMBER;
        V2 Target{};
        for (int Sign : {1,-1}) for (double Forward : {1.5,0.,-1.})
        {
            const V2 At=M.Bound(H.P+Side*(Sign*3.8)+Dir*Forward);
            if (!M.InFrontcourt(At) || Gap(H.P,At)<2.7 || Gap(At,Hoop)>M.ThreeLine()+1.5) continue;
            bool Taken=false;
            for (int J:Mates) if (J!=I && Gap(At,M.A[J].P)<2.2) Taken=true;
            if (Taken) continue;
            const double Value=FMath::Min(Lane(At),1.5)+.4*FMath::Min(Gap(Q.P,At),2.)-.25*Gap(P.P,At);
            if (Value>Best) { Best=Value; Target=At; }
        }
        if (Best>-UE_BIG_NUMBER)
        {
            Start(ERoute::Space,Target,B.HoldS);
            N.Target=Target;
            N.Run=true;
            return;
        }
    }
    // Read the matchup before volunteering for another pick. Never abandon
    // a called screen, roll, live cut or pressure outlet to post up.
    const bool Inside=InsideFirst(M,I);
    const bool Holding=P.Route==ERoute::PostSeal && P.RouteTime>0;
    if (P.Route==ERoute::PostSeal) P.Route=ERoute::Space;
    if (Inside && !Screening && !NeedOutlet && !P.Cut && P.Free() &&
        M.InFrontcourt(H.P) && Range>3.1 && !Q.Down && !Q.Air &&
        (R.D.CourtInches()>=M.Data[P.Mark].CourtInches()+3 ||
            (Gap(P.P,Hoop)<4.5 && R.D.Power>=M.Data[P.Mark].Power)) &&
        R.D.Power+R.D.Ratings().Contact>=140 &&
        (P.Route==ERoute::Space || P.Route==ERoute::Leak || !P.RouteTime))
    {
        const V2 Out=Unit(H.P-Q.P);
        const V2 Back=P.P-Q.P;
        // Take the passing side of a smaller defender near the block.
        // Hold a real position instead of following the defender out.
        const bool Planted=Back.Size()<=T.Gap+(Holding ? .75 : .45) &&
            (Unit(Back)|Unit(H.P-P.P))>.35 && Gap(P.P,Hoop)<4.5;
        V2 At=Planted ? P.P : M.Bound(Q.P+Out*T.Gap);
        // Beat a trailing guard to the block. Keep the ball-side shoulder
        // available for an entry instead of chasing the guard to the arc.
        if (!Planted && Gap(At,Hoop)>=4.5 && !Drive && !Transition(M) && Range>4.5)
        {
            const int Flank=FMath::Abs(P.P.Y)>1. ? (P.P.Y>0 ? 1 : -1) : Weak;
            At=M.Bound(Hoop-Unit(Hoop)*1.8+V2(0,Flank*2.2));
            if (LineGap(At,H.P,Hoop)<B.LaneClearM) At.Y=-At.Y;
        }
        bool Clear=Gap(At,Hoop)<4.5 && Gap(At,H.P)>1.9 &&
            LineGap(At,H.P,Hoop)>(Drive ? B.LaneClearM : .65);
        for (int J:Mates) if (J!=I && Gap(At,M.A[J].P)<B.LaneClearM) Clear=false;
        if (Clear)
        {
            P.Call=0;
            if (Planted && P.Velocity.Size()<2.)
            {
                if (!Holding) P.Side=P.P.Y<0 ? 1 : -1;
                Start(ERoute::PostSeal,P.P,Holding ? P.RouteTime : 1.2f);
            }
            else Start(ERoute::Space,At,B.HoldS);
            N.Target=At;
            N.Run=Gap(P.P,At)>2.;
            return;
        }
    }
    if ((Screening || CanHelp) &&
        PlayScreen(G, R, !NeedOutlet && ShowPick && ReadyPick, Far, Call.High, T.Pass.PressureM, B.PopEdge))
        return;
    // Freelance spacing for an inside player. Keep the drive clear and
    // split two bigs between opposite blocks or the elbow. Live cuts,
    // screen rolls, doubles and backcourt outlets retain their own routes.
    if (Inside && M.InFrontcourt(H.P) && !NeedOutlet && !NeedAdvanceTarget(M) &&
        !Screening && !P.Cut &&
        (!P.RouteTime || P.Route==ERoute::Space || P.Route==ERoute::Leak))
    {
        double Best=-UE_BIG_NUMBER;
        V2 Target{};
        for (int Sign : {Weak,-Weak})
            for (V2 Offset : {V2(1.45,2.1),V2(1.6,3.9),V2(3.8,2.35)})
            {
                const V2 At=M.Bound(Hoop-Unit(Hoop)*Offset.X+V2(0,Sign*Offset.Y));
                if (Gap(At,H.P)<2.7 || LineGap(At,H.P,Hoop)<B.LaneClearM) continue;
                bool Taken=false;
                for (int J:Mates)
                    if (J!=I && (Gap(At,M.A[J].P)<B.LaneClearM ||
                        (M.A[J].RouteTime && Gap(At,M.A[J].Destination)<B.LaneClearM))) Taken=true;
                if (Taken) continue;
                const double Value=FMath::Min(Lane(At),1.5)+.35*FMath::Min(Gap(Q.P,At),2.)
                    -.18*Gap(At,P.P)-.32*Gap(At,Hoop)+(Sign==Weak?.45:0.)
                    +(P.RouteTime && Gap(P.Destination,At)<.2?.85:0.);
                if (Value>Best) { Best=Value; Target=At; }
            }
        if (Best>-UE_BIG_NUMBER)
        {
            Start(ERoute::Space,Target,B.HoldS);
            N.Target=Target;
            N.Run=Gap(P.P,Target)>2.5;
            return;
        }
    }
    // Once the outlet is safe, a post player should beat her mark to
    // the block instead of waiting for the perimeter spacing timer.
    const bool Interior=Style.Spot==FHeroStyle::Block || Style.Spot==FHeroStyle::Rim;
    if (Available && Interior && !P.Cool && !P.Cut && !Transition(M) &&
        M.InFrontcourt(H.P) && Range>B.SpaceM && P.Route!=ERoute::Roll &&
        P.Route!=ERoute::Backdoor && P.Route!=ERoute::Pop && P.Route!=ERoute::Flash &&
        (R.D.Power>=75 || Lane(Pocket)>T.Gap))
    {
        Start(ERoute::Space,Pocket,B.HoldS);
        N.Target=Pocket;
        N.Run=Gap(P.P,Pocket)>B.SpaceM;
        return;
    }
    // Give both outlets a chance to separate before pulling the high
    // receiver back to the ball. A call or live pressure needs help now.
    const bool Spread = High && !Screening && !Reset && !PrepareTell && !Drive &&
        !Transition(M) && Call.Id == M.Id && !Call.Passes && M.Live - Call.Started < B.ProbeS &&
        Deadline(M) > T.Shot.BestLookByS && Gap(M.A[H.Mark].P,H.P) > T.Pass.PressureM;
    if (Spread)
    {
        Start(ERoute::Space, Home, B.HoldS);
        N.Target = Home;
        return;
    }
    if (!High && !Reset && !Transition(M) && Deep && (P.Route == ERoute::Space || !P.RouteTime))
    {
        Start(ERoute::Space, Home, B.HoldS);
        N.Target = Gap(P.P, Home) <= T.Pass.CatchReachM ? P.P : Home;
        return;
    }
    if (Reset && M.Phase == EPlay::Carry && P.Route != ERoute::Set)
    {
        // Compare the kick-out with a cut opposite the recovering help.
        // The passer still has to verify the swept lane before delivery.
        double Best = -UE_BIG_NUMBER;
        V2 Target = P.P;
        for (int Sign : {Weak, -Weak})
        {
            V2 Elbow = Hoop - Unit(Hoop) * 3. + V2(0, Sign * 2.5);
            for (V2 At : {Spot(M, B.SpotsMWing, Sign), Spot(M, B.SpotsMCorner, Sign), Elbow, Far})
            {
                if (Gap(At, H.P) < B.LaneClearM)
                    continue;
                double Space = FMath::Min(Gap(At, Q.P), Gap(At, M.A[H.Mark].P));
                double Value = FMath::Min(Space, double(B.SpaceM)) + FMath::Min(Lane(At), double(T.Pass.OpenM))
                             - ETA(M, I, At) + 0;
                if (Value > Best)
                {
                    Best = Value;
                    Target = At;
                }
            }
        }
        Start(ERoute::Flash, Target, B.CutS);
        N.Target = Target;
        N.Run = true;
        return;
    }
    bool Denied = LineGap(Q.P, H.P, P.P) < B.DenyLaneM && Gap(Q.P, H.P) + B.DenyLeadM <= Gap(P.P, H.P);
    P.Overplay = Denied ? P.Overplay + Dt : 0;
    P.Covered = GuardGap < T.Pass.OpenM ? P.Covered + Dt : 0;
    P.Clear = GuardGap >= T.Pass.OpenM && Lane(P.P) > T.Gap ? P.Clear + Dt : 0;
    if (P.Clear >= B.CallClearS && !P.CallWait)
    {
        P.Call = B.CallS;
        P.CallWait = B.CallCooldownS;
    }
    bool Help = M.Facing(Q, H.P) && !M.Facing(Q, P.P) && (Q.Velocity | Unit(H.P - Q.P)) > 0;
    N.Watch = Help ? N.Watch + Dt : 0;
    bool Occupied = Drive || Range <= T.Under || Gap(M.A[H.Mark].P, Hoop) < T.Gap;
    for (int J : Mates)
        if (J != I && (M.A[J].Route == ERoute::Set || Gap(M.A[J].P, Hoop) < B.SpaceM))
            Occupied = true;
    bool ActiveCut = P.Route == ERoute::Roll || P.Route == ERoute::Pop || P.Route == ERoute::Backdoor ||
                     P.Route == ERoute::Flash;
    bool ArcThreat = false;
    if (ArcThreat && P.Route != ERoute::Set &&
        P.Route != ERoute::Approach && !ActiveCut)
    {
        // Stay wide enough to receive on the legal side of the arc. Choose
        // the safer open wing, then keep the target stable through the catch.
        if (!P.RouteTime || Gap(H.P, P.Destination) < B.SpaceM || Gap(P.Destination, Hoop) <= T.Arc ||
            Gap(P.Destination, Hoop) > T.Shot.OrdinaryThreeMaxM || P.Route != ERoute::Space)
        {
            V2 Best = Spot(M, B.SpotsMWing, Weak);
            double Merit = -UE_BIG_NUMBER;
            for (int Sign : {Weak, -Weak})
                for (auto *Pair : {&B.SpotsMWing, &B.SpotsMCorner, &B.SpotsMTop})
                {
                    V2 At = Spot(M, *Pair, Sign);
                    double Score = FMath::Min(Lane(At), double(T.Pass.OpenM)) +
                                   FMath::Min(Gap(Q.P, At), double(B.SpaceM)) - Gap(P.P, At) / B.SpaceM;
                    // Score the actual left-handed shooting pocket as well as the catch.
                    V2 Facing = Unit(Hoop - At);
                    V2 Left = At - Unit(Across(Facing) + Facing) * .8;
                    if (!M.CanAfford(I) && M.Bound(Left) == Left &&
                        FMath::Min(LineGap(Q.P, At, Left), LineGap(M.A[H.Mark].P, At, Left)) > T.Gap)
                    {
                        const float EV = CatchShotPoints(M, I, Left);
                        if (EV >= Gate(M, Deadline(M)))
                            Score += EV;
                    }
                    if (Gap(H.P, At) < B.SpaceM || LineGap(At, H.P, Hoop) < B.LaneClearM)
                        Score -= B.SpaceM;
                    if (Score > Merit)
                    {
                        Best = At;
                        Merit = Score;
                    }
                }
            Start(ERoute::Space, Best, B.HoldS);
        }
        N.Run = true;
    }
    else if (Transition(M))
    {
        if (P.Route != ERoute::Leak)
        {
            V2 Left(Hoop.X, -B.LeakWidthM), Right(Hoop.X, B.LeakWidthM);
            auto Clear = [&](V2 To) {
                return FMath::Min(LineGap(Q.P, P.P, To), LineGap(M.A[H.Mark].P, P.P, To));
            };
            V2 Best = Clear(Left) > Clear(Right) ? Left : Right;
            if (Available && (Style.Spot==FHeroStyle::Wing || Style.Spot==FHeroStyle::Corner ||
                Style.Spot==FHeroStyle::Top)) Best=Pocket;
            if (R.D.Ratings().RunsAhead()) Best=Hoop+Unit(Best-Hoop)*1.4;
            Start(ERoute::Leak, Best, T.Pass.OutletWindowS);
        }
        if (Gap(P.P, Hoop) < B.SpaceM)
            P.Destination = Far;
        N.Urgent = true;
    }
    else if (ActiveCut && P.RouteTime)
    {
        if (P.Route == ERoute::Flash && P.RouteTime <= B.VInS && P.Cut)
        {
            P.Destination = M.Bound(P.P + Unit(Unit(H.P - P.P) + Side * Weak) * B.VInM);
            P.Cut = 0;
        }
    }
    else
    {
        if (ActiveCut)
        {
            P.Cool = B.CutCooldownS;
            P.RouteTime = 0;
        }
        // Screen calls and active routes have already had first choice.
        const bool Slash = !P.Cool && !Occupied && Range <= B.SetRangeM &&
            Lane(Far) > T.Gap && Bias.CutsBehind(M,I,Far);
        const bool Slip = Roller && Call.Screens && R.D.InsideShot() > R.D.ArcShot() && Range <= B.SetRangeM;
        const bool RelocateArc = Bias.Attack() == FPlayerTendency::EAttack::Perimeter && !Drive &&
            !P.Cool && P.Covered*Style.Relocate >= B.CoveredS;
        if (!P.Cool && !Occupied && (Slip || Slash || Double || P.Overplay*Style.Cut >= B.DenyS || N.Watch*Style.Cut >= B.WatchS) &&
            (H.Velocity.Size() < T.DriveSpeed || LineGap(H.P, P.P, Far) > B.LaneClearM))
        {
            Start(ERoute::Backdoor, Far, B.CutS);
            P.Cut = B.CutS;
        }
        else if (!RelocateArc && !P.Cool && P.Covered*Style.Relocate >= B.CoveredS)
        {
            Start(ERoute::Flash, P.P + Unit(P.P - H.P) * B.VOutM, B.VOutS + B.VInS);
            P.Cut = B.VOutS + B.VInS;
        }
        else if (RelocateArc || !P.RouteTime || P.Side != Weak || Gap(H.P, P.Destination) < B.SpaceM ||
                 P.Route == ERoute::Leak)
        {
            P.Side = Weak;
            double Best = -UE_BIG_NUMBER;
            bool Found = false;
            auto Consider = [&](V2 At, bool Top = false) {
                bool Charged = M.CanAfford(I);
                const auto Rule = M.ActivationFor(I);
                if ((R.D.UltimatePrimary == "UpAndUnder" || R.D.UltimatePrimary == "BreakawaySwing") && Charged && Top && Rule.MaxM>0)
                    At = M.Bound(Hoop + Unit(At - Hoop) * (Rule.MaxM - T.Decision.ArrivalM));
                bool ArcCatch = Charged && Rule.Zone==FUltimateActivation::EZone::OutsideArc && Lane(At)>T.Gap &&
                    M.UltimateLocationBlock(I,At)==FMatch::EActivationBlock::None;
                double Separation = Gap(H.P, At);
                for (int J : Mates)
                    if (J != I)
                        Separation = FMath::Min(Separation, Gap(At, High ? Call.Wide : Call.High));
                bool Space = Separation >= B.SpaceM && LineGap(At, H.P, Hoop) >= B.LaneClearM;
                if (Found && !Space)
                    return;
                double Free = FMath::Min(Gap(At, Q.P), Gap(At, M.A[H.Mark].P));
                const float EV = CatchShotPoints(M, I, At);
                bool Finish = Gap(At, Hoop) <= T.SmallRadius;
                const bool ClearLane = Space && Lane(At) > T.Gap;
                double Merit = Space ? (ClearLane ? T.Pass.ValueOpen : 0) +
                                           Bias.SpotValue(M, At, EV, ClearLane && Free >= T.Pass.OpenM) +
                                           FMath::Min(Free / B.SpaceM, 1.) - Gap(P.P, At) / T.Length +
                                           (Finish && R.D.InsideShot() > R.D.ArcShot() ? T.Shot.FinishPreference : 0)
                                     : Separation;
                if (Space && At == Home)
                    Merit += T.Pass.ValueOpen;
                if (Available && At==Pocket && ClearLane && Free>T.Gap)
                    Merit += 1.35;
                if (Space && ArcCatch)
                    Merit += Charged ? R.D.UltimatePoints : T.Pass.ValueCreateSkill;
                if ((!Found && Space) || Merit > Best)
                {
                    Found = Space;
                    Best = Merit;
                    Start(ERoute::Space, At, B.HoldS);
                }
            };
            Consider(Home);
            if (Available && Pocket!=Home) Consider(Pocket);
            Consider(Spot(M,B.SpotsMWing,Weak));
            Consider(Spot(M,B.SpotsMTop,Weak),true);
            Consider(Far);
            if (RelocateArc)
            {
                // Curl along the arc, then commit to the best pocket for
                // the normal hold instead of changing targets every tick.
                for (double Angle : {-25.,25.})
                    Consider(M.Bound(Hoop + Unit(P.P-Hoop).GetRotated(Angle)*ThreeTargetRange(M)));
                P.Covered = 0;
                N.Run = true;
            }
            if (Bias.Attack() == FPlayerTendency::EAttack::Midrange && !Drive)
            {
                // Elbow, wing and short corner compete on the same spacing
                // and passing geometry as the regular catch locations.
                for (V2 Offset : {V2(4.4,2.4), V2(3.2,4.2), V2(1.3,4.5)})
                    Consider(M.Bound(Hoop - Unit(Hoop)*Offset.X + V2(0,Weak*Offset.Y)));
            }
        }
    }
    // Give a free perimeter spot a repeatable choice for this possession.
    // Most of the time keep the full width chosen by the spacing read.
    const uint32 SpacingKey=HashCombineFast(uint32(M.Audit.Seed)^0x4D494420u,uint32(M.Id)*8u+uint32(I));
    if (P.Route==ERoute::Space && Personal && !P.Cut && !Transition(M) && !LastTrip(M) &&
        !ChasingMultipleScores(M) && Style.Release==FHeroStyle::Midrange &&
        R.D.MidShot()>R.D.ArcShot() && M.InFrontcourt(H.P) &&
        !(M.Audit.Set.Trip==M.Id && M.Audit.Set.Phase>=0) &&
        M.BeyondThree(Gap(P.Destination,Hoop),P.Destination.Y) &&
        FRandomStream(int32(SpacingKey)).FRand()<.40f)
    {
        const V2 At=Hoop+Unit(P.Destination-Hoop)*(M.ThreeLine()-.65);
        bool Clear=Gap(At,P.Destination)<=2. && !M.BeyondThree(Gap(At,Hoop),At.Y) &&
            Lane(At)>T.Gap && LineGap(At,H.P,Hoop)>=B.LaneClearM && Gap(At,H.P)>=B.SpaceM;
        for (int J:Mates) if (J!=I && Gap(M.A[J].P,At)<B.SpaceM) Clear=false;
        for (int J:M.RivalOrder(I)) if (Gap(M.A[J].P,At)<T.Pass.OpenM) Clear=false;
        // Keep the passing angle to the other receiver as well.
        for (int J:Mates)
            if (J!=I && LineGap(At,H.P,M.A[J].P)<B.LaneClearM) Clear=false;
        if (Clear) P.Destination=At;
    }
    N.Target = P.Destination;
    if (P.Route == ERoute::Set || (P.Route == ERoute::Backdoor && P.RouteTime > B.CutS - B.SetFeetS))
        N.Target = P.P;
    if (P.Route != ERoute::Approach && P.Route != ERoute::Set && H.Velocity.Size() > T.DriveSpeed &&
        LineGap(P.P, H.P, H.P + H.Velocity * T.Decision.RolloutS) < B.LaneClearM)
        N.Target = P.P + Side * (((P.P - H.P) | Side) >= 0 ? 1 : -1) * B.LaneClearM;
    if (Drive && LineGap(N.Target, H.P, Hoop) < B.LaneClearM)
        N.Target = Home;
    N.Run |= P.Route != ERoute::Space;
}

// When the point defender loses a runner, meet the projected drive on
// the paint side of the launch area. A sprint to the rim centre concedes
// the corner to a diagonal drive. Use only the visible stride.
static bool CutOffTransition(FMatch &G, const FPlanRead &R)
{
    const auto &M = R.M;
    const auto &Call = M.Audit.Trio;
    const int I = R.I;
    if (M.Phase != EPlay::Carry || M.Ultimate || Call.Id != M.Id || !Call.Retreating ||
        Call.Handler != M.Owner || Call.Protector != I || !M.IsPlayer(Call.Stopper) ||
        Call.Stopper == I || !R.P.Free() || R.P.Sealed)
        return false;

    const auto &H = M.A[M.Owner];
    const auto &B = M.T.Defense;
    const V2 End = Unit(R.Hoop);
    const V2 In = Unit(R.Hoop - H.P);
    const double Range = Gap(H.P, R.Hoop);
    if (H.Hold || H.Committed || H.Lay || H.DeadDribble || H.Post.Active ||
        Range > M.DunkLimits.RimAttackM + B.CloseoutDistanceM || Range <= B.HelpDepthM + B.CushionM ||
        (H.Velocity | In) <= 0 || FMath::Max(H.Velocity | In, H.Velocity | End) < M.T.DriveSpeed ||
        ((R.P.P - H.P) | In) <= 0)
        return false;

    const auto &Point = M.A[Call.Stopper];
    if (!Point.Down && !Point.Stun && !Point.Broken && ((Point.P - H.P) | In) > 0 &&
        LineGap(Point.P, H.P, R.Hoop) < M.T.Gap + M.T.Drive.CushionM)
        return false;

    // Give the driver one normal decision window. Meet that line from
    // inside the court, including when the dribbler is near the baseline.
    const V2 Future = H.P + H.Velocity * M.T.Decision.MinHoldS;
    const double Depth = FMath::Max(0., FMath::Min(double(M.DunkLimits.RimAttackM - B.CushionM),
                                                Range - M.DefenseRules.SpotM));
    V2 Offset = Unit(Future - R.Hoop) * Depth;
    Offset -= End * FMath::Max(0., (Offset | End) + M.T.Decision.ArrivalM);
    auto &N = G.Plans[I];
    auto &P = G.A[I];
    N.Target = M.Bound(R.Hoop + Offset);
    P.Route = ERoute::Closeout;
    if (Gap(R.P.P, H.P) <= M.DefenseRules.EngageM && M.CanSprint(I) && !P.GuardState.Exhausted)
    {
        N.PressureAssist = true;
        N.PressureStick = {};
        N.Palm = true;
    }
    else
    {
        N.Stance = Gap(R.P.P, N.Target) <= B.RecoveredM;
        N.Urgent = N.Run = !N.Stance;
        N.Palm = N.Stance;
    }
    return true;
}

// When the point defender is beaten, rotate one helper into the lane.
// Give ground toward the basket and leave the other guard on the kick-out.
static bool MeetDrive(FMatch& G, const FPlanRead& R)
{
    const auto& M=R.M;
    const int I=R.I;
    const auto& H=M.A[M.Owner];
    const auto& P=R.P;
    if (M.Phase!=EPlay::Carry || M.Ultimate || !P.Free() || P.Sealed ||
        G.A[I].Mark==M.Owner || Gap(H.P,R.Hoop)>4.5) return false;
    const V2 In=Unit(R.Hoop-H.P);
    const bool Gather=H.Lay || (H.Committed && H.Finish==EFinish::Lay);
    if (!Gather && (H.Hold || H.Committed || (H.Velocity|In)<2.5)) return false;
    const V2 Front=H.P+(R.Hoop-H.P).GetClampedToMaxSize(1.2);
    int Best=-1;
    double Cost=3.2;
    for (int J : M.Opponents(M.Owner))
    {
        const auto& Q=M.A[J];
        const double Ahead=(Q.P-H.P)|In;
        if (G.A[J].Mark==M.Owner)
        {
            if (!Q.Down && !Q.Stun && !Q.Broken && Ahead>0 &&
                LineGap(Q.P,H.P,R.Hoop)<M.T.Defense.CushionM) return false;
            continue;
        }
        if (Q.Air && Gap(Q.P,H.P)<M.T.HandRange) return false;
        if (Ahead<-.25 || !Q.Free() || Q.Sealed || (M.LocalTeams ? !M.Cpu[J] : J==M.Selected)) continue;
        const double Score=Gap(Q.P,Front)-(RimProtection::Elite(M,J)?.35:0.);
        if (Score<Cost) { Best=J; Cost=Score; }
    }
    if (I!=Best) return false;
    const V2 Side=Across(In);
    const double Sign=((P.P-H.P)|Side)<0 ? -1. : 1.;
    auto& N=G.Plans[I];
    N.Target=M.Bound(Front+Side*(Sign*M.T.Gap*.65));
    N.Stance=Gap(P.P,N.Target)<=M.T.Defense.RecoveredM;
    N.Run=N.Urgent=!N.Stance;
    N.Palm=true;
    G.A[I].Route=ERoute::Closeout;
    return true;
}

// A lost race is still a rotation. Keep a reachable block above this
// fallback, and leave box-out assignments to the other defenders.
static bool CoverPaint(FMatch& G,const FPlanRead& R)
{
    const auto& M=R.M;
    if (G.Audit.Trio.Id!=M.Id || G.Audit.Trio.PaintRunner!=R.I || !R.P.Free() ||
        Gap(R.P.P,R.Hoop)<=M.PosterReachM+.85) return false;
    auto& N=G.Plans[R.I];
    N.Target=R.Hoop;
    N.Palm=N.Stance=false;
    N.Run=N.Urgent=true;
    G.A[R.I].Route=ERoute::Recover;
    return true;
}

static V2 ShoulderOffset(const FHooper& H,V2 Defender,V2 At,V2 In)
{
    const bool Left=H.Lay ? H.LayLeft : H.Left;
    const V2 Side=Across(In)*(Left ? 1. : -1.);
    // Approach the ball side without crossing a nearby finisher.
    return Side*FMath::Clamp(((Defender-At)|Side)+.32,0.,.32);
}

static bool StopAttempt(FMatch &G, const FPlanRead &R)
{
    auto &M = R.M;
    int I = R.I;
    auto &N = G.Plans[I];
    float At = 0, Other = 0;
    V2 Move, Partner;
    N.JumpAt = -1;
    if (R.Ultimate())
    {
        N.Edge.Ultimate = true;
        return true;
    }
    // Show a hand even if a teammate owns the leap or a swat is out of reach.
    const auto& Shooter=M.A[M.Owner];
    if (R.P.Free() && Gap(R.P.P,Shooter.P)<=M.T.HandRange+M.T.Decision.ArrivalM &&
        ((M.Phase==EPlay::Carry && (Shooter.Lay || Shooter.Hold || Shooter.Committed)) ||
         (M.Phase==EPlay::Shot && M.Rising()) || M.Phase==EPlay::Dunk))
        N.Palm=true;
    // A dunk carries the ball through contact. Read the visible
    // plant and meet it at the impact marker instead of jumping for a
    // rebound after the dunker is already over the rim.
    if (M.Phase==EPlay::Dunk && !M.Ultimate &&
        !M.OopFinish && !M.Alley.Valid() && !M.PosterLocked)
    {
        const auto* Track=M.DunkTrack();
        const V2 Direction=Unit(R.Hoop-M.Origin);
        const float Plant=float(DunkFlight::Path(M).Takeoff);
        const float Impact=Track ? float(Track->Impact) : Plant+M.T.Jump*.45f;
        const float Left=Impact-M.Elapsed;
        const auto Contact=[&](bool Forward)
        {
            return Track ? V2(Track->World(M.DunkStart,M.DunkDir,Forward,Track->Impact,true)) :
                FMath::Lerp(M.Origin,R.Hoop,M.DunkProgress(FMath::Clamp(Impact/M.Duration,0.f,1.f)));
        };
        int Best=-1;
        double Cost=1e6;
        for (int J : M.Opponents(M.Owner))
        {
            const auto& Q=M.A[J];
            if (Q.Air && Gap(Q.P,R.Hoop)<M.PosterReachM+1.) return false;
            if (!Q.Free() || Q.Sealed || Q.Landing || !CanChallenge(M,J) ||
                (M.LocalTeams ? !M.Cpu[J] : J==M.Selected)) continue;
            const V2 Meet=Contact(Q.ForwardRig);
            const double Range=Gap(Q.P,Meet);
            if (Range>M.PosterReachM+M.T.JumpSpeed*FMath::Max(0.f,Left)*.6 ||
                ((Q.P-M.Origin)|Direction)<-.2) continue;
            const double Score=Range-.006*M.Data[J].Block;
            if (Score<Cost) { Best=J; Cost=Score; }
        }
        if (Best!=I) return CoverPaint(G,R);
        auto Q=R.P;
        Q.NormalJump=true;
        Q.Blocks.Load=Q.Blocks.Next(M.Live,M.Legs);
        N.Palm=true;
        G.A[I].Route=ERoute::Closeout;
        if (Left<M.BlockOpen(Q)+M.Windup(Q)) return true;
        const float Lead=1.f/M.T.Verification.SimulationHz;
        const float Wait=FMath::Max(0.f,Plant-M.Elapsed-Lead);
        N.JumpAt=M.Live+FMath::Max(Left-M.BlockWindowEnd(Q)-M.Windup(Q)+Lead,
            FMath::Min(Wait,Left-M.BlockOpen(Q)-M.Windup(Q)));
        const V2 Meet=Contact(Q.ForwardRig);
        const V2 AcrossLane=Across(Direction);
        const double Side=FMath::Clamp(((Meet-Q.P)|AcrossLane)/M.T.Gap,-.55,.55);
        N.Arrival=Direction*.45+AcrossLane*Side;
        return true;
    }
    if (R.Block(I, At, Move))
    {
        for (int J : M.Teammates(I))
            if ((R.Block(J, Other, Partner)) &&
                (Other < At || (Other == At && J < I)))
                return false;
        N.Palm = true;
        N.JumpAt = M.Live + At;
        // Close the gap during a committed finish instead of waiting flat-footed.
        const auto& H=M.A[M.Owner];
        if (At>0 && RimProtection::Elite(M,I) &&
            (M.Phase==EPlay::Dunk || (M.Phase==EPlay::Carry && (H.Lay || H.Committed))) &&
            Gap(H.P,R.Hoop)<4.)
        {
            V2 Meet=R.Hoop+(H.P-R.Hoop).GetClampedToMaxSize(1.15);
            if (M.Phase==EPlay::Carry && !M.Ultimate && H.RimFinish() &&
                M.Audit.Trio.Id==M.Id && M.Audit.Trio.PaintGuard==I)
            {
                const V2 At=LayReleaseSpot(M,H,R.Hoop);
                const V2 In=Unit(R.Hoop-At);
                Meet=At+In*FMath::Min(.65,Gap(At,R.Hoop))+ShoulderOffset(H,R.P.P,At,In);
            }
            N.Target=R.P.P+(Meet-R.P.P).GetClampedToMaxSize(M.Speed(I)*At);
            N.Run=true;
        }
        N.Arrival = Move;
        return true;
    }
    // A defender can contest vertically without hunting a swat. Only the
    // nearest square defender jumps, once the gather has committed. Wait for
    // a visible running finish to reach the last part of its real clock.
    if (M.Phase==EPlay::Carry && !M.Ultimate && Shooter.Committed &&
        Shooter.Finish!=EFinish::Auto && Shooter.Finish!=EFinish::Power &&
        (Shooter.Finish!=EFinish::Lay || Shooter.Lay) && R.P.Free() && !R.P.Sealed &&
        N.Palm && CanChallenge(M,I) && M.Facing(R.P,Shooter.P) &&
        ((R.P.P-Shooter.P)|(R.Hoop-Shooter.P))>0)
    {
        const double Distance=Gap(R.P.P,Shooter.P);
        for (int J : M.Teammates(I))
        {
            const auto& Q=M.A[J];
            const double OtherGap=Gap(Q.P,Shooter.P);
            if (Q.Air && OtherGap<M.T.HandRange) return false;
            if (Q.Free() && M.Facing(Q,Shooter.P) && CanChallenge(M,J) && ((Q.P-Shooter.P)|(R.Hoop-Shooter.P))>0 &&
                (OtherGap<Distance || (OtherGap==Distance && J<I))) return false;
        }
        float Left=Shooter.Lay ? Shooter.LaySpan-Shooter.LayElapsed :
            M.ShotTarget(M.Owner)-Shooter.Hold;
        if (Shooter.Finish==EFinish::StepBack)
            if (const auto* Hop=M.T.StepBacks.Find(Shooter.MoveClip)) Left=Hop->ShotReleaseS-Shooter.Hold;
        if (Left>=0 && Left<=M.T.Jump*.5f+1/M.T.Decision.Hz)
        {
            N.JumpAt=M.Live+FMath::Max(0.f,Left-M.T.Jump*.41f);
            N.Arrival=V2::ZeroVector;
            G.A[I].Route=ERoute::Closeout;
            return true;
        }
    }
    if (CoverPaint(G,R)) return true;
    if (PosterThreat(M, I) && R.P.Free())
    {
        // Arrive goal-side for a real vertical challenge. With no Bravado
        // commitment, seal the lane with both feet down and hands up.
        const V2 From = M.Phase == EPlay::Carry ? M.A[M.Owner].P : M.Origin;
        N.Target = R.Hoop + Unit(From - R.Hoop) * (M.PosterReachM * .5) -
                   M.AngleDirection(M.Owner) * M.T.Defense.CloseoutGapM;
        N.Palm = true;
        N.Stance = Gap(R.P.P, N.Target) <= M.T.Defense.RecoveredM;
        N.Run = !N.Stance;
        return true;
    }
    return false;
}

// Give slower feet a head start toward the rim. Fade the extra space
// out near the paint and against a shooter who can punish it here.
static double RecoveryGap(const FPlanRead &R, int Mark, double Range)
{
    if (R.D.Pace>=60 || Range<=R.M.DunkLimits.RimAttackM) return 0.;
    const auto& D=R.M.Data[Mark];
    const int Shot=R.M.BeyondThree(Range,R.M.A[Mark].P.Y) ? D.ArcShot() : D.MidShot();
    const double Slow=FMath::Clamp((60.-R.D.Pace)/18.,0.,1.);
    const double Room=FMath::Clamp((R.T.Defense.ShooterRange-Shot)/30.,0.,1.);
    return Slow*Room*FMath::Min(1.,(Range-R.M.DunkLimits.RimAttackM)/2.);
}

// Shade a shooter tightly and leave room to tag a cutter at the rim.
static V2 GuardSpot(const FPlanRead &R, int Mark)
{
    const auto &B = R.T.Defense;
    const V2 At = R.M.A[Mark].P, Inside = R.Hoop - At;
    const auto Defense=R.D.Style.Defense;
    double Cushion = R.M.Data[Mark].ArcShot() >= B.ShooterRange ? B.ShooterGapM : B.LowGapM;
    if (Defense==FHeroStyle::Deny) Cushion*=.48;
    if (Defense==FHeroStyle::Drop && R.M.Data[Mark].ArcShot()<B.ShooterRange) Cushion+=1.4;
    const double Base=FMath::Min(Cushion, Inside.Size() * B.DenyFraction + B.MinCushionM);
    return At + Inside.GetClampedToMaxSize(Base + .65*RecoveryGap(R,Mark,Inside.Size()));
}

// Price the jumper the handler could take if we turned away. A nearby
// defender with her back turned gives no contest and no wide-open bonus.
static double PullUpThreat(const FPlanRead& R,V2 At)
{
    const auto& M=R.M;
    const auto& T=R.T;
    ShotOpenness::FRead Open;
    Open.Band=ShotOpenness::EBand::OpenIsh;
    const auto Shot=ExpectedJumper(M,M.Owner,At,EFinish::Jumper,Open,0,Deadline(M));
    const double Make=Shot.Pct/T.Decision.RatingScale;
    const double Quality=FMath::SmoothStep(double(T.Shot.MinThreeP),1.,Make);
    return FMath::Min(1.,Quality*Shot.Points/T.Inside);
}

// Measure how much ground the handler can take on either shoulder while
// the defender reads the move and opens her hips. Recovery pace matters
// after the first slide, especially when a big is switched onto a guard.
static double DriveRoom(const FPlanRead& R,V2 In,double Range)
{
    const auto& M=R.M;
    const auto& H=M.A[M.Owner];
    const auto& A=M.Data[M.Owner];
    const auto& B=R.T.Defense;
    const auto& D=M.DefenseRules;
    if (H.DeadDribble || H.Committed || H.Hold || H.Lay || H.Post.Active || Range<=R.T.Close)
        return 0.;
    // A cut can begin just after a read. Give it the perception delay
    // plus the next control update before the first defensive slide.
    const double React=R.T.Decision.PerceptionS+1./R.T.Decision.Hz;
    const double Open=90./FMath::Max(1.,M.TurnRate(R.I));
    const double Window=React+Open;
    auto Pace=[&](int I,double Turn)
    {
        const auto& P=M.A[I];
        const double Fuel=!M.CanSprint(I) ? 0. : P.Hot || R.T.SprintCost<=0 ? 1. :
            FMath::Clamp((P.Fuel/R.T.SprintCost-Turn)/Window,0.,1.);
        return FMath::Lerp(M.Speed(I),M.Speed(I,true),Fuel);
    };
    const double Chase=Pace(R.I,Open);
    const double Slide=FMath::Min(D.TurnCapMps/.8,D.ShuffleCapMps/.6);
    double Lost=0;
    for (double Sign : {-1.,1.})
    {
        const V2 Lane=In*.8+Across(In)*(.6*Sign);
        if (Gap(M.Bound(H.P+Lane),H.P+Lane)>R.T.Decision.ArrivalM) continue;
        const double Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(H.Face|Lane,-1.,1.)));
        const double Turn=FMath::Max(0.,Angle-40.)/FMath::Max(1.,M.TurnRate(M.Owner));
        const double Attack=Pace(M.Owner,Turn);
        const double Gain=AdvanceM(M,M.Owner,H.Velocity|Lane,Attack,FMath::Max(0.,Window-Turn),Attack>M.Speed(M.Owner))-
            AdvanceM(M,R.I,R.P.Velocity|Lane,Slide,Open,false);
        // After the first slide, a slower defender keeps losing ground
        // through the hip turn. Count half of it while the feet open.
        Lost=FMath::Max(Lost,.5*Gain+(React+.5*Open)*(Attack-Chase));
    }
    const double Handle=B.HandleExtraM*(A.Handle-R.D.Steal)/R.T.Decision.RatingScale;
    const double Speed=B.PaceExtraM*(A.Pace-R.D.Pace)/R.T.Decision.RatingScale;
    // A real second line permits more pressure. A nominal help assignment
    // on the wing or an incapacitated teammate cannot protect the lane.
    double Cover=1.;
    for (int J:M.Teammates(R.I))
    {
        const auto& Q=M.A[J];
        if (Q.Free() && !Q.Sealed && !Q.Stun && !Q.Broken && !Q.Landing &&
            ((Q.P-H.P)|In)>0 && Gap(Q.P,R.Hoop)<B.HelpInM &&
            LineGap(Q.P,H.P,R.Hoop)<D.EnterM && M.Facing(Q,H.P))
            Cover=FMath::Min(Cover,RimProtection::Elite(M,J) ? .50 : .70);
    }
    return FMath::Clamp(Lost+Handle+Speed,0.,double(D.DropM))*Cover*
        FMath::SmoothStep(double(R.T.Close),double(M.DunkLimits.RimAttackM),Range);
}

// A catch on the arc and a visible pull-up give the defender a deadline.
// Only run through the outside shoulder when braking into stance would cost
// the contest. A weak shooter or a guard already in reach gets containment.
static bool ChaseRelease(FMatch& G,const FPlanRead& R)
{
    const auto& M=R.M;
    const int I=R.I;
    auto& N=G.Plans[I];
    const bool Pass=M.Phase==EPlay::Pass;
    const int J=Pass ? M.PassReceiver : M.Owner;
    if ((!Pass && M.Phase!=EPlay::Carry) || !M.IsPlayer(J) || J!=R.P.Mark ||
        M.Ultimate || M.Alley.Valid() || R.P.Sealed || R.P.Broken || R.P.Stun ||
        N.Edge.Ultimate || !CanChallenge(M,I))
        return false;
    const auto& H=M.A[J];
    if (!Pass && ((!H.Committed && !H.Hold) || H.Lay || H.Finish==EFinish::Power))
        return false;
    const V2 At=Pass ? M.Goal : H.P;
    const double Range=Gap(At,R.Hoop);
    const auto& T=M.T;
    if (Range<=M.DunkLimits.RimAttackM || Range>T.Shot.OrdinaryThreeMaxM ||
        M.ZoneRating(J,Range,At.Y,false)<T.Defense.ShooterRange) return false;

    const V2 Delta=At-R.P.P;
    const double GapM=Delta.Size();
    const V2 Ahead=Unit(Delta);
    const double Closing=R.P.Velocity|Ahead;
    const double ToPocket=GapM-T.Defense.CloseoutGapM;
    if (ToPocket<=0 || (GapM<=T.HandRange && Closing<=T.DriveSpeed)) return false;
    const double Left=M.ShotTarget(J,float(Range))+(Pass ? M.Duration-M.Elapsed : -H.Hold);
    const double ToPlant=M.StopTime(I,FMath::Max(0.,Closing));
    const double Time=FMath::Max(0.,Left-T.Jump*.4-ToPlant);
    // Can we close under control with a hand up by the plant?
    if (AdvanceM(M,I,Closing,M.Speed(I),Time,false)+M.StopDistance(I,Closing)>=ToPocket &&
        M.StopDistance(I,Closing)<ToPocket) return false;

    const V2 Out=Unit(At-R.Hoop), Side=Across(Out);
    const double Offset=(R.P.P-At)|Side;
    const double Sign=Offset==0 ? (At.Y<0 ? -1. : 1.) : FMath::Sign(Offset);
    N.Target=At+Side*(Sign*T.Gap);
    N.Run=N.Palm=N.Urgent=N.ChaseShot=true;
    N.Stance=N.PressureAssist=false;
    G.A[I].Route=ERoute::Closeout;
    return true;
}

void Guard(FMatch &G, const FPlanRead &R, float)
{
    auto &M = R.M;
    auto &T = M.T;
    auto &B = T.Defense;
    int I = R.I;
    auto &P = G.A[I];
    auto &N = G.Plans[I];
    auto &H = M.A[M.Owner];
    const auto Mates = M.Teammates(I);
    int Mark = P.Mark;
    const auto &Call = M.Audit.Trio;
    if (P.Free())
    {
        const bool Attempt=StopAttempt(G,R);
        if (ChaseRelease(G,R) || Attempt) return;
    }
    // Paint protection outranks a pending switch or an uncovered wing.
    // StopAttempt above still owns every legal jump and active counter.
    if (M.Phase==EPlay::Carry && Call.Id==M.Id && Call.PaintGuard>=0)
    {
        if (I==Call.PaintGuard)
        {
            const bool Finish=!M.Ultimate && H.RimFinish() && (H.Lay || H.Committed);
            // Step into the path instead of retreating all the way to the
            // projected landing point while the gather is still outside.
            const V2 Lead=Finish ? LayReleaseSpot(M,H,R.Hoop)-H.P : V2::ZeroVector;
            const V2 At=H.P+Lead.GetClampedToMaxSize(.55);
            const V2 In=Unit(R.Hoop-At);
            const double Depth=FMath::Min(Gap(At,R.Hoop),Finish ? .65 : double(B.CushionM));
            const V2 Side=Across(In);
            const double Shade=Mark==M.Owner ? 0. : FMath::Clamp((R.P.P-At)|Side,-double(T.Gap),double(T.Gap));
            N.Target=M.Bound(At+In*Depth+(Finish ? ShoulderOffset(H,R.P.P,At,In) : Side*Shade));
            P.Route=ERoute::Help;
            N.Palm=true;
            N.Stance=Gap(R.P.P,N.Target)<=B.RecoveredM;
            N.Urgent=N.Run=!N.Stance;
            return;
        }
        if (Mark!=M.Owner && M.IsPlayer(Mark))
        {
            // Take the inside shoulder of a cutter. Crowd a three-point
            // catch before the kick arrives instead of sagging to the rim.
            const V2 At=M.A[Mark].P;
            const bool Arc=M.BeyondThree(Gap(At,R.Hoop),At.Y);
            N.Target=At+(R.Hoop-At).GetClampedToMaxSize(Arc ? B.CloseoutGapM : B.MinCushionM);
            P.Route=ERoute::Recover;
            N.Palm=true;
            N.Stance=Gap(R.P.P,N.Target)<=B.RecoveredM;
            N.Urgent=N.Run=!N.Stance;
            return;
        }
    }
    if (CutOffTransition(G, R) || MeetDrive(G, R)) return;
    if (M.Phase == EPlay::Carry && M.Audit.Help.Pending == I)
    {
        P.Route = ERoute::Deny;
        N.Target = GuardSpot(R, Mark);
        N.Stance = Gap(P.P, N.Target) <= B.RecoveredM;
        return;
    }
    if (GuardHelp(G, M, I))
        return;
    const bool Matching = M.Phase == EPlay::Carry && Call.Id == M.Id && Call.Handler == M.Owner &&
        Call.MatchTurbo(M.Live) && M.CanSprint(I) && !P.GuardState.Exhausted;
    if (Call.Retreating && Call.Id == M.Id)
    {
        const V2 Ball = M.Phase == EPlay::Pass ? M.Goal : H.P;
        const V2 In = Unit(R.Hoop - Ball);
        const auto &Anchor = M.A[Call.Protector];
        const bool Protected = Gap(Anchor.P, R.Hoop) <= M.DunkLimits.RimAttackM &&
            ((Anchor.P - Ball) | In) > 0;
        const bool InReach = M.Phase == EPlay::Carry && Gap(P.P, Ball) <= M.DefenseRules.EngageM;
        const bool Engage = I == Call.Stopper && Protected && InReach && ((P.P - Ball) | In) > 0;
        const bool AtRim = I == Call.Protector && Gap(Ball, R.Hoop) <= M.DunkLimits.RimAttackM;
        if (Matching && InReach && (Engage || AtRim))
        {
            // Request the shared paid closeout. G5 determines the turn,
            // shuffle, outside shade, recovery status and contact outcome.
            N.Target = M.LockdownSpot(I);
            N.PressureStick = {};
            N.PressureAssist = true;
            P.Route = ERoute::Closeout;
            return;
        }
        // The stopper uses ordinary pressure and the shared G5 contact read.
        // Never send the lone defender out of the lane to meet the dribble.
        if (!Engage)
        {
            N.Target = M.Bound(RetreatSpot(M, Call, I));
            // Keep the arc as the fallback. Only the funded point defender
            // can step higher with a live anchor. Preserve RetreatSpot's lead.
            const double Arc = M.ThreeLine();
            if (M.Phase == EPlay::Carry && I == Call.Stopper && Protected &&
                !Anchor.Down && !Anchor.Stun && !Anchor.Broken && !Anchor.Air && !P.Broken && !P.Retreat &&
                ((P.P - Ball) | In) > 0 && Gap(Ball, R.Hoop) > Arc + M.DefenseRules.SpotM)
            {
                const V2 Offset = N.Target - R.Hoop;
                const V2 Lateral = Offset - In * (Offset | In);
                const auto& RLock = M.DefenseRules;
                // Meet a deep advance at half court with a full press in hand.
                // With only the initial debit available, still step to scoring
                // range instead of sprinting back to the arc and out again.
                const double DepthToBall = Gap(Ball,R.Hoop);
                const float Available = M.CanSprint(I) ? P.Fuel - .20f*M.TurboCapacity(I) : 0.f;
                const bool Banked = Available >= RLock.CloseoutCost + RLock.DrainPerS * RLock.LockBankS;
                const bool Funded = Available >= RLock.CloseoutCost + RLock.DrainPerS * RLock.LockReserveS;
                const double PickupLine = Banked && DepthToBall > RLock.ScoringRangeM + RLock.EngageM
                    ? FMath::Min(R.Hoop.Size(),DepthToBall-RLock.EngageM) : double(RLock.ScoringRangeM);
                const double Meet = Funded && Mark == M.Owner && !Matching && !P.Stun && !P.Down &&
                    !P.Air && !P.GuardState.Recovering && P.GuardState.RunTarget < 0 &&
                    !Anchor.Fallen && !Anchor.Lock && !Anchor.Whiff && !Anchor.Retreat
                    ? FMath::Max(Arc, FMath::Min(PickupLine, DepthToBall-RLock.SpotM))
                    : Arc;
                const double Depth = FMath::Sqrt(FMath::Max(0., Meet * Meet - Lateral.SizeSquared()));
                N.Target = M.Bound(R.Hoop - In * Depth + Lateral);
            }
            N.Stance = Gap(P.P, N.Target) <= B.RecoveredM;
            N.Palm = N.Stance;
            N.Urgent = N.Run = !N.Stance;
            P.Route = ERoute::Recover;
            return;
        }
    }
    if (M.Phase == EPlay::Carry && (H.Committed || H.Hold) && P.Free() &&
        ClosesOnGather(M,P,M.Owner,H.P))
    {
        // Crowd the shooting pocket without leaving the floor, then seal.
        const V2 ToRim = R.Hoop - H.P;
        const double Reach = GatherGap(M,M.Owner,H.P);
        N.Target = H.P + ToRim.GetClampedToMaxSize(Reach);
        N.Palm = true;
        N.Stance = Gap(P.P, N.Target) <= B.RecoveredM;
        N.Run = !N.Stance;
        return;
    }
    if (M.Phase == EPlay::Pass)
    {
        bool Receiver = Mark == M.PassReceiver;
        V2 Catch = M.Goal;
        N.Target = Receiver ? Catch + (R.Hoop - Catch).GetClampedToMaxSize(B.CloseoutGapM) : M.A[Mark].P;
        N.Palm = true;
        N.Urgent = Receiver;
        P.Route = ERoute::Closeout;
        // One defender owns the catch. The other guards get back to their
        // shooting assignments instead of chasing the same interception.
        if (!Receiver && M.Audit.Help.Closeout >= 0)
        {
            N.Target = GuardSpot(R, Mark);
            N.Urgent = true;
            return;
        }
        const auto &Windows = M.PickWindows(M.LobFlight, M.BounceFlight, false);
        for (float At = M.Elapsed; At < M.Duration; At += T.Decision.RolloutStepS)
        {
            float U = At / M.Duration;
            for (int K = 0; K < Windows.Num(); K += 2)
                if (U >= Windows[K] && U <= Windows[K + 1])
                {
                    V2 Intercept = FMath::Lerp(M.Origin, Catch, U);
                    const float Pick = M.PickReach(M.Owner,I);
                    const double Reach = M.ReleaseLane.Radius(I,Pick,P.Palm>0);
                    if (R.D.ReplacesMove == "Poke:Swipe" && At - M.Elapsed >= M.SwipeStart &&
                        At - M.Elapsed <= .25 && Gap(P.P, Intercept) <= Pick + .4 && M.Facing(P, Intercept))
                    {
                        N.Edge.Move = Unit(M.Ball - P.P);
                        N.Edge.Reach = true;
                        return;
                    }
                    if (U >= M.ReleaseLane.Earliest(I,R.D.Steal,P.Palm>0,M.Duration) &&
                        ETA(M, I, Intercept, Reach) <= At - M.Elapsed)
                    {
                        N.Target = Intercept;
                        if (!M.ReleaseLane.Close(I)) N.Urgent=true;
                        return;
                    }
                }
        }
        return;
    }
    const auto &Shooter = M.Data[M.Owner];
    double Range = Gap(H.P, R.Hoop), Error = Gap(P.P, R.Hoop);
    V2 Dir = Unit(R.Hoop - H.P);
    bool OnBall = Mark == M.Owner;
    if (M.CanAfford(I) && (M.Human != M.TeamOf(I) || M.Selected == I))
    {
        // Build the actual stop geometry while the gather is still developing.
        if (R.D.UltimatePrimary == "RimCatch")
        {
            const auto Rule=M.ActivationFor(I);
            const double Zone=Rule.MaxM>0 ? FMath::Max(0.f,Rule.MaxM-T.Decision.ArrivalM) : Range;
            // Cover the ball-side shoulder of the paint. CanUltimate decides
            // whether the specific attempt can be stopped from here.
            N.Target = R.Hoop - Dir * FMath::Clamp(Range - B.CushionM, 0., Zone);
            N.Urgent = Error > Zone;
            N.Palm = true;
            P.Route = ERoute::Recover;
            return;
        }
        if (R.D.UltimatePrimary == "LaneCutOutlet" && !OnBall && Range < B.HelpOutM)
        {
            N.Target = (R.Hoop + H.P) * .5;
            N.Urgent = true;
            N.Palm = true;
            return;
        }
    }
    // A committed gather can be visible before a jump is reachable.
    // Protect the near side without abandoning a spaced shooter on a live dribble.
    if (M.Phase==EPlay::Carry && Range<4.2 && Error<4.4 && RimProtection::Elite(M,I) &&
        (H.Lay || (H.Committed && (H.Finish==EFinish::Power || H.Finish==EFinish::Lay))) &&
        (OnBall || M.Data[Mark].ArcShot()<B.ShooterRange || Gap(H.P,P.P)<2.2) && CanChallenge(M,I))
    {
        N.Target=R.Hoop-Dir*FMath::Clamp(Range-.85,.4,1.65);
        N.Run=N.Urgent=true;
        N.Palm=true;
        return;
    }
    if (P.Retreat)
    {
        N.Target = H.P + Dir * B.HelpInM;
        N.Urgent = true;
        P.Route = ERoute::Recover;
        return;
    }
    // Pick up a slow advance outside the shooting arc, not under
    // the other basket. Keep a live press, a break and a late trap intact.
    const double Pickup = T.Shot.OrdinaryThreeMaxM + B.CloseoutGapM;
    const auto &Assignment = M.A[Mark];
    const int Lead = M.Score[M.Team] - M.Score[1 - M.Team];
    // A rim runner can slip behind the pickup in transition. Get goal
    // side first, then close the passing lane once the defense is set.
    const bool SprintBack = Transition(M) && M.Data[Mark].InsideShot() > M.Data[Mark].ArcShot();
    const auto Defense=R.D.Style.Defense;
    const bool PickUpFull=OnBall && Defense==FHeroStyle::Press && M.CanSprint(I) &&
        P.Fuel>M.TurboCapacity(I)*.20f+M.DefenseRules.CloseoutCost+M.DefenseRules.DrainPerS*M.DefenseRules.LockBankS;
    if (!PickUpFull && Range > Pickup + B.CushionM && !Transition(M) && (M.Time > M.Clock) &&
        Gap(Assignment.P, R.Hoop) > Pickup + B.CushionM && Gap(P.P, Assignment.P) > B.CloseoutDistanceM &&
        !P.Broken && !P.Stun)
    {
        N.Target = M.Bound(R.Hoop + Unit(Assignment.P - R.Hoop) * Pickup -
            M.AngleDirection(M.Owner) * (OnBall ? B.MinCushionM : 0.f));
        N.Run = Error > Pickup;
        P.Route = ERoute::Recover;
        return;
    }
    if (OnBall)
    {
        const auto &Profile = M.DefenseRules;
        const bool Sag = (M.BeyondThree(Range,H.P.Y) && Shooter.ArcShot() < Profile.PoorShooterBelow) ||
                         Profile.ScoutedDrivers.Contains(Shooter.Id);
        const bool Outside=Range>Profile.ScoringRangeM;
        double Threat=Outside ? 0. : PullUpThreat(R,H.P);
        if (!Outside && H.Velocity.SizeSquared()>T.DriveSpeed*T.DriveSpeed)
        {
            const V2 Stop=M.Bound(H.P+Unit(H.Velocity)*M.StopDistance(M.Owner,H.Velocity.Size()));
            Threat=FMath::Max(Threat,PullUpThreat(R,Stop));
        }
        const bool Press=PickUpFull || (Defense==FHeroStyle::Hedge && Range<=Pickup) ||
            (Range>=M.DunkLimits.RimAttackM && FPlayerTendency::Read(M,I).Style==FPlayerTendency::Lockdown);
        const double Base=Press ? Profile.LockSpotM : Profile.SpotM;
        const double Extra=DriveRoom(R,Dir,Range)*(1.-Threat);
        double Cushion=Base+Extra;
        if (Outside || Sag)
            Cushion=FMath::Max(Cushion,double(B.CushionM)-B.ShooterTrimM*Threat);
        N.PullUpRisk=Threat;
        for (int J : Mates)
        {
            const auto &Anchor = M.Data[J];
            if (Anchor.UltimatePrimary == "GateSwat" &&
                M.Charge(J) >= M.ChargeCost(J) * T.Ability.PrimeFraction &&
                Range > Anchor.UltimateThreatM && Gap(M.A[J].P, R.Hoop) < Anchor.UltimateThreatM)
                Cushion = FMath::Min(Cushion, GateCoverage(M, J).PressureM);
        }
        // Close the gap to create legal steal opportunities without changing reach.
        if (Lead >= 4 && M.Time <= 90 && Range >= M.DunkLimits.RimAttackM)
            Cushion = FMath::Min(Cushion, double(Profile.LockSpotM));
        if (Defense==FHeroStyle::Drop && Sag && Range>Profile.ScoringRangeM)
            Cushion+=1.1;
        const V2 Offset = P.P - H.P;
        const double Distance = Offset.Size();
        const bool Passed = (Offset | Dir) <= 0;
        const V2 Side(-Dir.Y, Dir.X);
        const V2 Weak = H.StrongLeft ? Side : -Side;
        const V2 Edge = M.AngleDirection(M.Owner);
        // At midcourt show the weak hand. On a wing deny the middle
        // even against an outside strong hand, with a shallower angle.
        const V2 Funnel = FMath::Abs(H.P.Y) <= T.Gap ? Weak : Edge;
        const double Strength = (Weak | Funnel) > 0 ? B.AngleStrength : FMath::Square(B.AngleStrength);
        const double Shade = FMath::Min(double(Profile.LaneM), Strength * Profile.ShadeM);
        const V2 Spot = H.P + Dir * FMath::Min(Range, Cushion) - Funnel * Shade;
        const bool Close = Distance <= FMath::Min(B.CloseoutDistanceM, Profile.EngageM);
        const bool Square = M.Facing(P, H.P);
        N.Target = M.Bound(Spot);
        if (!Passed && !Outside && !H.Hold && !H.Committed && !H.Lay)
            N.GuardDepthM=Cushion;
        // A constant hand-up pose masks the authored guard locomotion.
        N.Palm |= H.Hold || H.Committed || H.Lay;
        if (Passed || !Close || !Square)
        {
            // A lost hip stays lost until normal movement wins it back.
            P.Route = Passed ? ERoute::Recover : ERoute::Closeout;
            // A protected stopper can ask for a paid turn toward the ball
            // as soon as it arrives in reach, even before facing settles.
            if (!Passed && Call.Id == M.Id && Call.Retreating && I == Call.Stopper &&
                Distance <= Profile.EngageM && P.Free() && M.CanSprint(I) && !P.GuardState.Exhausted)
            {
                N.PressureAssist = true;
                N.PressureStick = {};
            }
            if (Passed)
            {
                N.Target = H.P + Dir * FMath::Min(Range, double(B.RecoverErrorM));
                // Request the shared drop step, which must win the hip back
                // at running speed before the stance can re-engage.
                N.PressureAssist = Close && P.Free() && M.CanSprint(I) && !P.GuardState.Exhausted;
                N.PressureStick = {};
            }
            N.Urgent = true;
        }
        else
        {
            P.Route = Distance > Profile.EnterM ? ERoute::Closeout : ERoute::Face;
            N.Stance = true;
            N.PressureAssist = P.Free() && !P.GuardState.Exhausted && M.CanSprint(I);
            // LockdownSpot already shows the baseline. Ask only for the
            // residual shade and keep the stick below the disengage cone.
            const double Lateral = ((Edge * Profile.ShowM - Funnel * Shade) | Side) /
                                   FMath::Max(Profile.ShadeM, UE_SMALL_NUMBER);
            const double Drop = FMath::Max(0., Cushion - Profile.LockSpotM) /
                                FMath::Max(Profile.DropM*Profile.LockFineTune, UE_SMALL_NUMBER);
            const V2 Radial = Unit(Offset);
            V2 Stick = Side * Lateral + Dir * Drop;
            // LockdownSpot reads radial stick as a request to drop off. Keep
            // lateral shading from accidentally adding depth on an angled matchup.
            const double MaxDrop = Profile.ReleaseDot - UE_KINDA_SMALL_NUMBER;
            Stick -= Radial * FMath::Max(0., (Stick | Radial) - MaxDrop);
            N.PressureStick = Stick.GetClampedToMaxSize(1);
        }
        // Square up first. A reaching animation here gives the driver a
        // free shoulder before the ordinary drive check gets a chance.
        if (!Call.Retreating && !M.TeamReach[M.TeamOf(I)] && P.Free() && !H.Shield && !H.Committed)
        {
            // Follow the visible root, including the lateral plant of a spin.
            const V2 At = H.P + (H.CrossAge ? M.HandleDelta(H, H.CrossAge, H.CrossAge + T.Poke)
                                             : H.Velocity * T.Poke);
            if (M.CanPoke(I, At, T.Poke))
                N.Edge.Reach = true;
        }
    }
    else
    {
        auto &Q = M.A[Mark];
        P.Route = ERoute::Deny;
        N.Target = GuardSpot(R, Mark);
        if (!SprintBack && Defense==FHeroStyle::Deny && Gap(Q.P,H.P)>B.HelpInM)
            N.Target=M.Bound(Q.P+Unit(H.P-Q.P)*.70+Unit(R.Hoop-Q.P)*.32);
        if (Defense==FHeroStyle::Hedge && M.Data[Mark].ArcShot()<B.ShooterRange &&
            Gap(Q.P,H.P)<B.HelpInM && Gap(Q.P,R.Hoop)>T.Under)
            N.Target=M.Bound(N.Target+(H.P-N.Target).GetClampedToMaxSize(1.05));
        if (Range >= M.DunkLimits.RimAttackM && Gap(Q.P,R.Hoop) >= M.DunkLimits.RimAttackM &&
                 Q.Route == ERoute::Space && FPlayerTendency::Read(M,I).Style == FPlayerTendency::Lockdown)
        {
            // Start nearer the passing lane. A real interception still
            // needs the normal flight windows, reach and recovery time.
            const V2 Lane = FMath::ClosestPointOnSegment2D(N.Target,H.P,Q.P);
            N.Target += (Lane-N.Target).GetClampedToMaxSize(LaneShade);
        }
        bool Anchor = R.D.Ratings().PaintAnchor();
        // Protect the rim early against an inbound power approach. Stay out
        // with a spaced shooter if the kick-out itself is the larger threat.
        const bool PowerLane = false;
        const bool CanHelp = PowerLane && M.Data[Mark].ArcShot() < B.ShooterRange && Gap(Q.P, H.P) > B.HelpInM;
        if (Anchor && (M.CanAfford(I)) &&
            (Gap(Q.P, R.Hoop) < T.Partner.SpaceM || CanHelp))
            N.Target = R.Hoop + (N.Target - R.Hoop).GetClampedToMaxSize(T.RoofZone - T.Decision.ArrivalM);
        N.Stance = Gap(P.P, N.Target) <= B.RecoveredM;
        if (Gap(P.P, Q.P) > B.CloseoutDistanceM)
        {
            P.Route = ERoute::Recover;
            N.Urgent = true;
            N.Palm = M.Data[Mark].ArcShot() >= B.ShooterRange;
        }
    }
}

void Board(FMatch &G, const FPlanRead &R)
{
    auto &M = R.M;
    auto &T = M.T;
    int I = R.I;
    auto &P = G.A[I];
    auto &N = G.Plans[I];
    bool Attack = M.TeamOf(I) == M.Team;
    V2 S = M.ReboundSpot;
    bool Loose = M.Phase == EPlay::Loose;
    if (Loose)
        S = M.Goal;
    // Leave the glass to the other attackers. At half court the safety
    // can meet a long outlet without committing to either sideline.
    const int Safety = Attack && M.Audit.Trio.Id == M.Id ? M.Audit.Trio.Safety : -1;
    if (I == Safety && M.Reserved != I)
    {
        P.Route = ERoute::Outlet;
        N.Target = -Unit(R.Hoop) * T.Partner.LaneClearM;
        N.Run = Gap(P.P, N.Target) > T.Defense.RecoveredM;
        return;
    }
    if (!Loose && !Attack)
    {
        P.Route = ERoute::Box;
        if (StopAttempt(G, R))
            return;
    }
    bool Yield = false;
    int Best = I;
    float First = ETA(M, I, S);
    // Prefer the better rebounder on a close race. Keep the real arrival
    // time for outlet decisions and never apply this to a stripped ball.
    const bool OnGlass = !Loose || M.ReboundAvailable;
    auto Priority = [&](int J, float Arrival) {
        return Arrival - (OnGlass ? .14f*FHiddenRatings::Edge(M.Data[J].Ratings().Rebounding) : 0.f);
    };
    for (int J : M.Teammates(I))
    {
        if (J == Safety && M.Reserved != J) continue;
        Yield |= M.Selected == J && (M.Reserved == J || (M.A[J].Free() && Gap(M.A[J].P, M.Ball) <= T.Rebound));
        const float Time = ETA(M, J, S);
        const float Candidate=Priority(J,Time), Current=Priority(Best,First);
        if (Candidate < Current || (Candidate == Current && (M.Data[J].Power > M.Data[Best].Power ||
            (M.Data[J].Power == M.Data[Best].Power && J < Best))))
        {
            First = Time;
            Best = J;
        }
    }
    const bool Lead = Best == I;
    auto &Mate = M.A[Best];
    // One safety is already back. Keep the spare rebounder opposite a
    // short miss without crossing the first rebounder's path. Once loose,
    // the live carom and the normal ETA ordering take precedence again.
    if (Attack && !Lead && !Yield && M.Phase == EPlay::Shot && !M.Ultimate &&
        Safety >= 0 && M.Reserved < 0 && Gap(S,R.Hoop) <= T.Under &&
        FMath::Abs(M.Origin.Y) > T.Decision.ArrivalM && P.P.Y*M.Origin.Y < 0)
    {
        V2 Weak = R.Hoop - Unit(R.Hoop)*T.Gap;
        Weak.Y = FMath::Sign(P.P.Y)*T.Partner.LaneClearM;
        if (Gap(Weak,S) >= T.Gap && LineGap(S,P.P,Weak) >= T.Gap)
        {
            P.Route = ERoute::Crash;
            N.Target = M.Bound(Weak);
            N.Urgent = Gap(P.P,Weak) > T.Rebound;
            return;
        }
    }
    // The second rebounder can start the next play while her teammate
    // controls the glass. Keep the nearer athlete and all live blocks home.
    if (!Lead && !Yield && (Mate.Free() || M.Reserved == Best) &&
        (First < M.Duration - M.Elapsed + T.Decision.PerceptionS || M.Reserved == Best) &&
        M.Human != M.TeamOf(I) && !M.Ultimate)
    {
        const auto &Kit = M.Data[I];
        const auto &Other = M.Data[Best];
        const bool Primed = M.Charge(I) >= M.ChargeCost(I) * T.Ability.PrimeFraction;
        V2 Next = M.Rim(1 - M.Team);
        if (Attack && Primed && (Kit.UltimatePrimary == "GateSwat" || Kit.UltimatePrimary == "RimCatch"))
        {
            P.Route = ERoute::Outlet;
            N.Target = Next + Unit(S - Next) * T.Defense.HelpDepthM;
            N.Run = true;
            return;
        }
        if (!Attack && (Kit.Ratings().RunsAhead() || (Primed && (Kit.UltimatePrimary == "DoubleSpinFade" || Kit.UltimatePrimary == "ShammgodDunk")) ||
            (Other.UltimatePrimary == "BlindGlassLob" && M.Charge(Best) >= M.ChargeCost(Best) * T.Ability.PrimeFraction) ||
            (Other.UltimatePrimary == "SplitLaser" && M.Charge(Best) >= M.ChargeCost(Best) * T.Ability.PrimeFraction)))
        {
            P.Route = ERoute::Outlet;
            N.Target = V2(0, P.P.Y < 0 ? -T.Partner.LeakWidthM : T.Partner.LeakWidthM);
            N.Urgent = true;
            return;
        }
    }
    if (Yield || ((Attack || Loose) && !Lead))
    {
        P.Route = ERoute::Outlet;
        N.Target = R.Hoop + V2((M.Team ? 1 : -1) * T.Partner.OutletDepthM, 0);
        const auto Outlets = M.Teammates(Yield ? M.Selected : Best);
        if (Outlets.Num() > 1)
            N.Target.Y = (I < Outlets.Last() ? -1 : 1) * T.Partner.LeakWidthM;
        return;
    }
    if (Attack)
        P.Route = ERoute::Crash;
    N.Target = S;
    N.Urgent = Gap(P.P, S) > T.Rebound;
    if (Loose)
    {
        N.Edge.Jump = M.Z>1.35f && Gap(P.P, M.Ball)<T.Rebound && M.Reserved<0 && M.Elapsed<M.Duration;
        return;
    }
    float Left = M.Duration - M.Elapsed;
    N.Stance = !N.Urgent;
    if (P.Mark >= 0)
    {
        auto &Q = M.A[P.Mark];
        V2 Axis = Unit(Q.P - S);
        if (!Attack)
            N.Target += Axis * T.Defense.BoxOffsetM;
        if (Q.Sealed && Left >= T.Partner.HipTimeS && Gap(P.P, S) > T.Rebound)
            N.Target = Q.P + Across(Axis) * ((I % 2 ? 1 : -1) * T.Gap);
    }
    // A strong box-out earns the first jump too. Previously the leader
    // stayed grounded while the opponent reached above her.
    if (!Attack && M.Phase==EPlay::Dunk && !M.Alley.Valid()) return;
    if ((M.Leader != I || M.Data[I].Ratings().Rebounding>=75) &&
        Gap(P.P, S) <= M.Radius(I) && Left > 0 && Left <= T.Jump * .5f)
        N.Edge.Jump = true;
}
} // namespace HoopsAI
