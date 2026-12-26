#include "AIScreens.h"
#include "SetBook.h"
#include "AITendencies.h"
#include "AIAdvantage.h"
#include "Scouting.h"
#include "CourtReport.h"

namespace HoopsAI
{
bool ScreenSpecialist(FName Id)
{
    return FHiddenRatings::Get(Id).ScreenSpecialist();
}

namespace
{
// A specialist can travel half a metre farther for a comparable screen.
constexpr double ScreenPreferenceM = .5;

bool CanSend(const FMatch &G, const FMatch &M, int I)
{
    return M.IsPlayer(I) && M.A[I].Free() &&
        ((G.LocalTeams || G.Basics) ? G.Cpu[I] : I != G.Selected);
}

int PointGuard(const FMatch &M)
{
    const int Held = M.ContainingDefender(M.Owner);
    if (Held >= 0) return Held;
    for (int J : M.RivalOrder(M.Owner))
        if (M.IsLockedDown(J)) return J;
    return M.NearestOpponent(M.Owner);
}

int PickGuard(const FMatch &M)
{
    const auto Edge = Advantage(M, M.Owner);
    if (!Edge.Beaten) return PointGuard(M);

    // A beaten mark can still be nearest. Leave the lane clear unless
    // another defender actually steps in front of the ball.
    const V2 Ball = M.A[M.Owner].P;
    const V2 In = Unit(M.Rim(M.Team) - Ball);
    int Best = INDEX_NONE;
    double Distance = M.DefenseRules.EngageM;
    for (int J : M.RivalOrder(M.Owner))
    {
        const auto &Q = M.A[J];
        const V2 To = Q.P - Ball;
        if (J == Edge.Defender || !Q.Free() || Q.Bowl.StumbleSpan > 0 || (To | In) <= 0 ||
            FMath::Abs(To ^ In) > M.T.Drive.HelpCorridorM || To.Size() > Distance) continue;
        Best = J;
        Distance = To.Size();
    }
    return Best;
}

bool Pressed(const FMatch &M, int D, float Radius)
{
    const auto &H = M.A[M.Owner];
    return !H.Committed && !H.Lay && !H.Hold &&
           (Gap(M.A[D].P, H.P) <= Radius || M.IsContained(M.Owner) || M.IsLockedDown(D));
}

// A closeout can trigger the first run before the guard arrives. Reserve
// a full approach after that interval only if pressure is still building.
float ApproachBudget(const FMatch &M)
{
    const auto &B = M.T.Partner;
    return 2 * B.ApproachS + B.SetFeetS;
}

void RouteTo(FMatch &G, int I, ERoute Route, V2 At, float Time)
{
    auto &P = G.A[I];
    auto &N = G.Plans[I];
    P.Route = Route;
    P.RouteTime = Time;
    N.Target = P.Destination = G.Bound(At);
    // Run at the usual off-ball pace, preserving the normal turbo reserve
    // for contact and the roll. Only an explicit call overrides that reserve.
    N.Urgent = Route == ERoute::Approach && N.CalledPick;
    N.Run = Route != ERoute::Set;
    // Budget for both actions on the way in. A speculative poster against
    // a distant helper should not slow the approach with turbo to spare.
    if (Route == ERoute::Approach)
        N.RimFuel = FMath::Min(N.RimFuel, G.T.DunkCost + G.BowlRules.HardCost);
}

// Read whether the guard and ball will meet during the approach. Require a
// projected tight contest for a long closeout so a sag alone keeps width.
bool ClosingOnBall(const FMatch &M, int D, float Radius)
{
    const auto &H = M.A[M.Owner];
    const auto &Q = M.A[D];
    const auto &B = M.T.Partner;
    const V2 Offset = Q.P - H.P;
    const double Range = Offset.Size();
    if (Range > B.SetRangeM || (Offset | (M.Rim(M.Team) - H.P)) <= 0) return false;
    const V2 Relative = Q.Velocity - H.Velocity;
    return LineGap({}, Offset, Offset + Relative * B.ApproachS) <= (Range > B.SpaceM ? M.T.Pass.PressureM : Radius);
}

// Approach the back shoulder from the screener's side. If the guard shades
// one lane, free the opposite hip. Avoid a shoulder outside the sideline.
V2 Shoulder(const FMatch &M, int I, int D, int Request = 0)
{
    const auto &H = M.A[M.Owner];
    const auto &Q = M.A[D];
    const auto &B = M.T.Partner;
    const V2 In = Unit(M.Rim(M.Team) - H.P);
    const V2 Face = Q.Face.IsNearlyZero() ? -In : Unit(Q.Face);
    const V2 Side = Across(Request ? In : -Face);
    const V2 To = Q.P - H.P;
    const double Shade = To | Across(In);
    const double Lateral = (M.A[I].P - Q.P) | Side;
    // Once lined up with a hip, keep it. Using the full screen width as
    // a dead zone could steer across the defender on the last step.
    const double Sign = Request ? Request : FMath::Abs(Lateral) > M.T.Decision.ArrivalM ? FMath::Sign(Lateral) :
                        FMath::Abs(Shade) > M.T.Decision.ArrivalM ? -FMath::Sign(Shade) :
                        Lateral < 0 ? -1. : 1.;
    // A sagging guard gets a high pick on the way in, never a chase to the rim.
    if (To.Size() > B.SpaceM)
    {
        if (ClosingOnBall(M, D, M.DefenseRules.EngageM))
            return M.Bound(Q.P + Q.Velocity * B.HipTimeS + Side * Sign * M.T.Gap);
        return M.Bound(H.P + In * B.ScreenForwardM + Across(In) * Sign * B.ScreenSideM);
    }
    // Lead the moving shoulder while the roller is still wide.
    // Shorten the prediction to the plant time as the screener arrives.
    const double Travel = Gap(M.A[I].P, Q.P) / FMath::Max(M.Speed(I), UE_SMALL_NUMBER);
    const double Lead = FMath::Clamp(Travel, double(B.SetFeetS), double(B.HipTimeS));
    const V2 Base = Q.P - Face * M.T.Decision.ArrivalM +
                    (Q.Velocity * Lead).GetClampedToMaxSize(B.ScreenSideM);
    const V2 Hip = Side * Sign * M.T.Gap;
    const V2 At = M.Bound(Base + Hip);
    return Gap(At, Q.P) < M.T.Gap - M.T.Decision.ArrivalM ? M.Bound(Base - Hip) : At;
}
}

FScreenRead ReadScreen(const FMatch &M, int Screener)
{
    FScreenRead Read;
    if (M.Phase != EPlay::Carry || !M.IsPlayer(M.Owner)) return Read;
    for (int J : M.RivalOrder(M.Owner))
    {
        const auto &Hit = M.A[J].Bowl;
        if (Screener<0 && M.IsPlayer(Hit.ScreenBy))
        {
            const auto& Use=M.Audit.Picks[Hit.ScreenBy];
            if (Use.Active(M.Id) && Use.User!=M.Owner) continue;
        }
        if (Hit.ScreenId != M.Id || Hit.ScreenLeft <= 0 ||
            (Screener >= 0 && Hit.ScreenBy != Screener) ||
            (Hit.ScreenBy >= 0 && !M.IsTeammate(M.Owner, Hit.ScreenBy)))
            continue;
        // Two defenders can brush the same pick. A real opening wins
        // over another defender slipping past the screener.
        Read = {J, Hit.ScreenBy, Hit.ScreenResult == EScreenResult::Caught ||
                                 Hit.ScreenResult == EScreenResult::LaidOut};
        if (Read.Won) break;
    }
    return Read;
}

void CallPick(FMatch &G, FVector2D Request)
{
    const auto &H = G.A[G.Owner];
    const auto &B = G.T.Partner;
    int S = -1;
    double Best = UE_BIG_NUMBER;
    for (int I : G.Teammates(G.Owner))
    {
        if (!CanSend(G, G, I)) continue;
        const auto At = G.A[I].P;
        double Cost = Gap(H.P, At);
        if (G.TeamSize == 3)
        {
            // Prefer strength among nearby options, but leave a spaced corner intact.
            Cost -= B.ScreenSideM * G.Data[I].Power / double(G.T.Decision.RatingScale);
            if (ScreenSpecialist(G.Data[I].Id)) Cost -= ScreenPreferenceM;
            if (Gap(At, Spot(G, B.SpotsMCorner, At.Y < 0 ? -1 : 1)) < B.LaneClearM)
                Cost += B.SpaceM;
        }
        if (Cost < Best) { Best = Cost; S = I; }
    }
    if (S < 0) return;
    for (int I : G.Teammates(G.Owner))
    {
        if (I == S) continue;
        G.Plans[I].CalledPick = false;
        G.Plans[I].PickSide = 0;
        if (G.A[I].Route == ERoute::Approach || G.A[I].Route == ERoute::Set)
            RouteTo(G, I, ERoute::Space, G.A[I].P, 0);
    }
    auto &N = G.Plans[S];
    N = {};
    N.Id = G.Id;
    N.Owner = G.Owner;
    N.Selected = G.Selected;
    N.Phase = G.Phase;
    N.CalledPick = true;
    if (G.TeamSize != 3 && G.A[S].Route == ERoute::Set) return;
    // Start toward the caller immediately. Scout the guard on the normal
    // delayed read, without looking at current opponent input or positions.
    const V2 In = Unit(G.Rim(G.Team) - H.P);
    const V2 Side = Across(In);
    int Sign = ((G.A[S].P - H.P) | Side) < 0 ? -1 : 1;
    if (G.TeamSize == 3)
    {
        const double Stick = Request | Side;
        if (FMath::Abs(Stick) > .25) Sign = Stick < 0 ? -1 : 1;
        N.PickSide = Sign;
        N.ChooseHip = FMath::Abs(Stick) <= .25;
    }
    RouteTo(G, S, ERoute::Approach, H.P + In * B.ScreenForwardM + Side * Sign * B.ScreenSideM,
            ApproachBudget(G));
}

bool FollowCalledPick(FMatch &G, const FPlanRead &R)
{
    const auto &M = R.M;
    auto &N = G.Plans[R.I];
    const auto &P = G.A[R.I];
    if (!N.PickSide || M.Phase != EPlay::Carry || !M.IsTeammate(M.Owner, R.I)) return false;
    if (!N.CalledPick)
    {
        if (!P.RouteTime) { N.PickSide = 0; return false; }
        N.Target = P.Destination;
        N.Run = true;
        return true;
    }
    const auto &B = M.T.Partner;
    if (N.ChooseHip)
    {
        // Choose once from the delayed floor. Do not flip hips in traffic.
        const int Guard = PointGuard(M);
        auto Space = [&](int Side)
        {
            const V2 At = Shoulder(M, R.I, Guard, Side);
            double Clear = B.SpaceM;
            for (int J : M.RivalOrder(M.Owner))
                if (J != Guard) Clear = FMath::Min(Clear, double(Gap(At, M.A[J].P)));
            return Clear;
        };
        if (Space(-N.PickSide) > Space(N.PickSide) + M.T.Decision.ArrivalM)
            N.PickSide *= -1;
        N.ChooseHip = false;
    }
    const int Wing = M.Team ? -N.PickSide : N.PickSide;
    V2 Pop = Spot(M, B.SpotsMWing, Wing);
    for (int J : M.Teammates(M.Owner))
        if (J != R.I && Gap(M.A[J].P, Pop) < B.SpaceM)
        {
            Pop = Spot(M, B.SpotsMTop, -Wing);
            const V2 Ball = M.A[M.Owner].P;
            auto Clear = [&](V2 At) {
                return Gap(At, Ball) >= B.SpaceM && Gap(At, M.A[J].P) >= B.SpaceM &&
                       LineGap(At, Ball, R.Hoop) >= B.LaneClearM;
            };
            if (!Clear(Pop))
                for (V2 At : {Spot(M, B.SpotsMCorner, Wing), Spot(M, B.SpotsMWing, -Wing),
                              Spot(M, B.SpotsMCorner, -Wing)})
                    if (Clear(At)) { Pop = At; break; }
        }
    return PlayScreen(G, R, true, Spot(M, B.SpotsMDunker, Wing), Pop, 0, B.PopEdge);
}

bool IsScreenRoller(const FMatch &M, int I)
{
    return M.IsTeammate(M.Owner, I) && (I == M.Audit.Trio.Roller || M.Teammates(M.Owner).Num() == 1);
}

bool HasScreenOutlet(const FMatch &M, int Screener)
{
    // A second free receiver can keep the kick-out available while the
    // roller screens a trap. Never take away the only emergency outlet.
    const V2 Ball = M.A[M.Owner].P;
    for (int J : M.Teammates(M.Owner))
    {
        if (J == Screener || !M.CanReceive(J) || !M.A[J].Free()) continue;
        const auto &P = M.A[J];
        if (ScreenInProgress(P, M.Plans[J]) || Gap(Ball, P.P) < M.T.Partner.LaneClearM) continue;
        if (Gap(M.A[ClosestRival(M, J, P.P)].P, P.P) > M.T.Pass.OpenM) return true;
    }
    return false;
}

bool ScreenInProgress(const FHooper &P, const FIntent &N)
{
    return N.CalledPick || P.Route == ERoute::Approach || P.Route == ERoute::Set;
}

static bool StartPick(const FMatch &G, const FMatch &M, int D, bool Show, float PressureM)
{
    if (D < 0 || G.ScreenWait[M.Team] || Deadline(M) <= M.T.Shot.BestLookByS)
        return false;
    const auto &H = M.A[M.Owner];
    if (H.Committed || H.Lay || H.Hold) return false;
    // Keep explicit calls, rare freelance possessions and real press relief.
    // Otherwise the big should give up the ball and become the screener.
    if (InsideFirst(M,M.Owner) && !M.Audit.Trio.BackcourtPress &&
        !Crowded(M,M.Owner,M.T.Pass.PressureM)) return false;
    // Move when a guard can engage stance, before tight pressure is recorded.
    const float Radius = FMath::Max(M.DefenseRules.EngageM, PressureM > 0 ? PressureM : M.T.Pass.PressureM);
    return Show || Pressed(M, D, Radius) || ClosingOnBall(M, D, Radius);
}

void ScreenOnCatch(FMatch &G, const FMatch &M)
{
    // The ball changed sides under pressure. Let the old screener clear
    // the hip, but never cut short a live G5 encounter or an open catch.
    float &Wait = G.ScreenWait[M.Team];
    if (Wait <= M.T.Partner.HipTimeS || ReadScreen(M).Guard >= 0) return;
    const int D = PickGuard(M);
    if (D >= 0 && Pressed(M, D, M.T.Pass.PressureM))
        Wait = M.T.Partner.HipTimeS;
}

bool PreferNearPick(const FMatch &G, const FMatch &M, int Roller, int Wing)
{
    // Only at a change of handler. Keep the inside player unless the wing
    // can screen the blind hip immediately and has a reason to switch.
    if (M.Phase != EPlay::Carry || !CanSend(G, M, Wing) || G.Plans[Roller].CalledPick) return false;
    const int D = PickGuard(M);
    if (!StartPick(G, M, D, false, 0) || !Pressed(M, D, M.T.Pass.PressureM)) return false;
    const V2 Guard = M.A[D].P;
    const double WingM = Gap(M.A[Wing].P, Guard);
    if (WingM > M.DefenseRules.EngageM || M.ScreenVisible(Wing, D)) return false;
    const double RollerM = Gap(M.A[Roller].P, Guard);
    return RollerM > M.T.Partner.SpaceM ||
           (ScreenSpecialist(M.Data[Wing].Id) && !ScreenSpecialist(M.Data[Roller].Id) &&
            WingM <= RollerM + ScreenPreferenceM);
}

float ScreenArrival(const FMatch &M, int I)
{
    const int Guard=PickGuard(M);
    if (Guard<0) return UE_BIG_NUMBER;
    return ETA(M,I,Shoulder(M,I,Guard),M.T.Decision.ArrivalM);
}

bool WantsScreen(const FMatch &G, const FMatch &M, bool Show, float PressureM)
{
    return M.Phase == EPlay::Carry && StartPick(G, M, PickGuard(M), Show, PressureM);
}

bool PlayScreen(FMatch &G, const FPlanRead &R, bool Show, V2 Roll, V2 Pop, float PressureM, float PopEdge)
{
    const auto &M = R.M;
    if (M.Phase != EPlay::Carry) return false;
    const auto &B = M.T.Partner;
    const auto &H = M.A[M.Owner];
    const int I = R.I;
    auto &P = G.A[I];
    auto &N = G.Plans[I];
    auto Exit = [&](bool Slip)
    {
        const auto& S=G.Audit.Set;
        const bool Named=S.Trip==G.Id && S.Phase==0 && Book::BallScreen(S.Index) && S.Slots[Book::Post]==I;
        const bool Shoot=Named ? S.Index==Book::PickPopIndex : R.D.ArcShot()>R.D.InsideShot()+PopEdge;
        RouteTo(G, I, Shoot ? ERoute::Pop : ERoute::Roll, Shoot ? Pop : Roll, B.CutS);
        P.Cool = B.CutCooldownS;
        N.CalledPick = false;
        N.Urgent = Slip && !Shoot;
        // When the original defender stays attached, permit a second
        // pick after the roll finishes instead of waiting out a whole call.
        if (!Slip && G.ScreenWait[M.Team]>B.CutS && !M.Breakaway(M.Owner) &&
            Gap(H.P,M.A[H.Mark].P)<=M.T.Pass.PressureM)
            G.ScreenWait[M.Team]=B.CutS;
        if (G.Harness && !Shoot)
            COURT_REPORT(TEXT("T3 roll off pick %.3f actor=%d"), G.Live, I);
    };
    // Check before ordering a plant and again before extending it. A
    // vacated pick should clear the dribble lane without spending a screen.
    auto ClearLane = [&]()
    {
        RouteTo(G,I,ERoute::Space,Pop,B.HoldS);
        // An abandoned approach didn't buy a screen. Allow a new shoulder
        // after a short reset, without erasing a previous pick's cooldown.
        P.Cool=B.HipTimeS;
        G.ScreenWait[M.Team]=FMath::Max(G.ScreenWait[M.Team],B.HipTimeS);
        return true;
    };
    const bool Automatic=M.TeamSize==3 && !N.CalledPick && !N.PickSide;
    if (P.Route == ERoute::Set)
    {
        N.Target = P.P;
        const auto& Use=G.Audit.Picks[I];
        if (Automatic && (!Use.Active(G.Id) || (Use.User==M.Owner && Use.Passed<0 &&
            Use.Result<0 && !Use.Switched)) && ReadScreen(M,I).Guard<0 && !ScreenUse::StillContested(G,M,I))
        {
            // Once the screen has actually planted, a defender retreating
            // creates a roll or pop. Only an empty approach resets to space.
            if (Use.Active(G.Id) && Use.Ball==M.Owner && !Use.Rejected)
            {
                Exit(false);
                return true;
            }
            return ClearLane();
        }
        if (ScreenUse::Hold(G,M,I))
        {
            P.RouteTime=FMath::Max(P.RouteTime,B.ScreenHoldS);
            return true;
        }
        if (N.PickSide)
        {
            // An idle encounter cannot keep refreshing an explicit call.
            const bool Used = Use.Active(G.Id) && Use.Ball == M.Owner &&
                (Use.Passed >= 0 || Use.Reported || Use.Rejected);
            const V2 In = Unit(R.Hoop - H.P);
            const bool Turn = (H.Velocity | In) >= M.T.DriveSpeed && ((P.P - H.P) | In) <= 0;
            if (G.Live >= N.PickUntil || Used || ReadScreen(M, I).Won || Turn) Exit(false);
            else if (P.RouteTime <= B.ScreenHoldS) P.RouteTime = B.ScreenHoldS;
            return true;
        }
        if (Use.Active(G.Id) && Use.Ball==M.Owner)
        {
            if (Use.Passed<0 && !Use.Reported && !Use.Rejected)
            {
                // Tracking can begin before the feet have finished setting.
                // Extend a live hold without skipping the remaining plant time.
                P.RouteTime=FMath::Max(P.RouteTime,B.ScreenHoldS);
                return true;
            }
            Exit(Use.Switched);
            return true;
        }
        // Protect the roll's gather cost. Banking a full poster matchup here
        // can leave a strong screener unable to commit turbo at contact.
        N.RimFuel = FMath::Min(N.RimFuel, M.T.DunkCost);
        // Read the actual contact, even when help has since switched marks.
        const auto Contact = ReadScreen(M, I);
        if (Contact.Attached())
        {
            // The guard is still negotiating the pick. Let the handler
            // use that separation before releasing to the rim or perimeter.
            if (P.RouteTime<=0) Exit(false);
            return true;
        }
        if (Contact.Won)
        {
            Exit(false);
            return true;
        }
        // Speed alone also describes a dribbler running into pressure.
        // Keep the pick available until the handler clears the guard's hip.
        const V2 In = Unit(R.Hoop - H.P);
        const bool Turn = (H.Velocity | In) >= M.T.DriveSpeed && ((M.A[PointGuard(M)].P - H.P) | In) <= 0;
        if (!P.RouteTime || (Turn && P.RouteTime <= B.ScreenHoldS))
            Exit(false);
        return true;
    }
    const bool Starting = P.Route != ERoute::Approach;
    const int Target = N.PickSide ? PointGuard(M) : PickGuard(M);
    if (Starting && !N.CalledPick && !StartPick(G, M, Target, Show, PressureM)) return false;
    const int D = Target >= 0 ? Target : PointGuard(M);
    const V2 At = Shoulder(M, I, D, N.PickSide);
    // In late freelance, only spend time on a reachable pick. A screen
    // already planted and an explicit human call retain their normal rules.
    if (Automatic && Deadline(G)<=Book::MinStartS &&
        (Deadline(G)<=M.T.Shot.BestLookByS+B.SetFeetS ||
         ETA(M,I,At)>Deadline(G)-M.T.Shot.BestLookByS-B.SetFeetS))
    {
        if (!Starting) return ClearLane();
        return false;
    }
    // A teammate already at the blind hip can plant on this read.
    if (Starting)
        RouteTo(G, I, ERoute::Approach, At, ApproachBudget(M));
    const double Radius = M.T.Decision.ArrivalM;
    const bool Arrived = Gap(P.P, At) <= Radius ||
        (Gap(P.P, P.Destination) <= Radius && Gap(P.P, At) <= B.ScreenSideM);
    const auto &Q = M.A[D];
    const double ToGuard = Gap(P.P, Q.P);
    // Stop on the near shoulder if the defender will run through this spot
    // while the feet set. Crossing their path now would miss the encounter.
    const double Closing = (P.P - Q.P) | Q.Velocity;
    // Round a stationary guard in plain sight while there is room.
    // Within a step of contact, plant rather than running through the hip.
    const double Step = M.Speed(I) / M.T.Verification.SimulationHz;
    const bool AtBody = Closing >= 0 && ToGuard <= M.T.Gap + (Closing > 0 ? Radius : FMath::Min(Step, Radius));
    const bool BlindHip = ToGuard <= B.ScreenSideM + Radius && !M.ScreenVisible(I, D);
    const bool Crossing = Closing > 0 && ToGuard <= M.BowlRules.ScreenClearM &&
        LineGap(P.P, Q.P, Q.P + Q.Velocity * B.SetFeetS) <= M.T.Gap;
    // Aim for a playable shoulder, not an exact point that moves on every
    // defensive slide. Start braking when the remaining coast ends there.
    const double Speed=P.Velocity.Size();
    const V2 Stop=P.P+Unit(P.Velocity)*M.StopDistance(I,Speed);
    const V2 GuardAtStop=Q.P+Q.Velocity*FMath::Min(double(B.HipTimeS),M.StopTime(I,Speed));
    const bool ShoulderReady=Automatic && Target>=0 && !Q.Down && !Q.Stun && !Q.Air &&
        Gap(H.P,P.P)<=B.SpaceM && ToGuard<=M.BowlRules.ScreenClearM+Radius &&
        Gap(Stop,GuardAtStop)<=M.BowlRules.ScreenClearM &&
        Gap(Stop,At)<=B.ScreenSideM && ((Stop-GuardAtStop)|(At-GuardAtStop))>0;
    const bool Ready=Arrived || AtBody || BlindHip || Crossing || ShoulderReady;
    if (Ready && (!Automatic || ScreenUse::HasChaser(M,I)))
    {
        // A pass can interrupt the approach. Only commit the remaining
        // cooldown once the pick plants, so the next handler can get help.
        const float Travel = FMath::Max(0.f, ApproachBudget(M) - P.RouteTime);
        G.ScreenWait[M.Team] = FMath::Max(B.SetFeetS + B.ScreenHoldS, B.ScreenCooldownS - Travel);
        if (N.PickSide) N.PickUntil = G.Live + 2.5f;
        RouteTo(G, I, ERoute::Set, P.P, B.SetFeetS + B.ScreenHoldS);
        ++G.Audit.Trio.Screens;
        if (G.Harness)
        {
            if (M.TeamSize == 3)
                COURT_REPORT(TEXT("TRIO PICK id=%d live=%.3f actor=%d"), M.Id, M.Live, I);
            else
                COURT_REPORT(TEXT("T3 screen planted %.3f actor=%d"), M.Live, I);
            COURT_REPORT(TEXT("AI PICK id=%d live=%.3f h=%d s=%d d=%d blind=%d called=%d"),
                M.Id, M.Live, M.Owner, I, D, int(!G.ScreenVisible(I, D)), int(N.CalledPick));
        }
    }
    // A brush can free the handler for just a stride. Keep coming
    // while a second body or the recovering mark is still in the lane.
    else if (Ready && (P.RouteTime<=B.SetFeetS || Target<0 ||
             (!Pressed(M,D,M.DefenseRules.EngageM) && !ClosingOnBall(M,D,M.DefenseRules.EngageM))))
        return ClearLane();
    else if (!P.RouteTime || (!N.CalledPick &&
             ((P.RouteTime <= B.ApproachS && !Pressed(M, D, M.DefenseRules.EngageM) &&
               !ClosingOnBall(M, D, M.DefenseRules.EngageM)) ||
              (Target < 0 && ((Q.P - H.P) | Unit(R.Hoop - H.P)) < -M.T.Gap))))
    {
        Exit(true);
        G.ScreenWait[M.Team] = B.CutS;
    }
    else
        RouteTo(G, I, ERoute::Approach, At, P.RouteTime);
    return true;
}

void PlanPressBreak(FMatch &G, const FMatch &M)
{
    auto &Call = G.Audit.Trio;
    Call.BackcourtPress = false;
    if (!G.MadePossession || M.Phase != EPlay::Carry ||
        (M.A[M.Owner].P | M.Rim(M.Team)) >= 0) return;
    const int D = PickGuard(M);
    if (D < 0 || !Pressed(M, D, M.T.Pass.OpenM + M.T.Pass.RiskBufferM)) return;
    Call.BackcourtPress = true;
    // Pick once for the whole team. Respect a manual call or an approach
    // already in motion even if the other teammate becomes closer.
    const int S = Call.Roller, W = Call.Wing;
    if (!CanSend(G, M, W) || ScreenInProgress(G.A[S], G.Plans[S])) return;
    if (!CanSend(G, M, S) || ScreenInProgress(G.A[W], G.Plans[W]) ||
        Gap(M.A[W].P, Shoulder(M, W, D)) < Gap(M.A[S].P, Shoulder(M, S, D)))
        Swap(Call.Roller, Call.Wing);
}

static V2 PressOutlet(const FMatch &M, int I, int S)
{
    const V2 Ball = M.A[M.Owner].P, Here = M.A[I].P;
    const V2 In = Unit(M.Rim(M.Team)), Side = Across(In);
    const auto &B = M.T.Partner;
    const double Open = M.T.Pass.OpenM;
    V2 Best = Here;
    double Value = -1.e6;
    auto Consider = [&](V2 At)
    {
        At = M.Bound(At);
        const V2 To = At - Ball;
        if ((To | In) < 1 || To.Size() < B.LaneClearM) return;
        // A defender on the ball is close to every pass at release.
        // Compare the lanes just beyond the release and through the catch.
        const V2 Start = Ball + Unit(To) * M.T.Gap;
        double Lane = Open, Catch = 2 * Open;
        for (int J : M.RivalOrder(I))
        {
            const auto &Q = M.A[J];
            const V2 Next = Q.P + (Q.Velocity * .3).GetClampedToMaxSize(1.3);
            Lane = FMath::Min(Lane, LineGap(Next, Start, At));
            Catch = FMath::Min(Catch, Gap(Next, At));
        }
        const double Space = FMath::Min(double(B.SpaceM), Gap(At, M.A[S].P));
        const double Score = 3 * Lane + Catch + .5 * Space - .32 * Gap(Here, At)
            + .15 * FMath::Min(6., To | In) - .4 * FMath::Max(0., To.Size() - 8.);
        if (Score > Value) { Best = At; Value = Score; }
    };
    Consider(Here);
    for (double Depth : {2., 4., 6., 8.})
        for (double Width : {-6., -3., 0., 3., 6.})
            Consider(Ball + In * Depth + Side * Width);
    return Best;
}

bool PressBreakSupport(FMatch &G, const FPlanRead &R)
{
    const auto &M = R.M;
    const auto &Call = M.Audit.Trio;
    const int I = R.I;
    if (!Call.BackcourtPress || (I != Call.Roller && I != Call.Wing) ||
        !CanSend(G, M, I)) return false;
    const auto &B = M.T.Partner;
    if (I == Call.Roller)
    {
        if (!PlayScreen(G, R, true, Spot(M, B.SpotsMDunker, Call.Side), Call.High,
                        M.T.Pass.PressureM, B.PopEdge)) return false;
        if (G.A[I].Route == ERoute::Approach) G.Plans[I].Urgent = true;
        return true;
    }
    const V2 At = PressOutlet(M, I, Call.Roller);
    RouteTo(G, I, ERoute::Space, At, B.HoldS);
    G.Plans[I].Urgent = Gap(At, M.A[I].P) > M.T.Decision.ArrivalM;
    return true;
}

void ObserveScreenPressure(const FMatch &M, FTrioMotionRequests &Audit)
{
    if (M.Phase != EPlay::Carry)
    {
        if (Audit.PressedHandler >= 0)
            COURT_REPORT(TEXT("AI PICK_END id=%d live=%.3f h=%d"), Audit.PressedId, M.Live, Audit.PressedHandler);
        Audit.PressedHandler = -1;
        return;
    }
    const int D = PointGuard(M);
    if ((Audit.PressedHandler != M.Owner || Audit.PressedId != M.Id) && Pressed(M, D, M.T.Pass.PressureM))
    {
        Audit.PressedHandler = M.Owner;
        Audit.PressedId = M.Id;
        bool Set = false, Coming = false;
        double Nearest = UE_BIG_NUMBER;
        for (int S : M.Teammates(M.Owner))
        {
            Set |= M.A[S].Route == ERoute::Set;
            Coming |= M.A[S].Route == ERoute::Approach;
            Nearest = FMath::Min(Nearest, Gap(M.A[S].P, M.A[D].P));
        }
        COURT_REPORT(TEXT("AI PICK_PRESSURE id=%d live=%.3f h=%d d=%d set=%d coming=%d gap=%.2f wait=%.2f beaten=%d"),
            M.Id, M.Live, M.Owner, D, int(Set), int(Coming), Nearest, M.ScreenWait[M.Team], int(Advantage(M, M.Owner).Beaten));
    }
}
}
