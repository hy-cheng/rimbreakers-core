#include "TrioPlay.h"
#include "AITurbo.h"
#include "PassBoundary.h"
#include "LatePress.h"
#include "AICourt.h"

// A carrier exit uses the baseline return. Pass and loose-ball exits use
// the sideline. Both need assignments before anyone starts the reset run.
void FMatch::SetBoundaryDefense()
{
    if (!Resetting) return;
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

namespace
{
constexpr double DenialM=1.55;

// Judge both the catch point and the last stretch of the passing lane.
double OutletSpace(const FMatch& M,V2 At)
{
    const V2 To=M.A[M.Owner].P-At;
    const V2 Aim=To.GetSafeNormal();
    double Space=3.;
    for (int J:M.Opponents(M.PassReceiver))
    {
        const auto& D=M.A[J];
        if (D.Down || D.Stun || D.Air) continue;
        const V2 Gap=D.P-At;
        const double Along=FMath::Clamp(Gap|Aim,0.,FMath::Min(3.,To.Size()));
        Space=FMath::Min(Space,FMath::Min(Gap.Size(),(Gap-Aim*Along).Size()+.5));
    }
    return Space;
}

// A free catch point alone is not enough to switch receivers. Check the
// whole throw against the defenders' current paths, including the release.
bool OpenAlternate(const FMatch& M,V2 To,float Flight)
{
    const V2 From=M.A[M.Owner].P, Path=To-From;
    for (int J:M.Opponents(M.PassReceiver))
    {
        const auto& D=M.A[J];
        if (D.Down || D.Stun) continue;
        const V2 Start=D.P-From, End=Start+D.Velocity*Flight-Path;
        if (End.Size()<DenialM ||
            FMath::PointDistToSegment(FVector(0,0,0),FVector(Start,0),FVector(End,0))<M.T.Gap)
            return false;
    }
    return true;
}

void ReadOutlet(FMatch& M,int I,FMatch::FInboundRead::FOutlet& Read,float Dt)
{
    Read.Left=FMath::Max(0.f,Read.Left-Dt);
    const V2 Here=M.A[I].P;
    const bool Wing=I!=M.PassReceiver;
    if (Read.Left>0 || (!Wing && M.InFrontcourt(Here)) || !M.CanReceive(I) ||
        M.Runout[I].Kind!=FMatch::FRunout::None || M.A[I].Air || M.A[I].Landing ||
        OutletSpace(M,Here)>=DenialM) return;

    // The regular outlet is already a cut if the defender is leaving it open.
    const V2 Normal=M.Formation[I];
    if (!Wing && V2::Distance(Here,Normal)<2.8 && OutletSpace(M,Normal)>2.1) return;

    // Commit to one side long enough to separate, even as the guard moves.
    const V2 Upcourt(M.Team ? -1. : 1.,0);
    const V2 In=(M.Formation[M.Owner]-Here).GetSafeNormal();
    const V2 Across(-In.Y,In.X);
    double Best=OutletSpace(M,Here)+.25;
    for (double Sign:{-1.,1.})
    for (double Curl:{-.8,.8,-2.})
    {
        const V2 Spot=HoopsAI::CourtTarget(M,Here+Across*(Sign*2.6)+In*Curl);
        if (V2::Distance(Spot,M.Formation[M.Owner])<1.8) continue;
        const double Space=OutletSpace(M,Spot);
        if (Space<DenialM) continue;
        // Prefer a clean release up the floor over an equally open baseline trap.
        const double Progress=(Spot-Here)|Upcourt;
        double Score=Space+.24*Progress;
        if ((Spot|Upcourt)<-M.T.Length*.5+2.5) Score-=1.5;
        for (int J:M.Teammates(I))
            if (J!=M.Owner && V2::Distance(M.A[J].P,Spot)<M.T.Gap*2) Score-=2;
        if (Score<=Best) continue;
        Best=Score;
        Read.Spot=Spot;
        Read.Left=.85f;
    }
    // Hold the new passing lane instead of immediately running back to the mark.
    if (Wing && Read.Left>0) M.Formation[I]=Read.Spot;
}
}

void FMatch::SelectOutlet()
{
    const auto Pair=Teammates(PassReceiver);
    const int Next=Pair[0]==Owner ? Pair[1] : Pair[0];
    if (!CanReceive(Next) || Runout[Next].Kind!=FRunout::None) return;

    // Keep each press defender with the same runner across the switch.
    int Guard=-1;
    for (int J:Opponents(Next))
        if (InboundRead.Press ? J!=InboundRead.OutletGuard && J!=InboundRead.PressSpare && !HumanControlled(J)
                              : A[J].Mark==Next) Guard=J;
    InboundRead.OutletGuard=Guard;
    Formation[PassReceiver]=HoopsAI::CourtTarget(*this,A[PassReceiver].P);
    InboundRead.Wing={};
    PassReceiver=Next;
    FollowReceiver(Next);
    Goal=A[Next].P;
}

void FMatch::InboundMotion(float Dt,const FCommands* Direct)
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
    const bool Manual=HumanControlled(PassReceiver);
    const FCommands Empty{};
    const auto& Input=LocalTeams ? Script[PassReceiver] : Direct ? *Direct : Empty;
    const bool BeforeRelease=Elapsed<Pickup || (Elapsed==Pickup && InboundRead.Wait>0);
    const auto Pair=Teammates(PassReceiver);
    const int Other=Pair[0]==Owner ? Pair[1] : Pair[0];
    if (BeforeRelease)
    {
        if (Manual) InboundRead.Called|=Input.Pass;
        else ReadOutlet(*this,PassReceiver,InboundRead.Primary,Dt);
        if (!HumanControlled(Other) && (Manual || InboundRead.Press))
            ReadOutlet(*this,Other,InboundRead.Wing,Dt);
    }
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
    const bool Landing=Retreat && !HumanControlled(Owner) &&
        IsPlayer(Actor) && TeamOf(Actor)!=Team && A[Actor].Landing>0 && !OffCourt(Actor);
    // Take one common obstacle position before either player moves.
    const V2 Feet=Landing ? A[Actor].P : V2{};
    const V2 Drift=Landing && Runout[Actor].Kind==FRunout::Finish ? Runout[Actor].Travel : V2{};
    // Keep the paint protector home. The point defender picks up the
    // receiver approaching half court, then closes on the released pass.
    const V2 Runner=A[PassReceiver].P;
    const V2 Catch=BeforeRelease ? Bound(Runner+A[PassReceiver].Velocity*T.Decision.PerceptionS) : Goal;
    const V2 In=(Rim(Team)-Catch).GetSafeNormal();
    const bool Press=InboundRead.Press;
    const bool Deny=Press && BeforeRelease && IsPlayer(InboundRead.PressSpare) && FLatePress::Urgent(*this);
    const bool Danger=(Team ? -Catch.X : Catch.X)>=-DefenseRules.EngageM ||
        (Manual && (A[PassReceiver].Velocity|In)>T.DriveSpeed);
    const bool Leak=Press || Danger;
    if (Leak && !IsPlayer(InboundRead.OutletGuard))
        for (int J:Opponents(PassReceiver))
            if (A[J].Mark==PassReceiver) InboundRead.OutletGuard=J;
    const V2 Wing=A[Other].P+A[Other].Velocity*T.Decision.PerceptionS;
    const V2 ThrowAt=Formation[Owner];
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
            if (P.BoardCarry || P.BlockCarry)
            {
                P.Velocity=P.Stride;
                MoveBy(I,P.Velocity*Dt,P.Velocity.Size()*Dt);
            }
            P.Air = P.Air + Dt >= AirTime(P) ? 0 : P.Air + Dt;
            if (!P.Air) P.NormalJump=P.BoardCarry=P.BlockCarry=false;
            continue;
        }
        if (ContinueRun(I,Dt)) continue;
        if (P.Down || P.Landing > 0) continue;
        // Go directly to the throw spot. The loose ball is dead.
        const bool Receiving=I==PassReceiver && BeforeRelease;
        const auto& Route=I==PassReceiver ? InboundRead.Primary : InboundRead.Wing;
        const bool Cut=BeforeRelease && (I==PassReceiver || I==Other) && !HumanControlled(I) && Route.Left>0;
        const bool Steer=Receiving && Manual;
        const bool Plant=Elapsed>0 && (I==Owner || (I==PassReceiver && !Steer && !Cut));
        V2 To=(Cut ? Route.Spot : Formation[I])-P.P;
        const bool Track=Leak && I==InboundRead.OutletGuard && !HumanControlled(I);
        const bool Pressing=Press && TeamOf(I)!=Team && !HumanControlled(I);
        V2 Watch=Ball;
        if (Track)
        {
            const double Lead=BeforeRelease ? FMath::Max(0.,A[PassReceiver].Velocity|In)*.30 : 0.;
            const double Cushion=FMath::Min(DefenseRules.SpotM+Lead,V2::Distance(Catch,Rim(Team)));
            Formation[I]=HoopsAI::CourtTarget(*this,Catch+In*Cushion);
            To=Formation[I]-P.P;
            Watch=Runner;
        }
        else if (Pressing)
        {
            const bool Back=I==InboundRead.PressSpare;
            if (Deny && !Back)
            {
                // The second front defender denies the throw until release.
                Watch=ThrowAt;
                const V2 Line=Bound(ThrowAt);
                Formation[I]=HoopsAI::CourtTarget(*this,Line+(Line-ThrowAt).GetSafeNormal()*1.25);
            }
            else if (!Back)
            {
                Watch=Wing;
                Formation[I]=HoopsAI::CourtTarget(*this,Wing+(Rim(Team)-Wing).GetSafeNormal()*DefenseRules.LockSpotM);
            }
            else
            {
                // Split the deep lanes and stay between the lead outlet and the rim.
                const V2 Deep=V2::Distance(Wing,Rim(Team))<V2::Distance(Catch,Rim(Team)) ? Wing : Catch;
                const V2 Help=FMath::Lerp(Deep,Rim(Team),.52);
                Formation[I]=HoopsAI::CourtTarget(*this,{Sign*FMath::Min(-1.,Help.X*Sign),Help.Y});
                Watch=Deep;
            }
            To=Formation[I]-P.P;
        }
        if (Steer) To=Input.Move.GetClampedToMaxSize(1)*Speed(I);
        const bool Return=Retreat && I==Actor && TeamOf(I)!=Team && !HumanControlled(I) &&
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
        const bool Burst=Steer && Input.Turbo && To.Size()>T.InputMin && CanSprint(I);
        const bool Chase=Track && (!BeforeRelease || Danger);
        const bool Burn = Burst || ((Retreat || Pressing || Track) && TeamOf(I) != Team && (LocalTeams ? Cpu[I] : I != Selected) &&
            CanSprint(I) && To.Size() > T.Defense.RecoveredM &&
            (P.Hot || (Chase && Time<=T.Possession) ||
             P.Fuel>=FMath::Max(TurboCapacity(I)*.20f,Chase ? 0.f : HoopsAI::Turbo::Reserve(*this,I)) +
                 T.SprintCost*(P.Sprinting ? Dt : .25f)));
        const V2 Ready=I==Owner ? A[PassReceiver].P-P.P : Watch-P.P;
        // Start opening to the receiver while braking into pickup range.
        // The pickup itself can be shorter than a turn at this player's rate.
        const bool Outlet=I==Owner && To.Size()<=
            T.Rebound+Speed(I)*180./FMath::Max(1.,TurnRate(I));
        const V2 Look=Return && P.Velocity.Size()>T.DriveSpeed && (P.Velocity|To)>0 ?
            (P.Velocity.GetSafeNormal()+To.GetSafeNormal()*.4).GetSafeNormal() :
            (Retreat || Pressing || Track) && TeamOf(I)!=Team ? RecoveryLine(I,To,Ready,Burn) :
            (Plant || Outlet) ? Ready : To.Size()>.4 ? To : P.Velocity.Size()>T.PlantSpeed ? P.Velocity : Ready;
        Turn(P,P.P+Look,Dt,I);
        P.Sprinting=Burn && RunReady(P,To,P.Velocity);
        if (Burn) Spend(I, Dt * T.SprintCost);
        const double Speed = this->Speed(I, P.Sprinting);
        // Arrive under control even if the made basket caught us at speed.
        const V2 Aim=To.GetSafeNormal();
        const double Room=FMath::Max(0.,To.Size()-StopDistance(I,P.Velocity|Aim));
        const V2 Desired=Steer ? FootSpeed(P.Face,Input.Move.GetClampedToMaxSize(1)*Speed) :
            Plant ? V2::ZeroVector : FootSpeed(P.Face,Aim*FMath::Min(Room*8.,Speed));
        P.Velocity=Motor(I,P.Velocity,Desired,Dt,P.Sprinting);
        if (TeamOf(I)==Team && I!=Owner) P.Velocity=HoopsAI::CourtVelocity(*this,I,P.Velocity,Dt);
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
        if (!OffCourt(Owner) || OffCourt(PassReceiver) || Runout[Owner].Kind!=FRunout::None ||
            Runout[PassReceiver].Kind!=FRunout::None) return;
        if (Repair>1.15f || (Victims & TeamMask(Team)) || ResetAge < ResetS ||
            V2::Distance(A[Owner].P,ThrowAt)>=.18 || A[Owner].Velocity.Size()>=.45)
            return;
        // Enter the existing two-hand hold directly. Never send a floor
        // height or a pickup pose to the inbounder's hand targets.
        Origin=Ball=A[Owner].P;
        Z=T.InboundHeight;
        Elapsed=Pickup;
        InboundRead.Wait=Dt;
        Goal = A[PassReceiver].P;
        if (!BoundaryReset) Matchups(PassReceiver);
        return;
    }
    Elapsed += Dt;
    if (BeforeRelease)
    {
        const bool Denied=!Manual && InboundRead.Primary.Left>0 && OutletSpace(*this,A[PassReceiver].P)<DenialM;
        if ((Manual && !InboundRead.Called) || (Denied && InboundRead.Wait<.75f))
        {
            InboundRead.Wait+=Dt;
            Elapsed=Pickup;
            Ball=A[Owner].P;
            Z=T.InboundHeight;
            return;
        }
        // Lead both possible catches by their last braking steps. Keep the
        // original receiver while the cut is developing, then decide once.
        Origin=A[Owner].P;
        const float Base=Duration;
        const auto Flight=[&](int I) {
            return FMath::Max(Base,float(V2::Distance(Origin,A[I].P)/T.PassSpeed));
        };
        const auto CatchAt=[&](int I,float Span) {
            V2 Spot=A[I].P, Travel=A[I].Velocity;
            const float Step=FMath::Max(Dt,1.f/240);
            for (float At=Elapsed; At<Pickup+Span-UE_KINDA_SMALL_NUMBER && !Travel.IsNearlyZero(); At+=Step)
            {
                Travel=Motor(I,Travel,{},Step,false);
                Spot+=Travel*Step;
            }
            return Bound(Spot);
        };
        if (Manual || InboundRead.Wait>0 || InboundRead.Primary.Left>0)
            Duration=Flight(PassReceiver);
        Goal=CatchAt(PassReceiver,Duration);
        if (!Manual && !InboundRead.Fixed && !HumanControlled(Other) && !HumanControlled(Owner) &&
            CanReceive(Other) && Runout[Other].Kind==FRunout::None &&
            !A[Other].Stun && !A[Other].Landing && !A[Other].Air && OutletSpace(*this,Goal)<DenialM)
        {
            const float Span=Flight(Other);
            const V2 At=CatchAt(Other,Span);
            // A longer pass gives the defense time to recover.
            const double Extra=FMath::Max(0.f,Span-Duration)*Speed(Other,false);
            if (OutletSpace(*this,At)>=DenialM+Extra && OpenAlternate(*this,At,Span))
            {
                SelectOutlet();
                Duration=Span;
                Goal=At;
            }
        }
    }
    float U = FMath::Clamp((Elapsed - Pickup) / Duration, 0.f, 1.f);
    Ball = FMath::Lerp(Origin, Goal, U);
    Z = FMath::Lerp(T.InboundHeight, 1.f, U) + FMath::Sin(PI * U);
    if (U >= 1 - UE_KINDA_SMALL_NUMBER)
        Gain(PassReceiver);
}
