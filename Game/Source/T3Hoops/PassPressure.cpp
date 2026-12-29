#include "PassPressure.h"
#include "Match.h"
#include "LooseRace.h"

FMatch::FPassHand FMatch::ReadPassHand(const FHooper& P) const
{
    if (P.P!=Bound(P.P)) return {};
    const bool Jump=BlockActive(P);
    const bool Swipe=P.Swipe>=SwipeStart && P.Swipe<=.2501f;
    // A poke or a winding swipe can still touch the lane with normal reach.
    const bool Available=(P.Reach || P.Swipe) && !P.Down && !P.Lock && !P.Stun && !P.Air;
    return {P.Free() || Jump || Available, Jump, Swipe,
        Swipe || Jump || P.Palm>0 || (P.Reach>0 && P.Reach<=T.Poke*.5f)};
}

bool FMatch::AdvanceSwipe(FHooper& P,float Dt) const
{
    if (!P.Swipe) return false;
    P.Swipe+=Dt;
    if (P.Swipe<=.251f) return false;
    P.Swipe=0;
    P.Lock=P.Whiff=T.Miss;
    return true;
}

bool FMatch::OverheadLane(int I,V2 Target) const
{
    if (Phase!=EPlay::Carry || !IsPlayer(I) || I!=Owner || A[I].Air ||
        A[I].Hold || A[I].Lay || A[I].Post.Active || A[I].JumpPassAge>=0 ||
        Clock<=FPassRelease::StandingWindup || (Time<=FPassRelease::StandingWindup)) return false;
    const V2 Lane=Target-A[I].P;
    if (Lane.Size()<3.) return false;
    const V2 Dir=Lane.GetSafeNormal();
    for (int J:Opponents(I))
    {
        const auto& D=A[J];
        if (D.Down || D.Air || D.Stun || D.Broken || D.LaidOutByScreen() ||
            !FPassRelease::Mismatch(Data[I].CourtInches(),Data[J].CourtInches())) continue;
        const V2 Offset=D.P-A[I].P;
        // A guard running across the lane may already be clear by release.
        // Require a defender showing hands or set in a defensive stance.
        if (D.Palm<=0 && D.Stance<.12f) continue;
        const V2 AtRelease=Offset+D.Velocity*FPassRelease::StandingWindup;
        if ((Offset|Dir)>.15 && Offset.Size()<=1.6 && FMath::Abs(Offset^Dir)<=.55 &&
            (AtRelease|Dir)>0 && FMath::Abs(AtRelease^Dir)<=.60 && Facing(D,A[I].P)) return true;
    }
    return false;
}

FPassRelease FMatch::ReadRelease(int I,V2 Target,bool Overhead,bool High) const
{
    FPassRelease R;
    const auto& P=A[I];
    R.Hand=P.P;
    R.Standing=Overhead;
    if (Overhead) R.Lift=FPassRelease::OverheadLift;
    if (!Overhead) R.Lift=.22f; // Uncrowded two-hand release above the chest.
    const V2 Dir=(Target-P.P).GetSafeNormal(), Side(-Dir.Y,Dir.X);
    float Tight=0;
    int Count=0;
    float Outlet=0;
    double Crowd=0;
    for (int J:RivalOrder(I))
    {
        const auto& D=A[J];
        if (D.Down || D.Broken || D.Stun) continue;
        const V2 Delta=D.P-P.P;
        const double GapM=Delta.Size();
        const bool Holding=I==Owner && IsLockedDown(J);
        if (GapM>2.15 && !Holding) continue;
        R.CloseMask|=1<<J;
        Crowd+=(Delta|Side)/FMath::Max(.1,GapM);
        if (!Holding && (GapM>T.Pass.PressureM || !Facing(D,P.P))) continue;
        if (Holding)
        {
            R.LockMask|=1<<J;
            Outlet=FMath::Clamp(1.f-float(Delta.GetSafeNormal()|Dir),0.f,1.f);
        }
        ++Count;
        Tight=FMath::Max(Tight,float(FMath::Clamp(1.-GapM/T.Pass.PressureM,0.,1.)));
    }
    if (!R.CloseMask) return R;
    const double Sign=FMath::Abs(Crowd)<.05 ? (P.StrongLeft ? -1. : 1.) : (Crowd>0 ? -1. : 1.);
    R.Hand=Bound(P.P+Side*(Sign*.38));
    R.Lift=0;
    if (Count>1 || V2::Distance(R.Hand,P.P)<.25)
    {
        R.Hand=P.P;
        R.Lift=.52f;
    }
    if (Overhead) { R.Hand=P.P; R.Lift=FPassRelease::OverheadLift; }
    // An outlet away from a lone guard reduces only the extra lockdown
    // pressure. Keep the base proximity cost and the full trap penalty.
    const float LockCost=R.LockMask ? .055f*(Count==1 ? 1.f-.9f*Outlet : 1.f) : 0.f;
    if (Count) R.ErrorChance=(.035f+.14f*Tight+LockCost+(Count>1 ? .11f : 0.f)) *
        Data[I].Ratings().PassErrorScale();
    // A rushed airborne outlet has no planted base. Price this same
    // placement risk when reading the lane and when releasing the ball.
    if (High && Count>=2)
    {
        const float Weak=FMath::Clamp((90.f-Data[I].Ratings().Accuracy)/50.f,0.f,1.f);
        R.ErrorChance+=(1.f-R.ErrorChance)*(.035f+.16f*Weak)*(.65f+Tight);
    }
    return R;
}

void FMatch::SpillPass(int Touch,V2 Normal,bool Tip)
{
    const V2 Incoming=(Goal-Origin).GetSafeNormal();
    const double BallSpeed=V2::Distance(Goal,Origin)/Duration;
    // Glancing hand normal, reflected velocity and an inelastic collision.
    // Retain the sign of the actual side of contact even on a straight throw.
    const V2 Across(-Incoming.Y,Incoming.X);
    const double Side=(Normal|Across)<0 ? -1. : 1.;
    const V2 Palm=(Normal-Incoming+Across*Side).GetSafeNormal();
    const V2 Rebound=Incoming-2.*(Incoming|Palm)*Palm;
    // A bobble loses most of the pass speed in the receiver's hands.
    // A defender's glancing tip still carries its original rebound energy.
    const double BobbleSpeed=FMath::Min(1.5,BallSpeed*.10);
    V2 Out=Tip ? Rebound*(BallSpeed*.42) : Incoming*BobbleSpeed;
    if (Tip && IsPlayer(Touch) && Touch!=Owner)
    {
        // Keep clean glances. When the reflection would go straight back
        // into either body, let the ball glance off the side of the hand.
        // Neither teammates nor the boundary influence the direction.
        const V2 Pair=(A[Touch].P-A[Owner].P).GetSafeNormal();
        const V2 Tangent(-Pair.Y,Pair.X);
        auto Clearance=[&](V2 Dir) {
            const V2 At=Ball+Dir*1.35;
            return FMath::Min(V2::Distance(At,A[Owner].P),V2::Distance(At,A[Touch].P));
        };
        if (!Pair.IsNearlyZero() && Clearance(Rebound)<1.12)
        {
            const V2 L=(Tangent+Rebound*.35).GetSafeNormal();
            const V2 R=(Tangent*(-1.)+Rebound*.35).GetSafeNormal();
            const V2 Exit=Clearance(L)+.25*(L|Rebound)>Clearance(R)+.25*(R|Rebound)?L:R;
            Out=Exit*Out.Size();
        }
    }
    Loose(Touch,false);
    if (Phase!=EPlay::Loose) return;
    Spill.Passer=Owner;
    Spill.Velocity=FVector(Out,Tip ? -1.4 : -.7);
    LooseRace::Launch(*this,Spill.Velocity);
}

bool FPassSpill::Step(FVector2D& Position,float& Height,float Gravity,float Dt,double Baseline)
{
    constexpr double Radius=.12;
    // Split at ground contact so a long tick cannot tunnel through the floor.
    double Left=Dt;
    if (!(Gravity>0)) Gravity=9.81f;
    while (Left>UE_SMALL_NUMBER)
    {
        const double H=FMath::Max(0.,Height-Radius);
        if (H<1.e-5 && FMath::Abs(Velocity.Z)<.45)
        {
            if (Baseline>0 && FMath::Abs(Position.X)>Baseline) return true;
            Velocity.Z=0;
            Height=float(Radius);
            const double Speed=Velocity.Size2D();
            const double Time=FMath::Min(Left,Speed/RollDecel);
            const V2 Dir=V2(Velocity).GetSafeNormal();
            const double Distance=(Speed-.5*RollDecel*Time)*Time;
            Position+=Dir*Distance;
            RollRadians+=float(Distance/Radius); // No slip once the final bounce settles.
            Velocity=FVector(Dir*FMath::Max(0.,Speed-RollDecel*Time),0);
            return Baseline>0 && FMath::Abs(Position.X)>Baseline;
        }
        const double Hit=(Velocity.Z+FMath::Sqrt(Velocity.Z*Velocity.Z+2*Gravity*H))/Gravity;
        const double StepS=FMath::Min(Left,Hit);
        Position+=V2(Velocity)*StepS;
        Height=float(Radius+H+(Velocity.Z-.5*Gravity*StepS)*StepS);
        Velocity.Z-=Gravity*StepS;
        Left-=StepS;
        if (Hit>StepS) break;
        Height=float(Radius);
        Velocity.Z=-Velocity.Z*Restitution;
        Velocity.X*=Retention;
        Velocity.Y*=Retention;
        Bounced=true;
        if (Baseline>0 && FMath::Abs(Position.X)>Baseline) return true;
    }
    return false;
}
