#include "BlockContact.h"
#include "HeightGroups.h"
#include "RimProtection.h"
#include "Match.h"
#include "LooseRace.h"
#include "CourtReport.h"

namespace
{
constexpr double PalmGap=7.; // ball_socket to centre. The wrist remains outside the ball.
constexpr double CourtOffset=1.5;
constexpr double FollowS=.16;

struct FOrdinarySwatRules
{
    float Perfect=.44f, Standard=.64f, LateM=.14f, RiseM=.70f, ExtraM=.18f, PadS=.03f;
    FOrdinarySwatRules()
    {
        auto Read=[](const TCHAR* Key,float& Value)
        {
            GConfig->GetFloat(TEXT("OrdinaryBlock"),Key,Value,GGameIni);
        };
        Read(TEXT("PerfectReachFraction"),Perfect);
        Read(TEXT("ReachFraction"),Standard);
        Read(TEXT("LatePenaltyM"),LateM);
        Read(TEXT("PopRiseM"),RiseM);
        Read(TEXT("ExtraReachM"),ExtraM);
        Read(TEXT("WindowPadS"),PadS);
    }
};

const FOrdinarySwatRules& OrdinarySwat()
{
    static const FOrdinarySwatRules Rules;
    return Rules;
}

FVector Strike(const FMatch& Game,int32 I,bool Left)
{
    const V2 Face=Game.A[I].Face;
    const V2 Back(Game.Team ? 1. : -1.,0);
    const V2 Across(Face.Y,-Face.X);
    return FVector((Back+Across*(Left?-.62:.62)).GetSafeNormal(),-.35).GetSafeNormal();
}

FVector Base(const FMatch& Game,int32 I)
{
    return FVector(Game.A[I].P,Game.AirHeight(Game.A[I])+CourtOffset*.01);
}
}

FQuat FBlockPose::Incline(FVector ToBall)
{
    ToBall.Z-=ToeOff;
    const FVector Axis=FVector::CrossProduct(FVector::UpVector,ToBall).GetSafeNormal();
    if (Axis.IsNearlyZero()) return FQuat::Identity;
    const double Rise=FMath::Atan2(ToBall.Size2D(),ToBall.Z);
    return FQuat(Axis,FMath::Min(Rise*.75,FMath::DegreesToRadians(32.)));
}

double FBlockPose::Margin(bool Forward,bool Left,FVector LocalCm)
{
    // Rotation around the takeoff point, then clavicle, two arm links and palm.
    const FVector Pivot((Left?1:-1)*(Forward?3.:2.76),0,Forward?151.:138.76);
    const FVector Shoulder=Incline(LocalCm).RotateVector(Pivot)+FVector(0,0,ToeOff);
    const double Length=Forward ? 12.25+30.60+26.40+7. : 10.39+28.12+24.26+6.43;
    const double D=FVector::Distance(Shoulder,LocalCm);
    // The collar can drop and the elbow folds for a low pin.
    return FMath::Min(Length+PalmGap-D,D-10.)-.2;
}

bool FBlockContact::Sweep(const FMatch& Game,int32 I,FVector Before,FVector After)
{
    const auto& P=Game.A[I];
    const FRotator Facing(0,FMath::RadiansToDegrees(FMath::Atan2(P.Face.Y,P.Face.X))-90,0);
    const FVector Root=Base(Game,I);
    // Fixed-step sweep. Prefer the latest reachable position so the ball
    // cannot pass through a hand between samples. No future flight is tested.
    for (int Step=0;Step<=4;++Step)
    {
        const FVector At=FMath::Lerp(After,Before,Step*.25);
        FVector Local=Facing.UnrotateVector((At-Root)*100);
        // Only extend the upper reach of the sweep, never the low pin.
        Local.Z-=FMath::Clamp(Local.Z-215.,0.,100.*RimProtection::Extension(Game,I,P));
        const bool UseLeft=Local.X>0;
        if (FBlockPose::Margin(P.ForwardRig,UseLeft,Local)<0) continue;
        float DistanceM;
        const float Extra=Game.Phase==EPlay::Dunk && Game.Alley.Valid() &&
            FMath::Abs(Game.Alley.ToCatch(Game.Elapsed))<=Game.AlleyRules.BlockWindowS+UE_KINDA_SMALL_NUMBER
            ? Game.Alley.RipBonusM : 0.f;
        if (Game.HandGap(I,P,At,At,Game.Fading,DistanceM)>Extra) continue;
        Point=At;
        Left=UseLeft;
        Player=I;
        // Sweep across the body, away from the protected rim.
        Swing=Strike(Game,I,Left);
        return true;
    }
    return false;
}

FVector FBlockContact::ExitTangent(const FVector& Travel) const
{
    if (!Pop) return Swing*(Travel.Size()*(Boosted?1.65:1.));
    // For z(u)=z0+v*u+(dz-v)*u^2 solve for the upward tangent
    // giving the same rise above contact on low scoops and high dunks.
    const double Rise=FMath::Max(.01,double(OrdinarySwat().RiseM));
    const double Up=2*(Rise+FMath::Sqrt(Rise*FMath::Max(0.,Rise-Travel.Z)));
    return FVector(V2(Swing).GetSafeNormal()*Travel.Size2D(),Up);
}

void FBlockContact::Resolve(FMatch& Game) const
{
    Game.Ball=V2(Point);
    Game.Z=Point.Z;
    if (Counter)
    {
        // Catch and pin Ultimates own possession and their original one-time
        // reward. Only commit that result on the shared impact tick.
        if (Game.Harness)
            COURT_REPORT(TEXT("BLOCK CONTACT actor=%d live=%.5f counter=1 x=%.3f y=%.3f z=%.3f"),
                Player,Game.Live,Point.X,Point.Y,Point.Z);
        Game.ResolveStop(Player);
        Game.Elapsed=0;
        Game.Swat=*this;
        return;
    }
    Game.HoldFrame=Game.T.ImpactHold;
    Game.RecordBlock(Player);
    Game.Action.Block(Player,Game.Owner,Game.Live);
    Game.Event(TEXT("BLOCK!"),Player);
    const bool Ordinary=!Boosted && Game.OrdinaryBlock(Game.A[Player]);
    Game.Loose(Player,false);
    Game.Swat=*this;
    if (Ordinary)
    {
        Game.Swat.Pop=true;
        const FVector Travel(Game.Goal-Game.Origin,.25-Game.LooseZ);
        Game.Swat.Swing=Game.Swat.ExitTangent(Travel).GetSafeNormal();
    }
    if (Game.Phase==EPlay::Loose)
    {
        const double Up=FMath::Sqrt(2.*Game.T.FumbleGravity*OrdinarySwat().RiseM);
        const FVector Exit=Ordinary ? FVector(V2(Swing).GetSafeNormal()*Game.T.BounceRange/Game.Duration,Up)
            : Swing*(FVector(Game.Goal-Game.Origin,.25-Game.LooseZ).Size()/Game.Duration);
        LooseRace::Launch(Game,Exit);
        Game.Swat.Swing=Game.Spill.Velocity.GetSafeNormal();
    }
    if (Game.Harness)
        COURT_REPORT(TEXT("BLOCK CONTACT actor=%d live=%.5f hand=%s x=%.3f y=%.3f z=%.3f"),
            Player,Game.Live,Left?TEXT("L"):TEXT("R"),Point.X,Point.Y,Point.Z);
}

float FMatch::OrdinaryExtraReach() const { return TeamSize==3 ? OrdinarySwat().ExtraM : 0.f; }
float FMatch::OrdinaryPad() const { return TeamSize==3 ? OrdinarySwat().PadS : 0.f; }

bool FBlockContact::Active(const FMatch& Game) const
{
    if (Counter)
        return Game.Stopper==Player && Game.StopLeft>0 &&
            Game.Data[Player].CinemaBeatWallS-Game.StopLeft<.065f;
    return Player!=INDEX_NONE && Player==Game.Last && Game.Phase==EPlay::Loose && Game.BlockedAttempt;
}

FBlockPose FBlockPose::Sample(const FMatch& Game,int32 I,const FTransform& Component)
{
    FBlockPose Result;
    const auto& P=Game.A[I];
    const auto& Hit=Game.Swat;
    const bool Contact=Hit.Active(Game) && Hit.Player==I;
    if (Contact && Game.Elapsed<FollowS)
    {
        Result.Weight=1-FMath::SmoothStep(.025f,float(FollowS),Game.Elapsed);
        Result.Left=Hit.Left;
        Result.Target=Component.InverseTransformPosition((Hit.Point+Hit.Swing*(Game.Elapsed*3.5))*100);
    }
    else if (Game.Phase==EPlay::Shot && Game.PendingBlock.Player==I)
    {
        const auto& Called=Game.PendingBlock;
        const float Remaining=FMath::Max(0.f,Called.ContactS-Game.Elapsed);
        Result.Weight=1-FMath::SmoothStep(.025f,.17f,Remaining);
        Result.Left=Called.Left;
        Result.Target=Component.InverseTransformPosition((Called.Point-Called.Swing*(Remaining*3.5))*100);
    }
    else if (P.Air && Game.TeamOf(I)!=Game.Team && !Game.PosterLocked && !Game.Ultimate &&
             (Game.Phase==EPlay::Shot || Game.Phase==EPlay::Dunk) && Game.Rising())
    {
        // Track the flight through the active window without putting the
        // off-target palm through the ball on a losing attempt.
        Result.Weight=FMath::SmoothStep(.01f,Game.BlockOpen(P),Game.BlockAge(P))*
            (1-FMath::SmoothStep(Game.BlockWindowEnd(P),Game.AirTime(P),P.Air));
        Result.Target=Component.InverseTransformPosition(FVector(Game.Ball,Game.Z)*100);
        Result.Left=Result.Target.X>0;
        const FVector Approach=Component.InverseTransformVectorNoScale(Strike(Game,I,Result.Left));
        Result.Target-=Approach*25;
        Result.Target.X+=Result.Left?10:-10;
    }
    // During a normal contest extend the arm overhead even before a shot
    // is released. The predicted and actual palm poses own contact.
    if (P.Air && Game.OrdinaryBlock(P) && Game.TeamOf(I)!=Game.Team &&
        !Contact && Game.PendingBlock.Player!=I && !Game.PosterLocked && !Game.Ultimate &&
        (Game.Phase==EPlay::Carry || ((Game.Phase==EPlay::Shot || Game.Phase==EPlay::Dunk) && Game.Rising())))
    {
        const float Age=Game.BlockAge(P);
        Result.Weight=FMath::SmoothStep(.01f,Game.BlockOpen(P),Age)*
            (1-FMath::SmoothStep(Game.T.Jump*.65f,Game.T.Jump,Age));
        Result.Left=Component.InverseTransformPosition(FVector(Game.Ball,Game.Z)*100).X>0;
        FBlockContact Reach;
        Reach.Left=Result.Left;
        Result.Target=Component.InverseTransformPosition(Reach.Palm(Game,P)*100);
    }
    Result.Lean=Incline(Result.Target);
    return Result;
}

void FBlockPose::Arm(FTransform& Clavicle,FTransform& Upper,FTransform& Elbow,
                     FTransform& Wrist,FTransform& Palm) const
{
    // Elevate the collarbone, then solve the actual mesh's two arm links.
    const FVector Anchor=Clavicle.GetLocation();
    const FVector Start=Upper.GetLocation();
    const FVector Line=Target-Anchor;
    const FVector Reach=Line.GetSafeNormal()*(Start-Anchor).Size();
    const FVector Offset=Line.Size()>=36 ? Reach :
        (Target-Start).Size()>=19 ? Start-Anchor : -Reach;
    const FVector Aim=(Line-Offset).GetSafeNormal();
    const FVector Shift=Anchor+Offset-Start;
    Clavicle.SetRotation(FQuat::FindBetweenVectors(Start-Anchor,Offset)*Clavicle.GetRotation());
    Upper.AddToTranslation(Shift);
    Elbow.AddToTranslation(Shift);
    Wrist.AddToTranslation(Shift);
    const FVector Fingers=Palm.GetLocation()+Shift-Wrist.GetLocation();
    const FVector Goal=Target-Aim*(Fingers.Size()+PalmGap);
    const FQuat Original=Wrist.GetRotation();
    CarryBounce::Reach(Upper,Elbow,Wrist,Goal,FVector(Left?.7:-.7,-1,-.45),Fingers);
    const FQuat Turn=FQuat::FindBetweenVectors(Fingers,Aim);
    Wrist.SetRotation(Turn*Original);
    Palm.SetLocation(Wrist.GetLocation()+Turn.RotateVector(Fingers));
}

// A shot is called at release from the jumps committed during the gather.
// Only a new jump edge can change that call. Both input sources feed Act.
void FMatch::CallShotBlock(float GatherS)
{
    PendingBlock={};
    BlockGatherAt=Live-GatherS;
    BlockReleaseAt=Live;
    const float TickS=1.f/T.Verification.SimulationHz;
    for (const int J:Opponents(Owner))
    {
        const auto& Q=A[J];
        // Crossing the vertical plane through the palm closes this defender's
        // window even if the global clock still has time left. Never reopen it.
        const V2 Reach=Q.P+Q.Face*T.HandOffset;
        const double EndS=Bank ? .75 : 1.;
        const V2 TravelXY=V2(ShotPoint(EndS))-Ball;
        const double U=((Reach-Ball)|TravelXY)/FMath::Max(.001,TravelXY.SizeSquared());
        BlockClose[J]=FMath::Clamp(float(U*Duration*EndS),0.f,BlockReactionS);
        if (Harness)
            COURT_REPORT(TEXT("BLOCK WINDOW id=%d actor=%d shooter=%d gather=%.5f release=%.5f BlockClose=%.5f graceS=%.5f"),
                Id,J,Owner,Live-GatherS,Live,Live+BlockClose[J],BlockClose[J]);
        if (Q.Air>0 && Q.Air<=GatherS+TickS) ReadBlockJump(J,true);
    }
}

bool FMatch::PlanShotBlock(int J,bool AtRelease,bool Counter,FBlockContact& Hit,const FHooper* Preview) const
{
    const auto& P=Preview ? *Preview : A[J];
    const FBlockOverride Standard;
    const auto& Kit=Data[J];
    const auto& Boost=Counter ? Kit.UltimateBlock : P.RearClaw ? Kit.MoveBlock :
        (P.Roof || P.Chasing) ? Kit.SignatureBlock : Standard;
    if (Phase!=EPlay::Shot || !CanSeeShooter(P) || Ultimate || TeamOf(J)==Team || (!P.Air && !Counter) ||
        PendingBlock.Counter || (!AtRelease && (!Rising() || (!Boost.Late && Elapsed>=BlockClose[J]))))
        return false;

    // Predict a single pose from the jump clock and fatigue, never a search
    // through future collision frames. A later input has less time and range.
    auto Trial=P;
    const float FrameS=1.f/T.Verification.SimulationHz;
    if (Counter)
    {
        Trial.Air=FrameS;
        Trial.NormalJump=false;
        Trial.Stride={};
    }
    const float Age=Trial.Air-Windup(Trial);
    const float LastS=FMath::Min(BlockWindowEnd(Trial)-Age,AirTime(Trial)-Trial.Air-FrameS);
    const float FirstS=FMath::Max(FrameS,BlockOpen(Trial)-Age);
    if (FirstS>LastS || FirstS>.24f) return false;
    const float LeadS=FMath::Clamp(FMath::Clamp(T.Jump*.5f-Age,.075f,.15f),FirstS,LastS);
    const float Meet=Elapsed+LeadS;
    if (Meet>=Duration ||
        (!Counter && PendingBlock.Player!=INDEX_NONE && Meet>=PendingBlock.ContactS)) return false;
    Trial.Air+=LeadS;
    const float Fly=FMath::Clamp(Age+LeadS,0.f,LeadS);
    Trial.P=Bound(Trial.P+Trial.Stride.GetClampedToMaxSize(AirSpeed(Trial))*Fly);
    const float U=Meet/Duration;
    FVector Nominal=ShotPoint(U);
    const FVector From(Ball,Z);
    // A late leap called on the ascent meets the ball at its crest even
    // when the unblocked arc would already have turned downward.
    if (Boost.Late) Nominal.Z=FMath::Max(From.Z,Nominal.Z);
    float Gap;
    const float DelayPenalty=Boost.Late ? 0.f : OrdinarySwat().LateM*Elapsed/FMath::Max(BlockReactionS,FrameS);
    const double Standing=P.ForwardRig?2.34:2.20;
    const V2 Side(Trial.Face.Y,-Trial.Face.X);
    const bool Left=((V2(Nominal)-Trial.P)|Side)>0;
    const float Lift=FMath::Clamp(float(Nominal.Z-Standing),AirHeight(Trial),
        T.JumpLift*FMath::Max(1.f,Boost.LiftScale));
    const bool High=Boost.Late && (Counter || !AtRelease || From.Z>3.65 || Nominal.Z>3.95);
    if (High)
    {
        // Bend the remaining arc toward one predicted takeoff and landing
        // line. No collision polling and no teleport at the contact frame.
        const V2 Aim=V2(Nominal)-Trial.Face*T.HandOffset-Side*(Left?.15:-.15);
        Trial.P=Bound(P.P+(Aim-P.P).GetClampedToMaxSize(Boost.ClosingMps*LeadS));
        Trial.BlockPeakS=Trial.Air;
        Trial.BlockLiftM=Lift;
    }
    const float Shortfall=HandGap(J,Trial,From,Nominal,Fading,Gap);
    if (Shortfall+DelayPenalty>(Boost.ReachScale-1.f)*(Gap-Shortfall)) return false;

    Hit.Player=J;
    Hit.ContactS=Meet;
    Hit.StartS=Elapsed;
    Hit.From=From;
    Hit.Left=Left;
    Hit.Counter=Counter;
    Hit.Boosted=Boost.Late;
    Hit.Feet=Trial.P;
    Hit.ClosingMps=High ? Boost.ClosingMps : 0;
    Hit.Swing=Strike(*this,J,Hit.Left);
    if (!Counter && OrdinaryBlock(Trial) && !Hit.FitPalm(*this,Trial,Nominal,DelayPenalty)) return false;
    Hit.Point=Hit.Palm(*this,Trial);
    // Rising() and BlockClose gate the input, not the animation marker.
    // A live scoop can crest during takeoff. Only finish that swat if the
    // ball would still be level with the hand (one ball radius) or in front.
    constexpr double BallRadius=.12;
    const V2 Lane=(Goal-Ball).GetSafeNormal();
    if (Scoop && !Boost.Late && Meet>Duration*.52f &&
        (V2(Nominal-Hit.Point)|Lane)>BallRadius) return false;

    // The old fixed 95 cm bend made almost every in-range gather jump win.
    // Use a fraction of effective reach (Block and Power, fade, fatigue) for a jumper.
    // A clean release allows less correction. A late press still has to
    // reach the ball at its current height, even with time left on the clock.
    double Bend=.95*Boost.ReachScale;
    if (!Boost.Late && !Scoop)
    {
        const double Reach=Gap-Shortfall;
        Bend=FMath::Min(Bend,Reach*(Perfect ? OrdinarySwat().Perfect : OrdinarySwat().Standard));
        // A perimeter closeout is usually a contest. Limit how far we pull a
        // jumper off its natural arc to meet a normal blocker's palm. A slow
        // gather gives a tight defender more time to line up the swat.
        if (Distance>T.Close && !Counter && OrdinaryBlock(Trial))
        {
            const double Skill=FMath::Clamp((Kit.Block-30.)/60.,0.,1.);
            const double Slow=FMath::Clamp((BlockReleaseAt-BlockGatherAt-T.Perfect)/.25f,0.f,1.f);
            const double Tight=FMath::Clamp((1.7-V2::Distance(P.P,Origin))/.7,0.,1.);
            // Time the defender's rise, independently of the shooter's grade.
            // The ideal jump puts the palm near its apex at contact.
            const double Timing=FMath::Clamp(1.-FMath::Abs(Age+LeadS-T.Jump*.5f)/.075,0.,1.);
            const double Size=CourtHeight::Large(Kit.CourtInches()) ? .14 : 0.;
            const double Lock=(A[Owner].PullUpLocks & (1<<J)) ? .13 : 0.;
            const double Bonus=.27*Slow+.13*Timing+Size+Lock;
            Bend=FMath::Min(Bend,2*BallRadius+.15*Skill+Tight*FMath::Min(.4,Bonus));
        }
    }
    if ((V2(Hit.Point-From)|(Goal-Ball))<-.02 || From.Z>Hit.Point.Z+BallRadius ||
        FVector::Distance(Hit.Point,Nominal)>Bend-DelayPenalty) return false;
    Hit.Gap=Gap;
    Hit.PeakS=High ? Trial.BlockPeakS : 0.f;
    Hit.LiftM=High ? Lift : 0.f;
    return true;
}

bool FMatch::ReadBlockJump(int J,bool AtRelease,bool Counter)
{
    FBlockContact Hit;
    if (!PlanShotBlock(J,AtRelease,Counter,Hit)) return false;
    if (Counter)
    {
        A[J].Air=1.f/T.Verification.SimulationHz;
        A[J].NormalJump=false;
        A[J].Stride={};
    }
    A[J].BlockPeakS=Hit.PeakS;
    A[J].BlockLiftM=Hit.LiftM;
    PendingBlock=Hit;
    if (Harness)
    {
        const auto& Row=Data[J];
        const FString Label=Counter ? Row.UltimateName : A[J].RearClaw ? TEXT("Rear Claw") :
            Hit.Boosted ? Row.SignatureName : TEXT("ordinary");
        COURT_REPORT(TEXT("BLOCK CALL id=%d actor=%d live=%.5f age=%.5f contact=%.5f late=%d ability=%s"),
            Id,J,Live,Elapsed,Live+Hit.ContactS-Elapsed,int(Hit.Boosted),*Label);
    }
    return true;
}

bool FBlockContact::FitPalm(const FMatch& Game,const FHooper& P,FVector Target,float LateM)
{
    const V2 Side(P.Face.Y,-P.Face.X);
    Left=((V2(Target)-P.P)|Side)>0;
    PalmLean={};
    PalmOffsetM=0;
    if (Game.TeamSize!=3) return true;
    const float Height=float(Target.Z-Palm(Game,P).Z);
    PalmOffsetM=FMath::Clamp(Height,0.f,RimProtection::Extension(Game,Player,P));
    // A rim defender can fold the elbow for a low scoop and reach across
    // the shoulder. Limit both adjustments before checking the untouched arc.
    const float Control=float(FMath::Max(0.,2*RimProtection::Technique(Game,Player)-1.));
    if (Height<0) PalmOffsetM=FMath::Max(Height,-.22f*Control);
    if (Control>0 && !P.TurboExhausted() && !Game.BlockLoad(P))
    {
        PalmLean=V2(Target-Palm(Game,P)).GetClampedToMaxSize(.14*Control);
        PalmOffsetM-=float(.65*PalmLean.SizeSquared());
    }
    return FVector::Distance(Palm(Game,P),Target)<=RimProtection::PalmAllowance(Game,Player)-LateM;
}

FVector FBlockContact::Palm(const FMatch& Game,const FHooper& P) const
{
    const V2 Side(P.Face.Y,-P.Face.X);
    const V2 PalmXY=P.P+P.Face*Game.T.HandOffset+Side*(Left?.15:-.15)+PalmLean;
    // A slightly bent elbow leaves room for the swing on both skeletons.
    return FVector(PalmXY,Game.AirHeight(P)+(P.ForwardRig?2.34:2.20)+PalmOffsetM);
}

bool FMatch::GuideShotBlock()
{
    if (PendingBlock.Player==INDEX_NONE) return false;
    auto& Hit=PendingBlock;
    const auto& Q=A[Hit.Player];
    if (!CanSeeShooter(Q)) { PendingBlock={}; return false; }
    const float U=FMath::Clamp((Elapsed-Hit.StartS)/(Hit.ContactS-Hit.StartS),0.f,1.f);
    const FVector Direct=FMath::Lerp(Hit.From,Hit.Point,U);
    const FVector Guide=Hit.Boosted ? FMath::Lerp(FVector(Ball,Z),Direct,FMath::SmoothStep(0.f,1.f,U)) :
        Direct+FVector(0,0,.16*U*(1-U));
    Ball=V2(Guide);
    Z=Guide.Z;
    if (U<1) return false;
    // The final pose uses this tick's root, including fractional steps.
    Hit.Point=Hit.Palm(*this,Q);
    BlockGap=Hit.Gap;
    if (Harness && !Hit.Counter)
        COURT_REPORT(TEXT("AI BLOCK_HIT actor=%d live=%.5f ordinary=%d"),Hit.Player,Live,
            int(Q.NormalJump && !Q.RearClaw && !Q.Roof && !Q.Chasing));
    Hit.Resolve(*this);
    PendingBlock={};
    return true;
}
