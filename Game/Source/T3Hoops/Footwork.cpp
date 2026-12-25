#include "Match.h"
#include "HeroStyle.h"
#include "CarryAim.h"

namespace
{
    // A diagonal sprint still runs through the hips. A shuffle never gets the
    // forward speed just because the trigger is held.
    constexpr double RunCos = .766044443118978; // 40 degrees
    double Angle(V2 A,V2 B)
    {
        return FMath::RadiansToDegrees(FMath::Acos(A|B));
    }

    // Running and braking share the controller's speed curves. Find the
    // highest reachable speed that leaves enough space for the last plant.
    double Arrival(const FMatch& M,int I,double Distance,double Initial,double Pace,bool Turbo)
    {
        if (Distance<=M.StopDistance(I,Initial)) return M.StopTime(I,Initial);
        double Time=0.;
        if (Initial>Pace)
        {
            Time=M.StopTime(I,Initial,Pace);
            Distance-=M.StopDistance(I,Initial,Pace);
            Initial=Pace;
        }
        auto Room=[&](double Peak)
        {
            return Distance-M.PushDistance(I,Initial,Peak,Turbo)-M.StopDistance(I,Peak);
        };
        const double Coast=Room(Pace);
        if (Coast>=0.)
            return Time+M.PushTime(I,Initial,Pace,Turbo)+Coast/Pace+M.StopTime(I,Pace);

        // Start above the solution. Travel is convex in peak speed, so
        // each Newton step shortens the approach without overshooting.
        double Peak=Pace;
        const double Brake=M.Braking(I);
        for (int N=0; N<5; ++N)
        {
            const double Gap=N ? Room(Peak) : Coast;
            if (Gap>=-.001) break;
            const double Slope=Peak*(1./M.Acceleration(I,Turbo,Peak)+1./Brake);
            Peak=FMath::Max(Initial,Peak+Gap/Slope);
        }
        return Time+M.PushTime(I,Initial,Peak,Turbo)+M.StopTime(I,Peak);
    }
}

double FMatch::TurnRate(int I) const
{
    return T.SharedReference.MovementTurnDegPerS*(I==INDEX_NONE ? 1. : FHeroStyle::Get(Data[I].Id).Turn);
}

bool FMatch::RunReady(const FHooper& P,V2 Move,V2 Velocity) const
{
    // The meter can already be running. The bonus needs a forward push,
    // including after a stop where the feet still carry the previous step.
    return (P.Face|Move.GetSafeNormal())>=RunCos && (P.Face|Velocity)>=0 && (Move|Velocity)>=0;
}

V2 FMatch::FootSpeed(V2 Face,V2 Desired,int Actor) const
{
    const double Speed=Desired.Size();
    const bool Handler=TeamSize==3 && Phase==EPlay::Carry && Actor>=0 && Actor==Owner;
    const double Back=DefenseRules.TurnCapMps, Side=DefenseRules.ShuffleCapMps*(Handler ? 1.25 : 1.);
    if (Speed<=Back) return Desired;
    const double Forward=(Face|Desired)/Speed;
    if (Forward>=RunCos) return Desired;
    const double Cap=Forward<=0 ? FMath::Lerp(Side,Back,Forward*Forward) :
        FMath::Lerp(Side,FMath::Max(Side,Speed),FMath::SmoothStep(0.,RunCos,Forward));
    return Desired.GetClampedToMaxSize(Cap);
}

V2 FMatch::RecoveryLine(int I,V2 To,V2 Guard,bool Turbo) const
{
    const auto& P=A[I];
    const double Distance=To.Size();
    Guard=Guard.GetSafeNormal();
    if (Distance<=T.Decision.ArrivalM) return Guard;
    const V2 Along=To/Distance;
    if (Guard.IsNearlyZero()) return Along;
    const double Arc=Angle(Guard,Along);
    if (Arc<=40.) return Guard;
    const double Rate=FMath::Max(1.,TurnRate(I));
    const double Enter=P.Velocity|Along;
    const double AwayS=ReverseTime(I,-Enter);
    const double AwayM=-.5*Enter*AwayS;
    const double Jog=Speed(I);
    const auto& Plan=Plans[I];
    // Weight time outside the block cone only for a perceived matchup.
    // A lost assignment or a long transition still uses the normal race.
    const bool OnBall=Phase==EPlay::Carry && Plan.Id==Id && Plan.Owner==Owner &&
        Plan.Phase==Phase && P.Mark==Owner && TeamOf(I)!=Team && !HumanControlled(I);
    const double Nearby=OnBall ? 1.-FMath::SmoothStep(double(DefenseRules.EngageM),
        double(DefenseRules.EngageM*2),Distance) : 0.;
    const double Risk=Nearby*Plan.PullUpRisk;
    auto Cost=[&](V2 Look)
    {
        const double TurnS=Angle(P.Face,Look)/Rate;
        const double RecoverS=Angle(Look,Guard)/Rate;
        const bool Burst=Turbo && (Look|Along)>=RunCos && (P.Hot || P.Fuel>T.SprintCost*TurnS);
        const double Pace=FootSpeed(Look,Along*(Burst ? Speed(I,true) : Jog)).Size();
        // A turn can overlap the brake and a shuffle can cover ground
        // before the new stride. A square defender can contest immediately.
        // Turning outside the contest cone costs the time to see the ball
        // again, even if the stop itself is shorter.
        // Pay for a step away only once. The hips can turn during braking.
        // While opening up, use the old facing's pace and ordinary push.
        const double Moving=FMath::Max(0.,TurnS-AwayS);
        const double Pivot=FMath::Min(Pace,FootSpeed(P.Face,Along*Jog).Size());
        const double Start=FMath::Max(0.,Enter);
        double Carry=Start,Gap=Distance+AwayM;
        if (Moving>0.)
        {
            if (Start>Pivot)
                Carry=FMath::Max(Pivot,Start-Braking(I)*Moving);
            else
                Carry=FMath::Min(Pivot,Start+Acceleration(I,false,Start)*Moving);
            Gap=FMath::Max(0.,Gap-.5*(Start+Carry)*Moving);
        }
        const double Time=Arrival(*this,I,Gap,Carry,Pace,Burst);
        const double Blind=FMath::Max(0.,RecoverS-FMath::RadiansToDegrees(FMath::Acos(double(T.Cone)))/Rate);
        // The physical turn already overlaps the run and the final brake.
        // Losing sight costs a contest opportunity in proportion to the
        // perceived shooting threat, even if the defender still arrives.
        const double ReadWindow=T.Decision.PerceptionS+T.ReadTime;
        const double Exposed=Blind>0 ? Risk*FMath::Min(Time,FMath::Max(Blind,ReadWindow)) : 0.;
        return FMath::Max(TurnS,AwayS)+Time+FMath::Max(0.,RecoverS-FMath::Min(StopTime(I,Pace),Time))+Exposed;
    };
    V2 Best=Guard;
    double Fastest=Cost(Best);
    // Demand a real advantage before abandoning a square read. Once
    // running, compare recovery paths without charging for the turn twice.
    if ((P.Face|Guard)>=T.Cone)
        Fastest-=(OnBall ? Nearby+Risk : 1.)/T.Decision.Hz;
    auto Try=[&](V2 Look)
    {
        const double Time=Cost(Look);
        if (Time<Fastest) { Fastest=Time; Best=Look; }
    };
    const double Side=Guard^Along;
    const double Sign=(Risk>0 && FMath::Abs(Side)<.1 ? Guard^P.Face : Side)<0 ? -1. : 1.;
    // Open a hip while keeping the handler in view. Stay a little inside
    // the cone so a tiny lateral correction doesn't cause a blind frame.
    const double See=FMath::RadiansToDegrees(FMath::Acos(double(T.Cone)))-3.;
    if (Risk>0 && Arc>See && Distance>DefenseRules.EnterM) Try(Guard.GetRotated(Sign*See));
    Try(Guard.GetRotated(Sign*Arc*.5));
    Try(Along);
    return Best;
}

V2 FMatch::ReceiveLine(const FHooper& P,V2 Move,V2 Source,float Left) const
{
    // Open to the delivery line. The last few centimetres of a ball
    // crossing the root must never reverse the chest or the receiving hand.
    const V2 In=(Source-P.P).GetSafeNormal();
    const V2 Run=(Move.IsNearlyZero() ? P.Velocity : Move).GetSafeNormal();
    if (Run.IsNearlyZero()) return P.P+In;
    if (In.IsNearlyZero()) return P.P+Run;
    const double Signed=FMath::RadiansToDegrees(FMath::Atan2(Run^In,Run|In));
    const double Open=1.-FMath::SmoothStep(.06,.28,double(Left));
    const double Turn=FMath::Max(0.,FMath::Abs(Signed)-FMath::Lerp(74.,26.,Open));
    return P.P+Run.GetRotated((Signed<0 ? -1. : 1.)*Turn);
}

V2 FMatch::MovementLook(int I,const FCommands& C,V2 Aim,int* NextAimOwner) const
{
    const auto& P=A[I];
    if (P.Sealed || P.Post.Active || P.Hold || P.Throw.Left || P.Lay || P.Extra || P.Landing ||
        C.Shoot || C.Pass || C.Jump || C.Reach || C.Post || C.Pick) return Aim;
    if (Phase==EPlay::Pass && I==PassReceiver && !LayLob)
        return ReceiveLine(P,C.Move,Origin,Duration-Elapsed);
    if (Phase==EPlay::Carry && I==PassReceiver && I!=Owner && A[Owner].Throw.Left>0)
        return ReceiveLine(P,C.Move,A[Owner].P,A[Owner].Throw.Left+T.SharedReference.PassMinFlightS);
    if (Phase==EPlay::Loose) return Aim;
    // The emergency runner is covering an empty basket. Turn and run
    // even during a dunk flight, until a contest or a plant takes over.
    if (Audit.Trio.Id==Id && Audit.Trio.PaintRunner==I && TeamOf(I)!=Team && !HumanControlled(I) &&
        !C.Stance && !C.Palm && !C.Move.IsNearlyZero() && (Phase==EPlay::Dunk || P.Route==ERoute::Recover) &&
        (Rim(Team)-P.P).Size()>PosterReachM+.85)
        return P.P+C.Move;
    if (Phase!=EPlay::Carry && Phase!=EPlay::Pass) return Aim;
    const V2 Move=C.Move.GetSafeNormal();
    const bool Defend=TeamOf(I)!=Team;
    if (Defend)
    {
        const V2 Threat=Phase==EPlay::Carry ? A[Owner].P : Ball;
        if (C.Stance || C.Palm || IsLockedDown(I)) return Threat;
        if (Move.IsNearlyZero()) return Aim;
        if (HumanControlled(I)) return C.Turbo ? P.P+Move : Threat;
        // Compare approaches to the point the AI actually chose. During
        // perception delay use the already known return route.
        const auto& Plan=Plans[I];
        V2 To=Plan.Target-P.P;
        if (Plan.Id!=Id || (To|Move)<=0)
            To=Move*FMath::Max(0.,(Rim(Team)-P.P)|Move);
        if (P.GuardState.RunTarget==Owner && Phase==EPlay::Carry)
            To=LockdownSpot(I)-P.P;
        return P.P+RecoveryLine(I,To,Threat-P.P,C.Turbo);
    }
    if (P.Route==ERoute::PostSeal || C.Stance) return Aim;
    if (I==Owner)
    {
        if (!C.Turbo || C.Palm || Move.IsNearlyZero()) return Aim;
        if (TeamSize==3 && Phase==EPlay::Carry && !HumanControlled(I))
        {
            if (!CarryAim::Directed(TurboAimOwner,I,C.Move.SizeSquared())) return Aim;
            if (NextAimOwner) *NextAimOwner=I;
        }
        return P.P+Move;
    }

    // The runner's chest follows travel through a coasting step. A brief
    // change of throttle should not flip the player back toward the rim.
    const double SpeedMps=P.Velocity.Size();
    const double Shuffle=DefenseRules.ShuffleCapMps;
    const double Stride=FMath::SmoothStep(.65,Shuffle,SpeedMps);
    const double Intent=FMath::SmoothStep(Shuffle*.8,Shuffle+1.,C.Move.Size()*Speed(I));
    const double Running=FMath::Max(Stride,Intent);
    if (Running<=0.) return Aim;
    const V2 Motion=P.Velocity.GetSafeNormal();
    V2 Line=Stride>.01 ? Motion : Move;
    if (!Move.IsNearlyZero() && Stride>.01 && (Motion|Move)>0)
        Line=(Motion+Move*(.3*(Motion|Move))).GetSafeNormal();
    if (Phase==EPlay::Carry)
    {
        const V2 Feed=(A[Owner].P-P.P).GetSafeNormal();
        const double Open=FMath::SmoothStep(-.25,.45,Line|Feed);
        Line=(Line+Feed*(Open*.55)).GetSafeNormal();
    }
    if (Running>=1.) return P.P+Line;
    const V2 Rest=(Aim-P.P).GetSafeNormal();
    if (Rest.IsNearlyZero()) return P.P+Line;
    double Arc=FMath::RadiansToDegrees(FMath::Atan2(Line^Rest,Line|Rest));
    // Keep unwinding the same way through a near-opposite line to the rim.
    if (FMath::Abs(Arc)>150. && (Line^P.Face)*Arc<0. && FMath::Abs(Line^P.Face)>.12)
        Arc+=Arc>0 ? -360. : 360.;
    return P.P+Line.GetRotated(Arc*(1.-Running));
}

bool FMatch::CanSeeShooter(const FHooper& Defender) const
{
    if (Defender.P!=Bound(Defender.P)) return false;
    const V2 To=A[Owner].P-Defender.P;
    return (Defender.Face|To.GetSafeNormal())>=T.Cone;
}
