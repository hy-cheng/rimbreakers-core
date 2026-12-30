#include "AIHelpDefense.h"
#include "AIAdvantage.h"
#include "AIScreens.h"
#include "Scouting.h"
#include "CourtReport.h"

namespace HoopsAI
{
namespace
{
// Observation already spent part of the reaction window. Guard is the
// defensive read rating. A 20 Hz decision can add up to one more tick.
bool ReadyToHelp(const FMatch &M, const FHelpRead &Old, FHelpRead &Read)
{
    const int J = Read.Helper;
    const bool Same = Old.Id == Read.Id && Old.Handler == Read.Handler;
    if (Same && Old.Helper == J) return true; // A show can continue through contact.
    const float IQ = FMath::Clamp((M.Data[J].Steal - 50) / 50.f, 0.f, 1.f);
    const float Reaction = FMath::Lerp(.30f, .20f, IQ);
    const float At = Same && Old.Pending == J ? Old.LeaveAt : M.Live - M.Audit.SampleAge + Reaction;
    if (M.Live + UE_KINDA_SMALL_NUMBER >= At) return true;
    Read.Pending = J;
    Read.Helper = -1;
    Read.LeaveAt = At;
    // Do not let the matchup optimizer carry out the switch while we wait.
    Read.HoldUntil = At + 1 / M.T.Decision.Hz;
    return false;
}

// A help exchange already leaves the point on the helper's old mark.
// Cross the other two defenders only if they can cover both outlets sooner.
bool RotateThird(const FMatch &M, int Point, int Third, int Vacated)
{
    const auto &Q = M.A[Third];
    if (!M.IsPlayer(Q.Mark) || !Q.Free() || Q.Stun || Q.Broken || Q.Landing || Q.Bowl.StumbleSpan) return false;
    const int Wing = Q.Mark;
    // A beaten point cannot tag a diving roller. The live show has
    // already committed the pick defender, leaving one free teammate.
    const auto Hit = ReadScreen(M, Vacated);
    const auto &P = M.A[Point];
    if (((Hit.Won && Hit.Guard == Point) || !P.Free() || P.Stun || P.Broken || P.Bowl.StumbleSpan) &&
        (M.A[Vacated].Velocity | Unit(M.Rim(M.Team) - M.A[Vacated].P)) > M.T.DriveSpeed)
        return true;
    const V2 Rim = M.Rim(M.Team);
    auto Close = [&](int D, int Target)
    {
        const V2 At = M.A[Target].P;
        return ETA(M, D, At + (Rim - At).GetClampedToMaxSize(M.T.Defense.MinCushionM));
    };
    const float Stay = Close(Point, Vacated) + Close(Third, Wing);
    const float Trade = Close(Third, Vacated) + Close(Point, Wing);
    return Trade + M.T.Decision.SwitchGain < Stay;
}

// Preserve the assignment permutation, including the offensive reverse links.
void Cover(FMatch &M, int GuardSlot, int Mark)
{
    const int Other = M.A[Mark].Mark;
    const int Previous = M.A[GuardSlot].Mark;
    if (Other == GuardSlot || !M.IsPlayer(Other) || !M.IsPlayer(Previous)) return;
    M.A[Other].Mark = Previous;
    M.A[Previous].Mark = Other;
    M.A[GuardSlot].Mark = Mark;
    M.A[Mark].Mark = GuardSlot;
}

V2 Shoulder(const FMatch &M, int I, bool Up)
{
    const auto &H = M.A[M.Owner];
    const V2 Rim = M.Rim(M.Team), In = Unit(Rim - H.P), Side = Across(In);
    const double Sign = ((M.A[I].P - H.P) | Side) < 0 ? -1. : 1.;
    const auto &B = M.T.Defense;
    const double Range = Gap(H.P, Rim);
    // A show gets level with the release shoulder. The lateral gap
    // leaves the drive path clear even when the handler changes speed.
    const double Depth = Up ? DriverDrop(M,I,Range)*B.CloseoutDistanceM :
        FMath::Max(0., Range - B.HelpDepthM);
    return M.Bound(H.P + In * Depth + Side * (Sign * (M.T.Gap + M.T.Decision.ArrivalM)));
}

int PickNear(const FMatch &M, int D, double Radius)
{
    int Best = -1;
    double Nearest = Radius;
    for (int S : M.Teammates(M.Owner))
    {
        const auto &P = M.A[S];
        const auto &Guard = M.A[D];
        const V2 Offset = P.P - Guard.P;
        double Range = Offset.Size();
        const bool Planted = ScreenUse::PlantedPose(M, S);
        // The AI's visible set animation can start the help read while
        // the feet settle. The actual switch still requires a plant.
        if (!Planted && !(!M.HumanControlled(S) && P.Route == ERoute::Set))
        {
            if (!P.Free() || M.HumanControlled(S)) continue;
            // Anticipate an AI setter in motion from the delayed floor.
            // A human only declares a pick by visibly holding stance.
            const V2 Relative = P.Velocity - Guard.Velocity;
            if ((Offset | P.Velocity) >= 0 || (Offset | Relative) >= 0 ||
                Gap(Guard.P, M.A[M.Owner].P) > M.T.Defense.CloseoutDistanceM)
                continue;
            const int J = P.Mark;
            if (!M.ScreenVisible(S, D) && !(M.IsPlayer(J) && !M.HumanControlled(J) &&
                M.A[J].Free() && M.ScreenVisible(S, J))) continue;
            const double Window = M.T.Partner.SetFeetS + M.T.Decision.PerceptionS;
            const V2 End = Offset + Relative * Window;
            if (LineGap({}, Offset, End) > M.BowlRules.ScreenClearM) continue;
            Range = FMath::Max(double(M.T.Gap), End.Size());
        }
        if (Range > Radius) continue;
        if (Best >= 0)
        {
            const bool Current = ScreenUse::PlantedPose(M, Best);
            if (Planted != Current ? Current : Range > Nearest) continue;
        }
        Nearest = Range;
        Best = S;
    }
    return Best;
}
}

void HelpRead(FMatch &G, FMatch &M)
{
    const auto Old = G.Audit.Help;
    auto &Read = M.Audit.Help;
    const int H = M.Owner;
    const bool Same = Old.Id == M.Id && Old.Handler == H;
    if (M.Phase != EPlay::Carry || !M.IsPlayer(H) || M.TeamOf(M.A[H].Mark) != 1 - M.Team)
    {
        Read = {};
        // Release the double on the visible kick. Matchup costs can change
        // in flight, but the guard already rotating to the shooter has the
        // closeout until the catch unless unavailable or human-controlled.
        const int To = M.PassReceiver;
        if (M.Phase == EPlay::Pass && Same && M.IsTeammate(H, To) &&
            (Old.Vacated == To || Old.Closeout >= 0))
        {
            const int J = Old.Closeout >= 0 ? Old.Closeout : Old.Third >= 0 ? Old.Third : Old.Point;
            const int Mark = M.A[To].Mark;
            if (M.IsPlayer(J) && M.IsPlayer(Mark) && !M.HumanControlled(J) && !M.HumanControlled(Mark) &&
                M.A[J].Free() && !M.A[J].Broken && !M.A[J].Stun)
            {
                Cover(M, J, To);
                Read.Id = M.Id;
                Read.Handler = H;
                Read.Closeout = J;
            }
        }
        G.Audit.Help = Read;
        return;
    }

    const auto &Ratings = M.Data[H];
    const auto &B = M.T.Defense;
    const double PaintM = B.HelpInM + UE_KINDA_SMALL_NUMBER;
    const V2 Rim = M.Rim(M.Team);
    const double Range = Gap(M.A[H].P, Rim);
    // A cost-based reassignment must not evade a blind pick or erase a lost hip.
    const bool Closing = Same && Old.Helper >= 0 && Old.Screen < 0 && Old.Vacated < 0 && M.Live < Old.Until;
    const bool Switched = Same && Old.Switched && M.Live < Old.HoldUntil;
    if (Same && !Switched && Old.Vacated < 0 && M.IsPlayer(Old.Point) &&
        !M.HumanControlled(Old.Point) && !M.HumanControlled(M.A[H].Mark) &&
        (Closing || PickNear(M, Old.Point, B.SwitchM) >= 0 || !M.A[Old.Point].Free()))
        Cover(M, Old.Point, H);
    // Tell the shared read which guard lost the hip while marks are traded.
    Read = Old;
    const auto Edge = Advantage(M, H);
    Read = {};
    Read.Id = M.Id;
    Read.Handler = H;
    Read.Point = M.A[H].Mark;
    Read.Switched = Same && Old.Switched;
    Read.HoldUntil = Same ? Old.HoldUntil : 0;
    Read.HelpedDrive = Same && Old.HelpedDrive && Range < PaintM + B.RecoveredM;
    Read.Up = Ratings.BestJumper() > FMath::Max(Ratings.InsideShot(), Ratings.Power);
    const bool Held = M.IsContained(H) || M.IsLockedDown(Read.Point);
    const bool Paint = Range <= PaintM && Gap(M.A[Read.Point].P, Rim) > Range + M.T.Decision.ArrivalM;
    const bool Beaten = !Held && (Edge.Beaten || Paint);
    const bool Keep = Same && Old.Screen < 0 && Old.Vacated >= 0 && Old.Helper >= 0 && M.Live < Old.Until && !Held &&
        (Edge.Beaten || Range < PaintM + B.RecoveredM || Old.Up) &&
        !M.HumanControlled(Old.Helper) && M.A[Old.Helper].Free();

    if (Keep)
    {
        Read = Old;
        Cover(M, Read.Helper, H);
        Cover(M, Read.Third >= 0 ? Read.Third : Read.Point, Read.Vacated);
    }
    // Changing the point defender during a penetration does not start a new drive.
    else if (Beaten && !Read.HelpedDrive)
    {
        if (Edge.Beaten && M.IsPlayer(Edge.Defender))
        {
            Read.Point = Edge.Defender;
            Cover(M, Read.Point, H);
        }
        // Keep the showing defender on the ball when this screen wins.
        const auto Hit = Same && Old.Screen >= 0 ? ReadScreen(M, Old.Screen) : FScreenRead{};
        const bool Clipped = Hit.Won && Hit.Guard == Read.Point;
        float Best = UE_BIG_NUMBER;
        for (int J : M.Teammates(Read.Point))
        {
            if (!M.IsPlayer(M.A[J].Mark) || M.HumanControlled(J) || !M.A[J].Free() || M.A[J].Stun || M.A[J].Broken) continue;
            const float Cost = ETA(M, J, Shoulder(M, J, Read.Up)) +
                M.T.Decision.SwitchGain * M.Data[M.A[J].Mark].ArcShot() / M.T.Decision.RatingScale;
            if (((Closing || Clipped) && J == Old.Helper) ||
                (Same && Old.Pending == J && Old.Point == Read.Point))
            {
                Read.Helper = J;
                break;
            }
            if (Cost < Best)
            {
                Best = Cost;
                Read.Helper = J;
            }
        }
        if (Read.Helper >= 0 && ReadyToHelp(M, Old, Read))
        {
            if (G.Harness && (!Same || Old.Helper != Read.Helper || Old.Point != Read.Point || Old.Screen >= 0))
                COURT_REPORT(TEXT("AI HELP id=%d live=%.3f handler=%d guard=%d helper=%d up=%d"),
                    M.Id, M.Live, H, Read.Point, Read.Helper, int(Read.Up));
            Read.Until = M.Live + B.HelpCooldownS;
            // A distant guard is still closing,
            // so the point keeps pursuing and the weak side stays matched.
            // Once the drive is in the paint there is no time to defer the trade.
            if (Range > PaintM && Gap(M.A[Read.Helper].P, M.A[H].P) > B.CloseoutDistanceM)
            {
                G.Audit.Help = Read;
                return;
            }
            Read.Vacated = M.A[Read.Helper].Mark;
            Cover(M, Read.Helper, H);
            for (int J : M.Teammates(Read.Point))
                if (J != Read.Helper && !M.HumanControlled(J) && RotateThird(M, Read.Point, J, Read.Vacated))
                {
                    Read.Third = J;
                    Cover(M, J, Read.Vacated);
                }
            Read.HelpedDrive = true;
            Read.HoldUntil = Read.Until;
            if (G.Harness)
                COURT_REPORT(TEXT("TRIO HELP id=%d live=%.3f helper=%d recover=%d shooter=%d"),
                    M.Id, M.Live, Read.Helper, Read.Third >= 0 ? Read.Third : Read.Point, Read.Vacated);
        }
    }
    else if (!Beaten && !Switched)
    {
        const int S = PickNear(M, Read.Point, B.SwitchM);
        if (S >= 0)
        {
            const int Pick = M.A[S].Mark;
            Read.Screen = S;
            Read.Called = M.CanCallScreen(S, Read.Point) && !M.HumanControlled(Pick);
            Read.Aware = M.ScreenAware(S, Read.Point);
            if (M.IsPlayer(Pick) && !M.HumanControlled(Pick) && M.A[Pick].Free() && !M.A[Pick].Stun && M.ScreenVisible(S, Pick))
            {
                Read.Helper = Pick;
                if (!ReadyToHelp(M, Old, Read))
                {
                    G.Audit.Help = Read;
                    return;
                }
                Read.Until = M.Live + 1 / M.T.Decision.Hz;
                if (ScreenUse::PlantedPose(M, S) && Read.Aware && !Read.Switched && !M.HumanControlled(Read.Point) &&
                    Gap(M.A[Pick].P, M.A[H].P) <= B.CloseoutDistanceM)
                {
                    Cover(M, Pick, H);
                    Read.Switched = true;
                    Read.HoldUntil = M.Live + B.HelpMaxS;
                    if (G.Harness)
                        COURT_REPORT(TEXT("TRIO SWITCH id=%d live=%.3f onBall=%d rollerGuard=%d"),
                            M.Id, M.Live, Pick, Read.Point);
                }
            }
        }
    }
    G.Audit.Help = Read;
}

bool GuardHelp(FMatch &G, const FMatch &M, int I)
{
    const auto &Read = M.Audit.Help;
    if (M.Phase != EPlay::Carry || Read.Handler != M.Owner || Read.Id != M.Id) return false;
    auto &P = G.A[I];
    auto &N = G.Plans[I];
    if (Read.Helper == I)
    {
        if (P.Bowl.StumbleSpan > 0) return false;
        P.Route = ERoute::Help;
        N.Target = Shoulder(M, I, Read.Up);
        N.Urgent = N.Palm = true;
        return true;
    }
    if (Read.Third == I || (Read.Point == I && Read.Vacated >= 0))
    {
        P.Route = ERoute::Recover;
        // The delayed court has already advanced the receiver. Keep the
        // inside shoulder for the rebound until the kick is visible.
        const V2 At = M.A[P.Mark].P;
        N.Target = At + (M.Rim(M.Team) - At).GetClampedToMaxSize(M.T.Defense.MinCushionM);
        N.Urgent = N.Palm = true;
        return true;
    }
    if (Read.CanNavigate(I, P.Mark))
    {
        const V2 Pick = M.A[Read.Screen].P;
        const V2 In = Unit(M.Rim(M.Team) - Pick);
        P.Route = ERoute::Closeout;
        N.Target = M.Bound(Pick + In * ((Read.Up ? -1. : 1.) * (M.T.Gap + M.T.Decision.ArrivalM)));
        N.Urgent = true;
        N.Palm = Read.Up;
        return true;
    }
    return false;
}
}
