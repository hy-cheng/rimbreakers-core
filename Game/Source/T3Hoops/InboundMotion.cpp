#include "TrioPlay.h"
#include "PassBoundary.h"
#include "LatePress.h"
#include "AICourt.h"

// A carrier exit uses the baseline return. Pass and loose-ball exits use
// the sideline. Both need assignments before anyone starts the reset run.
void FMatch::SetBoundaryDefense()
{
    if (TeamSize!=3 || !Resetting) return;
    BoundaryReset=true;
    Matchups(PassReceiver);
    for (int I:TeamPlayers(1-Team))
    {
        auto& P=A[I];
        P.Route=P.Mark==PassReceiver ? ERoute::Face : ERoute::Deny;
        const V2 Spot=Formation[P.Mark];
        Formation[I]=HoopsAI::CourtTarget(*this,Spot+(Rim(Team)-Spot).GetSafeNormal()*DefenseRules.LockSpotM);
    }
}

void FMatch::InboundMotion(float Dt)
{
    // The scored ball is still at the rim. Resolve the floor collision at its time of impact.
    constexpr float Gravity = 9.81f, Radius = .135f;
    const float Pickup = PickupS;
    const bool Retreat = ScoredReset && Id > 1 && !Basics;
    if (!ResetAge && !FLatePress::SetInbound(*this) && Retreat) HoopsAI::InboundRetreat(*this);
    if (!ResetAge && PassBoundary::Recording(*this))
        COURT_REPORT(TEXT("DEAD RETURN id=%d live=%.3f scored=%d team=%d inbounder=%d receiver=%d ball=%.3f,%.3f reset=%.3f,%.3f"),
            Id,Live,int(ScoredReset),Team,Owner,PassReceiver,Ball.X,Ball.Y,Origin.X,Origin.Y);
    ResetAge += Dt;
    const float Sign = Team ? 1.f : -1.f;
    if (!Elapsed && !ScoredReset)
    {
        Ball += (Origin - Ball).GetClampedToMaxSize(T.PassSpeed * Dt);
        Z = FMath::FInterpConstantTo(Z, T.InboundHeight, Dt, T.PassSpeed);
    }
    if (!Elapsed && ScoredReset)
    {
        float V = FallSpeed;
        float ToFloor = (V + FMath::Sqrt(V * V + 2 * Gravity * FMath::Max(0.f, Z - Radius))) / Gravity;
        float Free = FMath::Min(Dt, ToFloor);
        Z += V * Free - .5f * Gravity * Free * Free;
        FallSpeed -= Gravity * Free;
        Ball.X += Sign * RollSpeed * Free;
        if (ToFloor < Dt)
        {
            FallSpeed = -FallSpeed * Restitution;
            RollSpeed *= Restitution;
            const float Remaining = Dt - Free;
            Z = Radius + FMath::Max(0.f, FallSpeed * Remaining - .5f * Gravity * Remaining * Remaining);
            FallSpeed = Z > Radius ? FallSpeed - Gravity * Remaining : 0;
            Ball.X += Sign * RollSpeed * Remaining;
        }
    }
    const bool Landing=Retreat && TeamSize==3 && !HumanControlled(Owner) &&
        IsPlayer(Actor) && TeamOf(Actor)!=Team && A[Actor].Landing>0 && !OffCourt(Actor);
    // Take one common obstacle position before either player moves.
    const V2 Feet=Landing ? A[Actor].P : V2{};
    const V2 Drift=Landing && Runout[Actor].Kind==FRunout::Finish ? Runout[Actor].Travel : V2{};
    for (int I = 0; I<PlayerCount(); ++I)
    {
        auto &P = A[I];
        if (!P.FinishClip.IsNone())
        {
            SeekFinish(I,FMath::Min(P.FinishLand,P.FinishAge+Dt));
            if (P.FinishAge>=P.FinishLand-UE_KINDA_SMALL_NUMBER)
            {
                P.FinishClip=NAME_None;
                P.Air=0;
                P.NormalJump=false;
            }
            continue;
        }
        if (P.Air > 0)
        {
            if (P.BoardCarry)
            {
                P.Velocity=P.Stride;
                MoveBy(I,P.Velocity*Dt,P.Velocity.Size()*Dt);
            }
            P.Air = P.Air + Dt >= AirTime(P) ? 0 : P.Air + Dt;
            if (!P.Air) P.NormalJump=P.BoardCarry=false;
            continue;
        }
        if (ContinueRun(I,Dt)) continue;
        if (P.Down || P.Landing > 0) continue;
        // A pickup asks the passing pair to plant. Neither player can
        // erase momentum on that tick, and the third runner stays live.
        const bool Plant=Elapsed>0 && (I==Owner || I==PassReceiver);
        V2 To=Formation[I]-P.P;
        const bool Return=Retreat && I==Actor && TeamOf(I)!=Team && TeamSize==3 && !HumanControlled(I) &&
            To.Size()>T.Gap;
        if (Return) To=HoopsAI::ReturnLane(*this,I,To);
        // A dunker can still be on the rim as the inbounder approaches.
        // Walk around the near shoulder to collect the ball.
        if (Landing && !Elapsed && I==Owner)
        {
            const V2 Gap=Feet-P.P, Aim=To.GetSafeNormal();
            if ((Gap|Aim)>0 && (Gap|Aim)<To.Size() && FMath::Abs(Gap^Aim)<T.Body)
            {
                const double Side=Gap.Y==0 ? (P.Velocity.Y<0 ? -1. : 1.) : (Gap.Y>0 ? -1. : 1.);
                const double Front=FMath::Max(0.,T.Body-FMath::Abs(Gap.Y));
                To=Gap+V2(-Sign*Front,Side*T.Gap);
            }
        }
        if (!Runout[I].Inward.IsNearlyZero())
            To=HoopsAI::ReentryLane(*this,I,To);
        // No live dribble or chase passive during a reset. Charge the
        // normal sprint cost only while the CPU has ground left to cover.
        const bool Burn = Retreat && TeamOf(I) != Team && (LocalTeams ? Cpu[I] : I != Selected) &&
            CanSprint(I) && To.Size() > T.Defense.RecoveredM &&
            (TeamSize!=3 || P.Hot || Time<=T.Possession ||
             P.Fuel>=TurboCapacity(I)*.20f + T.SprintCost*(P.Sprinting ? Dt : .25f));
        const V2 Ready=I==Owner ? A[PassReceiver].P-P.P : Ball-P.P;
        // Start opening to the receiver while braking into pickup range.
        // The pickup itself can be shorter than a turn at this player's rate.
        const bool Outlet=I==Owner && V2::Distance(P.P,Ball)<=
            T.Rebound+Speed(I)*180./FMath::Max(1.,TurnRate(I));
        const V2 Look=Return && P.Velocity.Size()>T.DriveSpeed && (P.Velocity|To)>0 ?
            (P.Velocity.GetSafeNormal()+To.GetSafeNormal()*.4).GetSafeNormal() :
            Retreat && TeamOf(I)!=Team ? RecoveryLine(I,To,Ready,Burn) :
            (Plant || Outlet) ? Ready : To.Size()>.4 ? To : P.Velocity.Size()>T.PlantSpeed ? P.Velocity : Ready;
        Turn(P,P.P+Look,Dt,I);
        P.Sprinting=Burn && RunReady(P,To,P.Velocity);
        if (Burn) Spend(I, Dt * T.SprintCost);
        const double Speed = this->Speed(I, P.Sprinting);
        // Arrive under control even if the made basket caught us at speed.
        const V2 Aim=To.GetSafeNormal();
        const double Room=FMath::Max(0.,To.Size()-StopDistance(I,P.Velocity|Aim));
        const V2 Desired=Plant ? V2::ZeroVector : FootSpeed(P.Face,Aim*FMath::Min(Room*8.,Speed));
        P.Velocity=Motor(I,P.Velocity,Desired,Dt,P.Sprinting);
        if (TeamOf(I)==Team) P.Velocity=HoopsAI::CourtVelocity(*this,I,P.Velocity,Dt);
        if (Landing && I==Owner && Dt>0)
        {
            // A late chaser can already be inside stopping distance.
            // Slide at body contact, retaining the tangential step.
            const V2 Gap=Feet-P.P, Normal=Gap.GetSafeNormal();
            const double Room=FMath::Max(0.,Gap.Size()-T.Body);
            const double Limit=Room/Dt+FMath::Max(0.,Drift|Normal);
            P.Velocity-=Normal*FMath::Max(0.,(P.Velocity|Normal)-Limit);
        }
        MoveBy(I,P.Velocity*Dt,P.Velocity.Size()*Dt);
    }
    if (!Elapsed)
    {
        if (OffCourt(Owner) || OffCourt(PassReceiver) || Runout[Owner].Kind!=FRunout::None ||
            Runout[PassReceiver].Kind!=FRunout::None) return;
        if (Repair>1.15f || (Victims & TeamMask(Team)) || ResetAge < ResetS || V2::Distance(A[Owner].P, Ball) > T.Rebound)
            return;
        Origin = Ball;
        LooseZ = Z;
        Goal = A[PassReceiver].P;
        if (!BoundaryReset) Matchups(PassReceiver);
    }
    const bool PickingUp=!Elapsed || Elapsed<Pickup;
    Elapsed += Dt;
    if (Elapsed < Pickup)
    {
        float U = FMath::SmoothStep(0.f, Pickup, Elapsed);
        Ball = FMath::Lerp(Origin, A[Owner].P, U);
        Z = FMath::Lerp(LooseZ, T.InboundHeight, U);
        return;
    }
    // Lock the flight to the actual throwing point and lead the last
    // braking steps. A moving thrower must not drag a released pass.
    if (PickingUp)
    {
        Origin=A[Owner].P;
        Goal=A[PassReceiver].P;
        V2 Travel=A[PassReceiver].Velocity;
        const float Step=FMath::Max(Dt,1.f/240);
        for (float At=Elapsed; At<Pickup+Duration-UE_KINDA_SMALL_NUMBER && !Travel.IsNearlyZero(); At+=Step)
        {
            Travel=Motor(PassReceiver,Travel,{},Step,false);
            Goal+=Travel*Step;
        }
        Goal=Bound(Goal);
    }
    float U = FMath::Clamp((Elapsed - Pickup) / Duration, 0.f, 1.f);
    Ball = FMath::Lerp(Origin, Goal, U);
    Z = FMath::Lerp(T.InboundHeight, 1.f, U) + FMath::Sin(PI * U);
    if (U >= 1 - UE_KINDA_SMALL_NUMBER)
        Gain(PassReceiver);
}
