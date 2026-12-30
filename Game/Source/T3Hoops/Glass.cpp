#include "Match.h"
#include "CourtReport.h"
#include "FrameMods.h"
#include "Scouting.h"

float FMatch::Radius(int I) const
{
    // Hands can extend slightly beyond the normal pickup radius on a
    // missed shot. Deflected passes and fumbles retain the ordinary radius.
    if (Phase==EPlay::Loose && !ReboundAvailable) return T.Rebound;
    return T.Rebound + .16f*FHiddenRatings::Edge(Data[I].Ratings().Rebounding);
}
// Use the same shoulder and arm proportions as LowReach. Reaching across
// the body costs vertical extension. Lift already includes timing and fatigue.
float FMatch::BoardReach(int I,float Lift,float Gap) const
{
    const int Inches=Data[I].CourtInches();
    const float H=(Inches>0 ? Inches : 76)*.0254f;
    const float Arm=.332f*H+.06f; // allowance for contact with the ball surface
    const float Across=FMath::Max(0.f,Gap-.102f*H);
    const float Up=FMath::Sqrt(FMath::Max(0.f,Arm*Arm-Across*Across));
    const float Extended=.81f*H+Up;
    return Lift+FMath::Lerp(1.35f,Extended,FMath::SmoothStep(0.f,.2f,Lift));
}

void FMatch::ClearGlass()
{
    Reserved = Leader = -1;
    for (auto &P : ActiveAthletes())
    {
        P.Seal = P.Lost = P.Leading = 0;
        P.Sealed = P.Deck = false;
        P.Takeoff = P.Rank = -1;
        P.Rival = -1;
        if (P.Route == ERoute::Box || P.Route == ERoute::Crash || P.Route == ERoute::Set ||
            P.Route == ERoute::Approach)
        {
            P.Route = ERoute::Space;
            P.RouteTime = 0;
        }
    }
}
void FMatch::Glass(float Dt)
{
    if (Phase != EPlay::Shot && Phase != EPlay::Dunk)
        return;
    double Dist[MaxPlayers];
    float UnsealedRank[MaxPlayers];
    int Pair[MaxPlayers] = {-1,-1,-1,-1,-1,-1};
    Leader = -1;
    for (int I = 0; I<PlayerCount(); I++)
    {
        auto &P = A[I];
        Dist[I] = V2::Distance(P.P, ReboundSpot);
        if(TeamOf(I)!=Team) P.Route=ERoute::Box;
        else if(Basics && I!=Owner) P.Route=ERoute::Crash;
    }
    for (int N = 0; N < TeamSize; N++)
    {
        int Best = -1, Other = -1;
        double Gap = T.PairRange;
        for (int I = 0; I < TeamSize; I++)
            for (int J = TeamSize; J<PlayerCount(); J++)
            {
                double D = V2::Distance(A[I].P, A[J].P);
                if (Pair[I] < 0 && Pair[J] < 0 && (!A[I].Air || A[I].Takeoff >= 0) &&
                    (!A[J].Air || A[J].Takeoff >= 0) && (D < Gap || (D == Gap && Best < 0)))
                {
                    Best = I;
                    Other = J;
                    Gap = D;
                }
            }
        if (Best >= 0)
        {
            Pair[Best] = Other;
            Pair[Other] = Best;
        }
    }
    for (int I = 0; I<PlayerCount(); I++)
    {
        auto &P = A[I];
        int J = Pair[I];
        bool Eligible = !OffCourt(I) && Dist[I] <= Radius(I) && V2::Distance(P.P, Rim(Team)) <= T.RoofZone;
        if (!Eligible || !P.Air)
            P.Takeoff = -1;
        bool Inside = J >= 0 && Dist[I] < Dist[J] &&
                      (((P.P - A[J].P).GetSafeNormal() | (ReboundSpot - A[J].P).GetSafeNormal()) >= .7);
        if (!Eligible || !P.Free() || !P.Brace || I == Owner && Phase == EPlay::Dunk)
        {
            P.Sealed = false;
            P.Seal = 0;
        }
        else
        {
            if (J != P.Rival && J >= 0)
            {
                P.Seal = 0;
                P.Rival = J;
                P.Sealed = false;
            }
            if (Inside && (P.Velocity.GetSafeNormal() | (P.P - ReboundSpot).GetSafeNormal()) < .75)
            {
                P.Lost = 0;
                P.Seal += Dt;
                P.Sealed = P.Seal >= (Data[I].ReplacesMove == "Seal:Anchor" ? .08f : T.SealTime);
            }
            else if ((P.Lost += Dt) >= .1f)
            {
                P.Sealed = false;
                P.Seal = 0;
            }

        }
        const double Base = Eligible && P.Free() && !(I == Owner && Phase == EPlay::Dunk)
                                ? .7 * Data[I].Power + .3 * Data[I].Ratings().Rebounding +
                                  50 * (T.Rebound - Dist[I]) : P.Takeoff;
        UnsealedRank[I] = float(Base);
        P.Rank = UnsealedRank[I];
        if (P.Sealed)
        {
            float Bonus = T.SealBonus;
            if (Data[I].ReplacesMove == "Seal:Anchor")
                Bonus = 30;
            else if (Passives && Data[I].SkillKit() == "Skill_Roofline" && P.Stationary >= .4f)
                Bonus *= 1.6f;
            else if (P.Rival >= 0 && !A[P.Rival].ForwardRig)
                Bonus += FrameMods(P.ForwardRig).SealBonus;
            P.Rank = float(Base + Bonus);
        }
    }
    for (int I = 0; I<PlayerCount(); I++)
    {
        auto &P = A[I];
        int J = Pair[I];
        P.Leading = J >= 0 && A[J].Sealed && P.Rank >= A[J].Rank + 10 ? P.Leading + Dt : 0;
        if (P.Leading >= .1499f)
        {
            A[J].Sealed = false;
            A[J].Seal = 0;
            A[J].Rank = UnsealedRank[J];
            Audit.TrioMotion.SealBroken(*this, J, I);
        }
    }
    auto Better = [&](int I, int J) {
        return J < 0 || A[I].Rank > A[J].Rank || (A[I].Rank == A[J].Rank && Dist[I] < Dist[J]);
    };
    for (int I = 0; I<PlayerCount(); I++)
        if (A[I].Rank >= 0 && Better(I, Leader))
            Leader = I;
    if (Leader < 0)
        return;
    auto Hands=[&](int I) { return BoardReach(I,A[I].Air ? AirHeight(A[I]) : 0.f,float(Dist[I])); };
    const float Limit = Hands(Leader) + T.HeightEdge;
    for (int I = 0; I<PlayerCount(); I++)
        if (A[I].Rank >= 0 && Hands(I) >= Limit &&
            (Hands(I) > Hands(Leader) || (Hands(I) == Hands(Leader) && Better(I, Leader))))
            Leader = I;
}
void FMatch::Secure(int I)
{
    auto &P = A[I];
    const V2 Hoop = Rim(Team);
    bool Auto = !SeatRules[I].ForceFade && !SeatRules[I].ShotMode && TeamOf(I) == Team && RimHit && !Put && LivePlay();
    bool Under = V2::Distance(P.P, Hoop) <= T.Under;
    // Catching on the way down can carry the rebounder inside before
    // the next legal action. Use only the existing airborne stride.
    if (Auto && !Under && !Basics && !HumanControlled(I) &&
        P.Air && P.BoardCarry && Phase == EPlay::Loose && ReboundAvailable)
    {
        const float Remaining = FMath::Max(0.f, AirTime(P) - FMath::Max(P.Air, Windup(P)));
        const V2 Landing = P.P + P.Stride.GetClampedToMaxSize(AirSpeed(P)) * Remaining;
        Under = V2::Distance(Landing, Hoop) <= T.Under;
    }
    Auto &= Under;
    if (Harness && RimHit)
    {
        // Gain clears the rebound ranks. Keep one row per board, including loose recoveries.
        int EligibleMask=0, ForwardMask=0, SealedMask=0;
        for (int J:Players())
        {
            if (A[J].Rank>=0) EligibleMask |= 1<<J;
            if (A[J].ForwardRig) ForwardMask |= 1<<J;
            if (A[J].Sealed) SealedMask |= 1<<J;
        }
        COURT_REPORT(TEXT("FRAME BOARD id=%d live=%.3f actor=%d forward=%d eligibleMask=%d forwardMask=%d sealedMask=%d rival=%d"),
            Id,Live,I,int(P.ForwardRig),EligibleMask,ForwardMask,SealedMask,P.Rival);
    }
    // Keep a jumper's current lift and land through Act like any other catch.
    if (!P.Air) P.NormalJump=false;
    if(TeamOf(I)==Team) BoardAt=Live;
    Gain(I);
    if(Passives && Data[I].SkillKit()=="Skill_Clear_Deck" && !P.Passive)
    {P.Passive=true; for (int J:Teammates(I)) if (!A[J].TurboExhausted()) A[J].Fuel=FMath::Min(TurboCapacity(J),A[J].Fuel+15);}
    P.Pose = "Rebound_Catch";
    P.PoseTime = .5f;
    Event(TEXT("REBOUND"), I);
    // Gain transfers control to the rebounder. A user should keep the
    // possession unless there is a clean dunk both now and after landing.
    if (Auto && HumanControlled(I))
    {
        P.PutbackDunk=MayDunk(I) && Open(I) && InsideSeatPlant(I,P.P);
        return;
    }
    if (Auto)
    {
        // On a loose pickup there was no rebound jump or landing lock.
        // Pay for the plant before the automatic second effort. If the
        // stop takes us out of putback range, keep the live possession.
        if (!Basics && !HumanControlled(I) && !P.Air && P.Velocity.Size()>T.PlantSpeed)
        {
            const double SpeedMps=P.Velocity.Size();
            const V2 Plant=P.P+P.Velocity.GetSafeNormal()*StopDistance(I,SpeedMps);
            if (V2::Distance(Plant,Rim(Team))>T.LayTravel) return;
            P.BoardCarry=true;
            P.Lock=FMath::Max(P.Lock,float(StopTime(I,SpeedMps)));
        }
        if (!Basics && PlayerCount()==6) P.ReadBoard=true;
        else StartPutback(I);
    }
}

void FMatch::StartPutback(int I)
{
    auto& P=A[I];
    ++Audit.Automatic;
    Put=true;
    P.Finish=EFinish::Putback;
    FinishHistory.Record("Putback");
    P.Lay=UE_SMALL_NUMBER;
    P.Committed=true;
    P.PressD=V2::Distance(P.P,Rim(Team));
    P.Lean=(Rim(Team)-P.P).GetSafeNormal();
    P.TravelM=FMath::Max(0.f,P.PressD-.6f);
    Event(TEXT("PUTBACK"), I);
}

// One tactical read from the normal delayed view. A declined putback
// returns to ordinary offense, including the usual shot-clock decisions.
bool FMatch::SecondEffort(int I,const FMatch& View,FCommands& C)
{
    using namespace HoopsAI;
    auto& P=A[I];
    if (!P.ReadBoard || Phase!=EPlay::Carry || Owner!=I || HumanControlled(I)) return false;
    if (!P.Free() || !View.A[I].Free()) return true;
    P.ReadBoard=false;
    if (P.Stun || P.Broken || View.Owner!=I || View.Phase!=EPlay::Carry ||
        V2::Distance(P.P,Rim(Team))>T.Under || SeatRules[I].ForceFade || SeatRules[I].ShotMode)
        return false;
    const auto& D=View.Data[I];
    const bool NeedThree=LastTrip(View) && Score[1-Team]-Score[Team]==T.Outside;
    if (!NeedThree && View.Open(I))
    {
        C.BoardAction=View.MayDunk(I) && View.InsideSeatPlant(I,P.P) ? EBoardAction::Dunk : EBoardAction::Lay;
        return true;
    }
    int Crowd=0;
    float Wall=0;
    for (int J:View.Opponents(I))
    {
        const auto& Q=View.A[J];
        if (Q.Down || Q.Stun || Q.Broken || Q.LaidOutByScreen() ||
            V2::Distance(Q.P,View.A[I].P)>T.HandRange) continue;
        ++Crowd;
        if (View.Facing(Q,View.A[I].P) && (Q.Air || CanChallenge(View,J)))
            Wall=FMath::Max(Wall,float(View.Data[J].Block));
    }
    const bool Strong=D.Finish>=75 && .7f*D.Finish+.3f*D.Power>=Wall-5;
    const bool Force=Deadline(View)<=T.Shot.DesperationBelowS;
    if (NeedThree || !Strong || Crowd>=2)
    {
        const FPlanRead Read(View,I);
        FDelivery Best;
        for (int J:View.Teammates(I))
        {
            const auto Feed=Read.DeliveryTo(J);
            if (Feed.Receiver!=J || !Feed.ExchangeLane || Feed.Unsafe || Feed.Risk>T.Pass.MaxRisk ||
                Feed.Flight+T.Decision.ReleaseMarginS>=Deadline(View)) continue;
            const bool Three=Feed.KickEV>0 || Feed.OpenPoints==T.Outside;
            if (!Three && (NeedThree || Force || !Feed.Open || Feed.Value<=0)) continue;
            if (Best.Receiver<0 || Three>(Best.KickEV>0 || Best.OpenPoints==T.Outside) ||
                (Three==(Best.KickEV>0 || Best.OpenPoints==T.Outside) && Feed.Value>Best.Value))
                Best=Feed;
        }
        if (Best.Receiver>=0)
        {
            C.Pass=true;
            C.PassTarget=Best.Receiver;
            C.Move=(Best.End-P.P).GetSafeNormal();
            return true;
        }
    }
    if (NeedThree) return false;
    if (Force || !Crowd || (Strong && Crowd==1))
        C.BoardAction=EBoardAction::Lay;
    else
    {
        const int Mark=PumpMark(View);
        if (Mark<0 || !CanChallenge(View,Mark) || Tired(View,Mark) ||
            Deadline(View)<=T.FakeTime+T.Shot.DesperationBelowS) return false;
        C.BoardAction=EBoardAction::Fake;
    }
    return true;
}
