#include "TrioPlay.h"
#include "FinishRead.h"
#include "RimProtection.h"
#include <algorithm>
#include "AIScreens.h"
#include "DriveRead.h"
#include "CourtReport.h"

namespace
{
void PublishMotion(FTrioMotionRequests::FSlot &S, const FMatch &M, int I, const FTrioMotion::FCue &Cue)
{
    const auto &P = M.A[I];
    const bool Continuing = Cue.Actor >= 0 && Cue.Possession == S.Cue.Possession &&
        Cue.Actor == S.Cue.Actor && Cue.Target == S.Cue.Target && Cue.Action == S.Cue.Action &&
        (Cue.Action != FTrioMotion::EAction::Route || S.Route == P.Route);
    if (!Continuing)
    {
        S.Cue = Cue;
        S.Started = M.Live;
    }
    else
        S.Cue.DistanceM += V2::Distance(P.P, S.Last);
    S.Last = P.P;
    S.Route = P.Route;
    S.Cue.Interrupted = M.LocalTeams ? !M.Cpu[I] : I == M.Selected;
}
}

void FTrioMotionRequests::Impact(const FMatch &M, int Screener, int Guard)
{
    const auto Cue = FTrioMotion(M, M.T.Trio).RequestScreen(Screener, Guard, FTrioMotion::EScreen::Impact);
    if (Cue.Actor < 0) return;
    for (int I : {Screener, Guard})
        PublishMotion(Slots[I], M, I, Cue);
}

void FTrioMotionRequests::SealBroken(const FMatch &M, int Inside, int Rival)
{
    // Glass alone confirms the break. Keep the pinned rival's entry axis,
    // and let the inside player return to stride as soon as the seal ends.
    auto Cue = Slots[Rival].Cue;
    if (Cue.Action != FTrioMotion::EAction::Seal || Cue.Interrupted || Cue.Possession != M.Id ||
        Cue.Actor != Inside || Cue.Target != Rival) return;
    Cue.Action = FTrioMotion::EAction::SpinOff;
    PublishMotion(Slots[Rival], M, Rival, Cue);
}

void FTrioMotionRequests::Update(const FMatch &M)
{
    if (M.Harness)
        HoopsAI::ObserveScreenPressure(M, *this);
    const FTrioMotion Motion(M, M.T.Trio);
    int Paired = 0;
    auto Pair = [&](const FTrioMotion::FCue &Cue)
    {
        if (Cue.Actor < 0 || Cue.Target < 0) return;
        const int Mask = (1 << Cue.Actor) | (1 << Cue.Target);
        if (Paired & Mask) return;
        Paired |= Mask;
        for (int I : {Cue.Actor, Cue.Target})
            PublishMotion(Slots[I], M, I, Cue);
    };
    for (int I : M.Players())
    {
        const auto &P = M.A[I];
        if (P.Sealed)
            Pair(Motion.RequestBoxOut(I, P.Rival));
        if (P.Route != ERoute::Set || M.Phase != EPlay::Carry) continue;
        // A switch changes the handler's mark. Keep the original navigator
        // until the screen ends, including a confirmed impact from Sweep.
        const auto &Old = Slots[I].Cue;
        const bool Same = Old.Actor == I && Old.Possession == M.Id && Old.Target >= 0 &&
                          Slots[I].Route == ERoute::Set;
        const int Guard = Same ? Old.Target : M.A[M.Owner].Mark;
        if (!M.IsPlayer(Guard)) continue;
        const V2 In = (M.Rim(M.Team) - P.P).GetSafeNormal();
        const bool Under = ((M.A[Guard].P - P.P) | In) > 0;
        using EScreen = FTrioMotion::EScreen;
        const auto Response = Same && Old.Action == FTrioMotion::EAction::Impact ? EScreen::Impact :
            !M.ScreenAware(I,Guard) ? EScreen::Set :
            (M.A[Guard].Bowl.GoUnder || Under) ? EScreen::Under : EScreen::Over;
        Pair(Motion.RequestScreen(I, Guard, Response));
    }
    for (int I : M.Players())
        if (!(Paired & (1 << I)))
        {
            auto &S = Slots[I];
            if (Motion.ContinueSpinOff(I, S.Cue, M.Live - S.Started))
            {
                PublishMotion(S, M, I, S.Cue);
                continue;
            }
            PublishMotion(S, M, I, Motion.RequestRoute(I));
        }
}

namespace HoopsAI
{
// Who must get to the basket is independent of whether a block is still
// possible. A teammate already defending the rim keeps the others on the
// ball and the kick-out. A fallen or stunned defender cannot cover it.
int PaintRunner(const FMatch& M)
{
    if (M.PosterLocked) return -1;
    const V2 Hoop=M.Rim(M.Team);
    int Best=-1;
    double Near=UE_BIG_NUMBER;
    for (int J:M.Opponents(M.Owner))
    {
        const auto& Q=M.A[J];
        const double Dist=Gap(Q.P,Hoop);
        if (Q.Down || Q.Stun || Q.Broken || !Q.FinishClip.IsNone()) continue;
        if (Dist<=M.PosterReachM+.85 && (Q.Air || Q.Free())) return -1;
        if (M.HumanControlled(J) || !Q.Free() || Q.Landing || Q.Sealed) continue;
        if (Dist<Near) { Best=J; Near=Dist; }
    }
    return Best;
}

namespace
{
struct FInteriorTrade
{
    int Big=-1, Guard=-1, Inside=-1, Outside=-1;
};

// A scram switch needs two defenders already close enough to take over.
// Use the observed court to choose; the live court can only veto a stale read.
bool Covered(const FMatch& M, int D, int Target, int Previous)
{
    const auto& Q=M.A[D];
    if (M.HumanControlled(D) || !Q.Free() || Q.Stun || Q.Broken || Q.Landing ||
        Q.LaidOutByScreen() || Q.Bowl.StumbleSpan) return false;
    const auto& B=M.T.Defense;
    const auto& P=M.A[Target];
    const V2 Rim=M.Rim(M.Team);
    const bool Ball=Target==(M.Phase==EPlay::Pass ? M.PassReceiver : M.Owner);
    const bool Urgent=Ball || Gap(P.P,Rim)<=B.HelpInM;
    const bool Shooter=M.Data[Target].ArcShot()>=B.ShooterRange;
    const bool Weak=!Urgent && M.Data[Target].ArcShot()<M.DefenseRules.PoorShooterBelow &&
        Gap(P.P,Rim)>B.HelpOutM;
    const double Limit=Urgent ? B.SwitchM+.15 : Shooter ? B.CloseoutDistanceM : Weak ? 4.2 : 3.1;
    const double Distance=Gap(Q.P,P.P);
    const double Before=Gap(M.A[Previous].P,P.P);
    // A guard who is already closer can pick up a missed assignment,
    // even in transition when the whole defense is recovering.
    const bool Rescue=!Ball && Distance+.35<Before && Distance<Limit+.8;
    if (!Rescue && (Distance>Limit || Distance>Before+(Urgent || Shooter ? .4 : 1.1))) return false;
    // Don't hand a cutter to someone trailing the play, or send two
    // defenders traveling in opposite directions past their new marks.
    if (Gap(Q.P,Rim)>Gap(P.P,Rim)+(Urgent ? .35 : .9)) return false;
    return Gap(Q.P+Q.Velocity*.12,P.P+P.Velocity*.12)<=Limit+(Rescue ? .9 : .55);
}

bool InteriorRole(const FAthleteRow& Q)
{
    return Q.Ratings().PaintAnchor() ||
        (Q.Style.Spot==FHeroStyle::Block && Q.Ratings().RimHelp>=65);
}

static V2 Nail(const FMatch& M)
{
    return Unit(M.Rim(M.Team))*(M.T.Length*.5-M.KeyLengthM);
}

static bool InKey(const FMatch& M,V2 At)
{
    return M.InPaint(At,M.Team);
}

// Once the drive reaches a waiting big, the cost of a long closeout
// belongs to the wings. Keep the old point on the ball until the big
// is in position. Use the same actual trade for the switch call.
static bool PaintRotation(FMatch& G,FMatch& M,FTrioCall& Call,FInteriorTrade& Trade,bool Pickup)
{
    const int Previous=Call.PaintGuard;
    Call.PaintGuard=-1;
    if (M.Basics || M.Phase!=EPlay::Carry || G.Phase!=M.Phase ||
        G.Owner!=M.Owner) return false;
    const int H=M.Owner, Point=G.A[H].Mark;
    const V2 Ball=M.A[H].P, Hoop=M.Rim(M.Team);
    const auto& Driver=M.A[H];
    if (!InKey(M,Ball))
    {
        if (M.Ultimate || !Driver.RimFinish() || !(Driver.Lay || Driver.Committed) ||
            !InKey(M,LayReleaseSpot(M,Driver,Hoop))) return false;
    }
    if (M.TeamOf(Point)!=1-M.Team) return false;
    const auto Available=[&](int I) {
        const auto& Q=M.A[I];
        return !G.HumanControlled(I) && Q.Free() && !Q.Sealed && !Q.Stun && !Q.Broken &&
            !Q.LaidOutByScreen() && !Q.Bowl.StumbleSpan && !Q.Landing;
    };
    // A team without a designated anchor can still use its best rim
    // defender. Keep quicker perimeter players on their closeouts.
    float Protection=0;
    for (int D:M.Opponents(H))
        if (Available(D) && InKey(M,M.A[D].P))
            Protection=FMath::Max(Protection,RimProtection::Protection(M,D));
    double Best=UE_BIG_NUMBER;
    for (int D:M.Opponents(H))
    {
        const auto& Kit=M.Data[D];
        if (!Available(D) || !InKey(M,M.A[D].P) ||
            (!InteriorRole(Kit) && RimProtection::Protection(M,D)<Protection)) continue;
        const double Cost=Gap(M.A[D].P,Hoop)+.5*Gap(M.A[D].P,Ball)-(D==Previous ? .8 : 0.);
        if (Cost<Best) { Best=Cost; Call.PaintGuard=D; }
    }
    const int Big=Call.PaintGuard;
    if (Big<0) return false;
    for (int I:M.Players()) M.A[I].Mark=G.A[I].Mark;
    const int Outside=M.A[Big].Mark;
    if (M.TeamOf(Outside)!=M.Team) { Call.PaintGuard=-1; return false; }
    Call.Retreating=false;
    Call.PickupUntil=M.Live;
    Call.PaintRunner=-1;
    const auto& B=M.T.Defense;
    const auto& Q=M.A[Big];
    const bool Ready=Gap(Q.P,Ball)<=B.SwitchM+.15 && M.CanSeeShooter(Q) &&
        Gap(Q.P,Hoop)<=Gap(Ball,Hoop)+.35;
    // Once on the first pickup, uncross the two other matchups. The
    // guard needs a clear route to the big's old mark before an exchange
    // inside the key. A settled possession keeps the usual paint lock.
    auto Shorter=[&](int A,int X,int D,int Y)
    {
        const double Now=Gap(M.A[A].P,M.A[X].P)+Gap(M.A[D].P,M.A[Y].P);
        const double Next=Gap(M.A[A].P,M.A[Y].P)+Gap(M.A[D].P,M.A[X].P);
        return Next+B.MinCushionM<Now;
    };
    if (Big!=Point && Ready && Available(Point) && (!InKey(M,M.A[Outside].P) ||
        (Pickup && Gap(M.A[Point].P,M.A[Outside].P)<=B.SwitchM && Shorter(Big,Outside,Point,H))))
    {
        // Prefer the simple exchange. If both outlets are outside, the
        // weak side can take the shooter and hand the point a shorter run.
        M.A[Big].Mark=H;
        M.A[H].Mark=Big;
        M.A[Point].Mark=Outside;
        M.A[Outside].Mark=Point;
        int Rotate=Point;
        for (int J:M.Teammates(Big))
        {
            if (J==Point || !Available(J)) continue;
            const int Other=M.A[J].Mark;
            if (M.TeamOf(Other)!=M.Team || InKey(M,M.A[Other].P)) continue;
            auto Cost=[&](int D,int O)
            {
                const V2 At=M.A[O].P;
                const bool Three=M.BeyondThree(Gap(At,Hoop),At.Y);
                return ETA(M,D,At+(Hoop-At).GetClampedToMaxSize(B.CloseoutGapM))*
                    (Three ? 1.5 : 1.);
            };
            if (Cost(J,Outside)+Cost(Point,Other)+M.T.Decision.SwitchGain <
                Cost(Point,Outside)+Cost(J,Other))
            {
                M.A[J].Mark=Outside;
                M.A[Outside].Mark=J;
                M.A[Point].Mark=Other;
                M.A[Other].Mark=Point;
                Rotate=J;
            }
        }
        if (M.Live-Call.InteriorAt>=1.2f) Trade={Big,Rotate,H,Outside};
    }
    if (Pickup && M.A[H].Mark==Big)
    {
        const auto Wings=M.Teammates(Big);
        const int A=Wings[0], D=Wings[1], X=M.A[A].Mark, Y=M.A[D].Mark;
        if (Available(A) && Available(D) && M.TeamOf(X)==M.Team && M.TeamOf(Y)==M.Team &&
            X!=H && Y!=H && (Big==Point || InKey(M,M.A[X].P) || InKey(M,M.A[Y].P)) &&
            Shorter(A,X,D,Y))
        {
            M.A[A].Mark=Y;
            M.A[Y].Mark=A;
            M.A[D].Mark=X;
            M.A[X].Mark=D;
            if (Trade.Big==Big) Trade.Guard=M.A[Outside].Mark;
        }
    }
    auto& Read=M.Audit.Help;
    Read={};
    Read.Id=M.Id;
    Read.Handler=H;
    Read.Point=M.A[H].Mark;
    G.Audit.Help=Read;
    return true;
}

// Cache the nine arrival costs once per read. Penalize a mismatch on the
// perimeter by foot speed and on the block by strength. Switching has a cost.
void AssignMarks(FMatch &G, FMatch &M, bool Pickup, const FTrioCall &Call, FInteriorTrade& Trade)
{
    const auto &B = M.T.Defense;
    const auto Off = M.TeamPlayers(M.Team);
    const auto Def = M.TeamPlayers(1 - M.Team);
    const V2 Hoop = M.Rim(M.Team);
    const int HumanMark = M.TeamOf(M.Selected) == 1 - M.Team ? M.NearestOpponent(M.Selected) : -1;
    const auto &H = M.A[M.Owner];
    const bool CanTrade = M.Phase == EPlay::Carry && !H.Committed && !H.Hold;
    const bool Settled=(CanTrade || M.Phase==EPlay::Pass) && !Call.Retreating &&
        M.Live>=Call.CommitUntil &&
        G.Phase==M.Phase && G.Owner==M.Owner && M.InFrontcourt(H.P) &&
        !H.Lay && !H.Air && !G.A[G.Owner].Committed && !G.A[G.Owner].Hold &&
        G.Audit.Help.Vacated<0 && G.Audit.Help.Pending<0 && G.Trap.Handler<0;
    // A screen or a help rotation can earn a real mismatch. Don't
    // repair it while the offense is still using the advantage.
    const bool MatchSize=!M.Basics && Settled && !Pickup && M.Live>=Call.CoverUntil;
    const bool CanCall=Settled && M.Live-Call.InteriorAt>=1.2f;
    bool Interior[3]{};
    float Cost[3][3]{};
    for (int D = 0; D < Def.Num(); ++D)
    {
        const int I = Def[D];
        const auto &Q = M.Data[I];
        Interior[D]=Settled && InteriorRole(Q);
        for (int O = 0; O < Off.Num(); ++O)
        {
            const int J = Off[O];
            const auto &A = M.Data[J];
            if (Pickup)
            {
                Cost[D][O] = Gap(M.A[I].P, M.A[J].P);
                continue;
            }
            const V2 At = M.A[J].P;
            const int Skill = A.ArcShot() >= B.ShooterRange ? A.Handle - Q.Steal : A.Power - Q.Power;
            const int Pace = Settled && Gap(At,Hoop)>B.HelpOutM ? A.Pace-Q.Pace : 0;
            const float Mismatch = FMath::Max3(0,Skill,Pace);
            const auto Defense=Q.Style.Defense;
            const float SwitchCost=Defense==FHeroStyle::Switch ? .38f : Defense==FHeroStyle::Drop ? 1.6f : 1.f;
            const float Fit=J==M.Owner && Defense==FHeroStyle::Press ? -.44f :
                Defense==FHeroStyle::Deny && A.ArcShot()>=B.ShooterRange ? -.32f :
                Defense==FHeroStyle::Drop && A.Power>=75 ? -.42f : 0.f;
            const float Pair=MatchSize ? RimProtection::InteriorMatch(A,Q) : 0.f;
            Cost[D][O] = Fit - B.MatchWeightS*Pair + ETA(M, I, At + (Hoop - At).GetClampedToMaxSize(B.CushionM)) +
                B.MatchWeightS * Mismatch / M.T.Decision.RatingScale +
                (G.A[I].Mark == J ? 0.f : M.T.Decision.SwitchGain*SwitchCost);
            // Preserve a good interior matchup against marginal perimeter
            // fit gains. A visible pass or a genuine closeout still wins.
            if (Interior[D] && G.A[I].Mark==J && Gap(At,Hoop)<=B.HelpOutM &&
                Gap(M.A[I].P,At)<=B.CloseoutDistanceM && M.Phase==EPlay::Carry)
                Cost[D][O]-=.28f;
            // Prefer to finish the rotation, but let a real breakdown win.
            if (Settled && M.Live-Call.InteriorAt<.85f && G.A[I].Mark==J &&
                (I==Call.InteriorCaller || I==Call.InteriorPartner) && Gap(M.A[I].P,At)<B.CloseoutDistanceM)
                Cost[D][O]-=.30f;
        }
    }
    // Enumerate the six assignments in stable slot order. A human
    // stays on the nearest opponent and the remaining marks stay reciprocal.
    const int Handler = M.Phase == EPlay::Pass && M.IsPlayer(M.PassReceiver) ? M.PassReceiver : M.Owner;
    // Hand over a contained dribbler only when the replacement has arrived.
    const int Point=G.A[Handler].Mark;
    const bool Contained=M.Phase==EPlay::Carry && !Call.Retreating && HumanMark<0 &&
        M.TeamOf(Point)==1-M.Team && !G.HumanControlled(Point) &&
        !G.A[Point].Down && !G.A[Point].Stun && !G.A[Point].Broken &&
        Gap(G.A[Point].P,G.A[Handler].P)<=B.SwitchM;
    float Minimum = UE_BIG_NUMBER;
    int Marks[3]{}, Order[] = {0, 1, 2};
    do
    {
        if (Call.Retreating && Call.Stopper >= 0)
        {
            if (Off[Order[Call.Stopper - Def[0]]] != Handler) continue;
            // Leave the low-priority mark to the rim protector.
            if (Off[Order[Call.Protector - Def[0]]] == Call.Shooter) continue;
        }
        else if (HumanMark >= 0 && Off[Order[M.Selected - Def[0]]] != HumanMark)
            continue;
        if (Contained && Off[Order[Point-Def[0]]]!=Handler)
        {
            int Next=0;
            while (Off[Order[Next]]!=Handler) ++Next;
            if (!Covered(M,Def[Next],Handler,Point) || !Covered(G,Def[Next],Handler,Point)) continue;
        }
        float Value = 0;
        for (int K = 0; K < Def.Num(); ++K)
            Value += Cost[K][Order[K]];
        FInteriorTrade Candidate;
        for (int K=0; K<Def.Num(); ++K)
        {
            if (!CanCall || !Interior[K]) continue;
            const int Big=Def[K], Inside=Off[Order[K]], Outside=G.A[Big].Mark;
            if (Inside==Outside || M.TeamOf(Outside)!=M.Team) continue;
            const int Guard=G.A[Inside].Mark;
            if (M.TeamOf(Guard)!=1-M.Team || Interior[Guard-Def[0]] ||
                Off[Order[Guard-Def[0]]]!=Outside) continue;
            // A poor shooter can be covered from the lane. A cutter
            // approaching the block should be handed off before she arrives.
            auto Depth=[&](int J)
            {
                const auto& P=M.A[J];
                const double RangeM=Gap(P.P+P.Velocity*.18,Hoop);
                const bool Sag=J!=Handler && M.Data[J].ArcShot()<M.DefenseRules.PoorShooterBelow;
                return RangeM-(Sag ? FMath::Clamp(RangeM-3.,0.,1.6) : 0.);
            };
            const double Inner=Depth(Inside), Outer=Depth(Outside);
            if (Inner>M.ThreeLine()-.5 || Outer<B.HelpInM+.5 || Outer-Inner<.8) continue;
            if (!Covered(M,Big,Inside,Guard) || !Covered(M,Guard,Outside,Big) ||
                !Covered(G,Big,Inside,Guard) || !Covered(G,Guard,Outside,Big)) continue;
            Candidate={Big,Guard,Inside,Outside};
            Value-=Pickup ? 1.8f : M.Data[Big].Ratings().PaintAnchor() ? 1.1f : .85f;
            break;
        }
        if (Value >= Minimum)
            continue;
        Minimum = Value;
        Trade=Candidate;
        for (int K = 0; K < Def.Num(); ++K)
            Marks[K] = Off[Order[K]];
    } while (std::next_permutation(Order, Order + Def.Num()));
    for (int K = 0; K < Def.Num(); ++K)
    {
        const int D = Def[K], O = Marks[K];
        M.A[D].Mark = O;
        M.A[O].Mark = D;
    }
}

// A change of ends always starts a retreat. Keep the first runner on the
// rim through an outlet or a beaten pickup. Only a stop ends the assignment.
bool ReadRetreat(const FMatch &G, const FMatch &M, FTrioCall &Call)
{
    if (Call.PickupUntil >= 0) return false;
    const bool Carry = M.Phase == EPlay::Carry;
    const bool Flight = M.Phase == EPlay::Pass || M.Phase == EPlay::Inbound;
    const auto &H = M.A[M.Owner];
    const V2 Rim = M.Rim(M.Team);
    const double Range = Gap(H.P, Rim);
    // The opening catch can turn into a break too. Don't leave all three
    // defenders level at midcourt while the handler builds speed.
    if (M.Id<=1 && !Call.Retreating)
    {
        if (!Carry || M.Basics || M.DefenseRules.TurboLockdown || M.InFrontcourt(H.P) ||
            (H.Velocity|Unit(Rim-H.P))<M.T.DriveSpeed) return false;
        // After the defense has matched up, keep the normal middle pickup.
        // A sprint up the outside lane still needs a safety behind it.
        if (M.Live-Call.Started>.8f)
        {
            const V2 Projected=H.P+H.Velocity*M.T.Decision.MinHoldS;
            if (!H.Sprinting || H.Velocity.Size()<=M.Speed(M.Owner) ||
                FMath::Abs(Projected.Y)<M.T.Defense.CushionM ||
                FMath::Abs(Projected.Y)<FMath::Abs(H.P.Y)) return false;
        }
    }
    // An established half-court pick ends transition even when the passer
    // is still lifting. Keep current marks while the defense reads the pick.
    if (Call.PickAt>=0 && M.Live<Call.CoverUntil && M.InFrontcourt(H.P) &&
        M.InFrontcourt(M.A[Call.Setter].P))
    {
        Call.Retreating=false;
        Call.PickupUntil=M.Live;
        return false;
    }
    const bool Set = Range <= M.T.Partner.SetRangeM && H.Caught >= M.T.Partner.HipTimeS &&
        H.Velocity.Size() <= M.DefenseRules.SetSpeedMps;
    // A stopped advance outside the arc need not acquire a formal pressure
    // lock. Release the anchor once a square guard is holding the drive lane.
    bool Contained = false;
    if (Carry && M.InFrontcourt(H.P) && H.Caught >= M.T.Partner.HipTimeS &&
        H.Velocity.Size() <= M.DefenseRules.SetSpeedMps)
    {
        const FPlanRead Read(M,M.Owner);
        for (int D : M.RivalOrder(M.Owner))
        {
            const auto &Q = M.A[D];
            if (Q.Free() && !Q.Stun && !Q.Broken && Gap(Q.P,H.P) <= M.T.Defense.SwitchM &&
                M.CanSeeShooter(Q) && InDrivePath(Read,Q,Rim))
            {
                Contained = true;
                break;
            }
        }
    }
    if ((!Carry && !Flight) || (Carry && (H.Hold || H.Committed || H.Lay || Set || Contained || M.IsContained(M.Owner))))
    {
        const bool Pickup = Call.Retreating;
        Call.Retreating = false;
        Call.PickupUntil = M.Live + M.T.Decision.MinHoldS;
        return Pickup;
    }
    const V2 Ball = Flight ? M.Goal : H.P;
    const V2 In = Unit(Rim - Ball);
    const auto Def = M.TeamPlayers(1 - M.Team);
    auto Available = [&](int J)
    {
        return M.IsPlayer(J) && ((G.LocalTeams || G.Basics) ? G.Cpu[J] : J != M.Selected);
    };
    // ETA projects the ordinary motor, lock time and remaining sprint fuel.
    // Avoid swapping on every small difference in the projected feet.
    auto FirstTo = [&](V2 Spot, int Exclude)
    {
        int First = -1;
        float Earliest = UE_BIG_NUMBER;
        for (int J : Def)
        {
            if (J == Exclude || !Available(J)) continue;
            const auto &P = M.A[J];
            const float Time = ETA(M, J, Spot) + FMath::Max3(P.Down, P.Stun, P.Landing);
            if (Time < Earliest)
            {
                Earliest = Time;
                First = J;
            }
        }
        return First;
    };
    if (Call.PaintRunner>=0 && Call.Protector!=Call.PaintRunner)
    {
        Call.Protector=Call.PaintRunner;
        Call.Stopper=-1;
    }
    if (!Available(Call.Protector) || M.A[Call.Protector].Down || M.A[Call.Protector].Stun)
    {
        const V2 Cover=Range<=M.DunkLimits.RimAttackM ? Rim-In*M.T.Defense.HelpDepthM : Nail(M);
        Call.Protector = FirstTo(Cover,-1);
        // After a make, prefer the best rim coverage within one read of
        // the fastest arrival. Never delay a live break for a trailing big.
        if (G.MadePossession && Call.Protector>=0)
        {
            float Arrival=ETA(M,Call.Protector,Cover)+M.A[Call.Protector].Landing;
            const float Latest=Arrival+M.T.Decision.MinHoldS;
            float Best=RimProtection::Protection(M,Call.Protector);
            for (int J:Def)
                if (Available(J) && !M.A[J].Down && !M.A[J].Stun && !M.A[J].Broken)
                {
                    const float Score=RimProtection::Protection(M,J);
                    const float Time=ETA(M,J,Cover)+M.A[J].Landing;
                    if (Time<=Latest && (Score>Best || (Score==Best && Time<Arrival)))
                    {
                        Call.Protector=J;
                        Best=Score;
                        Arrival=Time;
                    }
                }
        }
        Call.Stopper = -1;
    }
    if (Call.Protector < 0)
    {
        Call.Retreating = false;
        return false;
    }
    Call.Retreating = true;
    const int Handler = Flight && M.IsPlayer(M.PassReceiver) ? M.PassReceiver : M.Owner;
    // Keep a closeout through the catch. Otherwise FirstTo excludes the
    // very defender who stepped out, sending them back inside on the pass.
    if (M.Phase==EPlay::Pass && Call.PaintRunner<0 && Available(Call.Stopper) &&
        G.A[Handler].Mark==Call.Protector && FMath::Abs(Ball.Y)>2.35 &&
        Gap(Ball,Rim)>M.DunkLimits.RimAttackM &&
        Gap(M.A[Call.Protector].P,Ball)<M.DefenseRules.EngageM &&
        Gap(M.A[Call.Protector].P,Ball)<Gap(M.A[Call.Stopper].P,Ball))
    {
        const int Closing=Call.Protector;
        Call.Protector=Call.Stopper;
        Call.Stopper=Closing;
    }
    if (!Available(Call.Stopper) || G.A[Handler].Mark!=Call.Stopper || M.A[Call.Stopper].Down ||
        M.A[Call.Stopper].Stun)
    {
        const V2 Meet=M.InFrontcourt(Ball) ? Ball+In*M.DefenseRules.SpotM : Rim-In*M.ThreeLine();
        Call.Stopper = FirstTo(Meet,Call.Protector);
    }

    // Keep reciprocal marks even when the only other slot is human.
    // The protector can leave the lesser threat until the team matches up.
    const int Previous=Call.Shooter;
    Call.Shooter=-1;
    int Wing=-1;
    for (int D:Def) if (D!=Call.Protector && D!=Call.Stopper) Wing=D;
    // The third defender takes the immediate kick-out. A credible arc
    // shooter arriving in range outranks a non-shooter in the corner.
    auto Priority=[&](int J)
    {
        const V2 At=M.A[J].P + M.A[J].Velocity*M.T.Decision.PerceptionS;
        const double Distance=Gap(At,Rim);
        const bool Catch=Distance<=M.ThreeLine()+M.DefenseRules.EngageM;
        const bool Wide=Catch && !InKey(M,At) && FMath::Abs(At.Y)>M.KeyHalfWidthM;
        const bool Corner=Wide && FMath::Abs(At.X-Rim.X)<M.T.Defense.HelpInM && M.BeyondThree(Distance,At.Y);
        const bool Threat=Catch && Distance>M.DunkLimits.RimAttackM &&
            M.Data[J].ArcShot()>=M.T.Defense.ShooterRange;
        // The nail takes the cutter. On a two-man leak match the nearer
        // release, with a small preference for an existing assignment.
        const double Reach=Wing>=0 ? Gap(M.A[Wing].P,At) : 0.;
        const double Rating=Catch ? .01*M.Data[J].ArcShot() : 0.;
        return 4.*Threat + 2.*Corner + Wide + Rating -
            .08*FMath::Min(Reach,double(M.ThreeLine())) + (J==Previous ? M.T.Drive.HipRoomM : 0.f);
    };
    for (int J:M.Teammates(Handler))
        if (Call.Shooter<0 || Priority(J)>Priority(Call.Shooter)) Call.Shooter=J;
    return false;
}
} // namespace

V2 RetreatSpot(const FMatch &M, const FTrioCall &Call, int I)
{
    const auto &B = M.T.Defense;
    const V2 Rim = M.Rim(M.Team);
    const V2 Ball = M.Phase == EPlay::Carry ? M.A[M.Owner].P : M.Goal;
    const V2 In = Unit(Rim - Ball);
    if (I == Call.Protector || I == Call.Stopper)
    {
        // Keep depth tied to the basket. Only lead across the driving lane,
        // so a small stick turn cannot reverse the goal-side test.
        const bool Anchor = I == Call.Protector;
        const double Depth = Gap(Ball, Rim);
        if (Anchor && Depth>M.DunkLimits.RimAttackM && Call.PaintRunner!=I)
        {
            // Stage centrally until the point defender is between ball and hoop.
            // The third defender takes Shooter, leaving the other wing to us.
            const V2 LineSpot=Nail(M);
            if (M.Phase==EPlay::Inbound || !M.IsPlayer(Call.Stopper) ||
                !M.IsPlayer(Call.Shooter)) return LineSpot;
            const auto& Guard=M.A[Call.Stopper];
            const double Ahead=(Guard.P-Ball)|In;
            const bool ScreenedOff=Guard.Down || Guard.Stun || Guard.Broken ||
                Ahead<=0 || Gap(Guard.P,Ball+In*Ahead)>M.DefenseRules.EnterM;
            // Leave the nail before a baseline runner reaches the gather.
            // Use the trip from the nail, not the remaining distance, so
            // making progress toward the block cannot cancel the rotation.
            const auto& Carrier=M.A[M.Owner];
            const V2 Block=Rim-In*(B.HelpDepthM+B.MinCushionM);
            const double LeadTime=Gap(LineSpot,Block)/M.Speed(I)+M.T.Decision.PerceptionS;
            if (M.Phase==EPlay::Carry && ScreenedOff && FMath::Abs(In.Y)>.5 && M.InFrontcourt(Ball) &&
                (Carrier.Velocity|Unit(Rim))>M.T.DriveSpeed &&
                Depth-M.DunkLimits.RimAttackM<=Carrier.Velocity.Size()*LeadTime)
                return Block;
            // Stay inside the cutter and the ball until the point guard
            // can actually see and contain the push. A trailing guard is
            // not protection even if their feet are close to the lane.
            const bool PointSet=!ScreenedOff && Ahead<=M.DefenseRules.EngageM &&
                FMath::Abs((Guard.P-Ball)^In) <= M.DefenseRules.LaneM+M.T.Drive.HipRoomM &&
                (Guard.Face|Unit(Ball-Guard.P))>=M.T.Cone;
            const V2 Shade=LineSpot+(Rim-In*Gap(Rim,LineSpot)-LineSpot).GetClampedToMaxSize(B.MinCushionM);
            const int Handler=M.Phase==EPlay::Pass && M.IsPlayer(M.PassReceiver) ? M.PassReceiver : M.Owner;
            for (int J:M.Teammates(Handler))
            {
                if (J==Call.Shooter) continue;
                const auto& Wing=M.A[J];
                const V2 At=Wing.P+Wing.Velocity*.18;
                if (InKey(M,At)) return Rim+(At-Rim).GetClampedToMaxSize(B.HelpDepthM);
                if (!PointSet || Depth>M.ThreeLine()+2.) return Shade;
                if (Gap(At,Rim)>M.ThreeLine()+1.5 ||
                    (FMath::Abs(At.Y)<2.35 && M.Data[J].ArcShot()<B.ShooterRange)) continue;
                if (M.Data[J].ArcShot()<B.ShooterRange)
                    return LineSpot+(At-LineSpot).GetClampedToMaxSize(B.MinCushionM);
                for (int D:M.Opponents(J))
                    if (D!=I && D!=Call.Stopper && !M.A[D].Down && !M.A[D].Stun &&
                        Gap(M.A[D].P,At)<B.SwitchM) return LineSpot;
                return At+(Rim-At).GetClampedToMaxSize(M.DefenseRules.SpotM);
            }
            return LineSpot;
        }
        const int BallPlayer=M.Phase==EPlay::Pass && M.IsPlayer(M.PassReceiver) ? M.PassReceiver : M.Owner;
        const bool Shooter=M.Data[BallPlayer].ArcShot()>=B.ShooterRange;
        const double Line = Shooter ? M.ThreeLine()-M.T.Drive.PlantBufferM :
            .5 * (M.ThreeLine() + M.DunkLimits.RimAttackM);
        const double Meet = Anchor ? B.HelpDepthM :
            FMath::Min(Line, FMath::Max(double(B.HelpDepthM), Depth - M.DefenseRules.SpotM));
        const V2 Velocity = M.Phase == EPlay::Carry ? M.A[M.Owner].Velocity : V2::ZeroVector;
        const double Closing = Velocity | In;
        const double Time = Closing > M.DefenseRules.MotionMps ?
            FMath::Clamp((Depth - Meet) / Closing, 0., double(M.T.Partner.HipTimeS)) : 0.;
        const V2 Lead = (Velocity - In * Closing) * Time;
        // Project the anticipated line back toward the rim. The anchor
        // stays in the paint even if the carrier is running to a corner.
        return Rim - In * Meet + Lead.GetClampedToMaxSize(Anchor ? B.MinCushionM : M.DefenseRules.EnterM);
    }
    // Meet a running shooter on the arc instead of chasing the last
    // sampled position. Follow cuts inside rather than holding the line.
    const auto &Receiver=M.A[Call.Shooter];
    const V2 Wing=Receiver.P+Receiver.Velocity*M.T.Decision.PerceptionS-Rim;
    const double Arc = M.CornerThreeM > 0 && FMath::Abs(Wing.Y) >= M.CornerThreeM ?
        M.CornerThreeM : M.ThreeLine();
    const double GapM=M.Data[Call.Shooter].ArcShot()>=B.ShooterRange ?
        M.T.Drive.PlantBufferM : B.MinCushionM;
    return Rim + Wing.GetClampedToMaxSize(Arc - GapM);
}

void InboundRetreat(FMatch &M)
{
    // The inbound moves on the dead-ball clock. Re-evaluate at the catch
    // with the ordinary delayed read, including anyone who has since landed.
    FTrioCall Call;
    ReadRetreat(M, M, Call);
    if (!Call.Retreating) return;
    M.InboundRead.OutletGuard=Call.Stopper;
    for (int J : M.TeamPlayers(1 - M.Team))
        if (M.LocalTeams ? M.Cpu[J] : J != M.Selected)
            M.Formation[J] = M.Bound(RetreatSpot(M, Call, J));
}

double DriveApproachSpeed(const FMatch &M, const FIntent &Plan, V2 From, V2 Dir, double Speed)
{
    // Leave time to turn when a guard slides in during the next read.
    // Limit only the component aimed at the hip. A lateral exit or a
    // sprint past a trailing defender keeps its normal speed.
    const auto &Rules = M.T.Drive;
    const double Time = FMath::Max(Rules.ApproachS, M.T.Decision.PerceptionS);
    const double React = M.T.Decision.PerceptionS + 1 / M.T.Decision.Hz;
    const int Chaser = ScreenUse::HipChaser(M, Plan);
    for (int K = 0; K < M.TeamSize; ++K)
    {
        // The hip route already steers around this mark. Keep the full
        // anticipation margin for every helper, including a switching big.
        if (Chaser >= 0 && M.RivalOrder(M.Owner)[K] == Chaser) continue;
        const auto &Q = Plan.Seen[K];
        if (Q.Air || Q.Stun || Q.Broken || Q.Down || Q.Bowl.StumbleSpan)
            continue;
        const V2 Hip = Q.P - From;
        const double Closing = Unit(Hip) | Dir;
        if (Closing <= UE_SMALL_NUMBER)
            continue;
        // A priced outside route already cleared this defender's shoulder.
        // Keep the body sweep and braking check if they step into the lane.
        const bool Racing = Plan.DriveMark >= 0 && Plan.Run && Plan.Urgent &&
            M.RivalOrder(M.Owner)[K] == Plan.DriveMark;
        const double Width = M.T.Gap + (Racing ? 0.f : Rules.HipRoomM);
        // A running helper can reach the shoulder and plant between reads.
        // Reserve only the space she is closing, as for a shuffling guard.
        const V2 Slide = Q.Velocity * React;
        const double Side = Hip ^ Dir;
        if (FMath::Abs(Side) >= Width &&
            FMath::Sign(Side) * ((Hip + Slide) ^ Dir) >= Width)
            continue;
        // Do not wait at the defender's old feet. Use only the retreat
        // they cannot brake out of before the next observation. Closing
        // help still costs room and a planted guard yields no free space.
        const double Away=FMath::Max(0.,Q.Velocity|Unit(Hip));
        const double BrakeGuard=FMath::Max(.01,double(M.Braking(M.RivalOrder(M.Owner)[K])));
        const double Drift=FMath::Min(React,Away/BrakeGuard);
        const double Room = FMath::Max(0., LineGap({}, Hip, Hip + Slide) - Width) +
            Drift*(Away-.5*BrakeGuard*Drift);
        if (M.Live <= Plan.AdvantageUntil || Away>M.T.PlantSpeed)
        {
            const double Brake = M.Braking(M.Owner);
            // v * reaction + v^2 / (2a) <= remaining separation.
            const double Limit = FMath::Sqrt(FMath::Square(Brake * React) + 2 * Brake * Room) - Brake * React;
            Speed = FMath::Min(Speed, Limit / Closing);
            continue;
        }
        Speed = FMath::Min(Speed, Room / (Time * Closing));
    }
    return Speed;
}

bool ComparableTrioFeeds(const FPlanRead &Read, const FDelivery &A, const FDelivery &B)
{
    const auto &M = Read.M;
    const auto &Call = M.Audit.Trio;
    auto Available = [](const FDelivery &Pass)
    {
        return Pass.Value >= 0 && Pass.Open && !Pass.Risk && !Pass.Mandatory && !Pass.Cut;
    };
    return Call.Handler == Read.I && Call.PreviousOutlet >= 0 && Available(A) && Available(B) &&
        Gap(M.A[Call.Roller].P, Read.Hoop) > M.T.Defense.HelpOutM &&
        FMath::Abs(A.Value - B.Value) <= M.T.Pass.ValueOpen;
}

void PlanTeam(FMatch &G, FMatch &M)
{
    ObserveOops(G);
    auto &Call = G.Audit.Trio;
    const auto &H = M.A[M.Owner];
    const auto &B = M.T.Partner;
    const bool NewTrip = Call.Id != M.Id;
    if (NewTrip)
    {
        Call = {};
        Call.Id = M.Id;
        Call.Started = M.Live - FMath::Max(0.f, M.T.Possession - M.Clock);
    }
    // The high guard can be the shooter. Re-evaluate during flight so a
    // landing shooter can trade places, then keep the safety through the carom.
    if (M.Phase != EPlay::Loose) Call.Safety = -1;
    if (M.Phase == EPlay::Shot || M.Phase == EPlay::Dunk)
    {
        const V2 Rim = M.Rim(M.Team);
        for (int J : M.TeamPlayers(M.Team))
        {
            if ((G.LocalTeams || G.Basics) ? !G.Cpu[J] : J == M.Selected) continue;
            if (Call.Safety < 0 || Gap(M.A[J].P, Rim) > Gap(M.A[Call.Safety].P, Rim))
                Call.Safety = J;
        }
    }
    // Public sprint pose only. Include perception in the response time.
    if (Call.Handler != M.Owner || M.Phase != EPlay::Carry || !H.Sprinting)
        Call.SprintSeenAt = -1;
    if (M.Phase == EPlay::Carry && H.Sprinting && Call.SprintSeenAt < 0)
        Call.SprintSeenAt = M.Live - M.Audit.SampleAge;
    if (Call.Handler != M.Owner)
    {
        if (!NewTrip && M.Phase == EPlay::Carry && M.IsPlayer(M.Passer) && M.Passer == Call.Handler)
        {
            ++Call.Passes;
            ScreenOnCatch(G, M);
            G.Audit.LastOutlet[M.Passer] = M.Owner;
        }
        Call.Handler = M.Owner;
        Call.PreviousOutlet = G.Audit.LastOutlet[M.Owner];
        auto Pair = M.Teammates(M.Owner);
        auto Inside = [&](int J)
        {
            const auto &D = M.Data[J];
            // Leave a comparable finisher free to cut when a specialist can screen.
            return D.Finish + D.Power - D.Range - D.Handle + (D.Ratings().ScreenSpecialist() ? 32 : 0);
        };
        if (Inside(Pair[1]) > Inside(Pair[0]) || M.A[Pair[0]].Down)
            Pair.Swap(0, 1);
        Call.Roller = Pair[0];
        Call.Wing = Pair[1];
        if (PreferNearPick(G, M, Call.Roller, Call.Wing))
            Swap(Call.Roller, Call.Wing);
        Call.Side = H.P.Y > 0 ? -1 : 1;
    }
    // B assigns one teammate at input time, even during an automatic cooldown.
    if (M.IsPlayer(Call.Wing))
    {
        const auto &WingPlan = G.Plans[Call.Wing];
        if (M.Phase == EPlay::Carry && WingPlan.CalledPick && WingPlan.Id == M.Id && WingPlan.Owner == M.Owner)
            Swap(Call.Roller, Call.Wing);
    }
    PlanPressBreak(G, M);
    if (M.Phase == EPlay::Carry && FMath::Abs(H.P.Y) > B.LaneClearM)
        Call.Side = H.P.Y > 0 ? -1 : 1;
    // Keep the weak corner and opposite slot independent even after a skip
    // or a human drive down the sideline. Allow the big to lift to the top.
    Call.Wide = OutletSpot(M, Call);
    Call.High = Spot(M, B.SpotsMWing, -Call.Side);
    if (Gap(H.P, Call.High) < B.SpaceM)
    {
        const V2 Top = Spot(M, B.SpotsMTop, 1);
        const V2 Corner = Spot(M, B.SpotsMCorner, -Call.Side);
        Call.High = Gap(H.P, Top) > Gap(H.P, Corner) ? Top : Corner;
        if (Gap(H.P, Call.High) < B.SpaceM)
            Call.High = M.Bound(Top - Unit(M.Rim(M.Team)) * B.SpaceM);
    }
    // The chaser can anticipate a pick they see. A teammate's warning
    // does not start the read early on a blind off-ball screen.
    for (int S : M.Teammates(M.Owner))
    {
        const auto &Pick=G.Audit.Picks[S];
        if (!Pick.Active(M.Id) || Pick.User==Pick.Ball || Pick.At==Call.PickAt ||
            M.A[S].Route!=ERoute::Set || !M.IsPlayer(Pick.Guard)) continue;
        Call.Cutter=Pick.User;
        Call.Setter=S;
        Call.Chaser=Pick.Guard;
        Call.PickAt=Pick.At;
        Call.CoverUntil=M.Live+3.f;
        Call.ReadAt=-1;
    }
    const auto Previous = G.Audit.Help;
    Call.PaintRunner=-1;
    const bool Carry=M.Phase==EPlay::Carry;
    const bool Finish=M.Phase==EPlay::Dunk ||
        (M.Phase==EPlay::Pass && M.LobFlight && Gap(M.Goal,M.Rim(M.Team))<=M.T.LayTravel) ||
        (Carry && (H.Lay || (H.Committed && (H.Finish==EFinish::Auto || H.Finish==EFinish::Power))));
    // Rotate before the gather on a live break. Preserve a defender
    // holding the driving lane and keep half-court closeouts on shooters.
    const bool Push=Carry && !H.Hold && !H.Committed && !H.DeadDribble && !M.IsContained(M.Owner) &&
        (H.Velocity|Unit(M.Rim(M.Team)-H.P))>=M.T.DriveSpeed &&
        (Gap(H.P,M.Rim(M.Team))<=M.DunkLimits.RimAttackM ||
         ((Call.Retreating || Transition(M)) &&
          Gap(H.P+H.Velocity*.40,M.Rim(M.Team))<=M.DunkLimits.RimAttackM));
    if (Finish || Push)
    {
        const int J=PaintRunner(M);
        if (J>=0)
        {
            const auto& Q=M.A[J];
            const bool InFront=M.CanSeeShooter(Q) && Gap(Q.P,H.P)<=M.DefenseRules.EngageM &&
                InDrivePath(FPlanRead(M,M.Owner),Q,M.Rim(M.Team));
            if (!InFront || M.Phase==EPlay::Dunk) Call.PaintRunner=J;
        }
    }
    const bool Pickup = ReadRetreat(G, M, Call);
    const bool Screen=(Call.CoverUntil>M.Live || Call.CommitUntil>M.Live) && !Pickup && !Call.Retreating;
    bool Keep=false;
    if (Screen)
    {
        const int D=Call.Chaser;
        if (Call.ReadAt<0 && (M.ScreenAware(Call.Setter,D) ||
            M.Phase==EPlay::Pass || M.Owner==Call.Cutter))
        {
            const float IQ=FMath::Clamp((M.Data[D].Steal-50.f)/50.f,0.f,1.f);
            Call.ReadAt=M.Live-M.Audit.SampleAge+FMath::Lerp(.40f,.20f,IQ);
        }
        const int Threat=M.Phase==EPlay::Pass && M.IsPlayer(M.PassReceiver) ? M.PassReceiver : M.Owner;
        const int Mark=G.A[Threat].Mark;
        const bool Emergency=!M.IsPlayer(Mark) || M.A[Mark].Down || M.A[Mark].Stun ||
            (Gap(M.A[Threat].P,M.Rim(M.Team))<M.T.LayTravel &&
             Gap(M.A[Mark].P,M.A[Threat].P)>M.T.OpenGap);
        Keep=!Emergency && (M.Live<Call.CommitUntil || Call.ReadAt<0 || M.Live<Call.ReadAt);
    }
    FInteriorTrade Trade;
    const bool Protecting=PaintRotation(G,M,Call,Trade,Pickup);
    if (!Protecting && !Keep && (Pickup || Call.Retreating || NewTrip || !M.IsPlayer(G.A[M.Owner].Mark) ||
        (M.Live >= Call.PickupUntil && (Previous.Handler != M.Owner ||
        M.Live >= Previous.HoldUntil || M.Phase != EPlay::Carry))))
        AssignMarks(G, M, Pickup, Call, Trade);
    else if (!Protecting)
        for (int I : M.Players())
            M.A[I].Mark = G.A[I].Mark;
    if (Call.Retreating)
    {
        M.Audit.Help = {};
        M.Audit.Help.Id = M.Id;
        M.Audit.Help.Handler = M.Owner;
        M.Audit.Help.Point = Call.Stopper;
        G.Audit.Help = M.Audit.Help;
    }
    else if (!Protecting)
        HelpRead(G, M);
    if (Trade.Big>=0 && M.A[Trade.Big].Mark==Trade.Inside && M.A[Trade.Guard].Mark==Trade.Outside &&
        M.Audit.Help.Helper<0)
    {
        Call.InteriorCaller=Trade.Big;
        Call.InteriorPartner=Trade.Guard;
        Call.InteriorAt=M.Live;
    }
    // A real help rotation can still cover a beaten teammate. Do not let
    // the next cost comparison immediately undo the defender's commitment.
    if (Screen && G.A[Call.Cutter].Mark!=M.A[Call.Cutter].Mark)
        Call.CommitUntil=M.Live+.60f;
    M.Audit.Trio = Call;
    for (int I : M.Players())
        G.A[I].Mark = M.A[I].Mark;
}

} // namespace HoopsAI
