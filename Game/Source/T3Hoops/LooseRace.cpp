#include "LooseRace.h"
#include "Match.h"

namespace LooseRace
{
struct FTuning
{
    float MaxMps=4.2f, MaxTravelM=4.8f;
    float FloorReturn=.55f, FloorGrip=.76f, RollingDecel=3.2f;
    FTuning()
    {
        auto Read=[](const TCHAR* Key,float& V){ GConfig->GetFloat(TEXT("LooseRace"),Key,V,GGameIni); };
        Read(TEXT("MaxMps"),MaxMps);
        Read(TEXT("MaxTravelM"),MaxTravelM);
        Read(TEXT("FloorReturn"),FloorReturn);
        Read(TEXT("FloorGrip"),FloorGrip);
        Read(TEXT("RollingDecel"),RollingDecel);
    }
};

// The visible board is a finite rectangle. The ring is a tube around
// the nearest point on its centreline. Resolve only incoming normal speed.
static void Hardware(const FMatch& M,FVector& V,V2& Ball,float& Z)
{
    const double HoopX=M.Rim(Ball.X<0 ? 1 : 0).X;
    const double GlassX=HoopX+(HoopX>0 ? .45 : -.45);
    const double H=M.T.RimHeight;
    if (FMath::Abs(Ball.X-HoopX)>.65 || FMath::Abs(Ball.Y)>1.1 || Z<H-.3 || Z>H+1.25) return;
    FVector Center(Ball,Z);
    auto Bounce=[&](const FVector& Near,double Radius,double Return)
    {
        const FVector Delta=Center-Near;
        const double D=Delta.Size();
        if (D>=Radius || D<1.e-7) return;
        const FVector Normal=Delta/D;
        const double Into=V|Normal;
        if (Into>=0) return;
        Center+=Normal*(Radius-D);
        V-=Normal*((1.+Return)*Into);
    };
    Bounce(FVector(GlassX,FMath::Clamp(Ball.Y,-.96,.96),FMath::Clamp(double(Z),H-.16,H+1.11)),.12,.72);
    const V2 Hoop(HoopX,0);
    const V2 Radial=(V2(Center)-Hoop).GetSafeNormal();
    if (!Radial.IsNearlyZero()) Bounce(FVector(Hoop+Radial*RimRadius,H),ContactRadius,.62);
    Ball=V2(Center);
    Z=float(Center.Z);
}

bool Advance(const FMatch& M,FPassSpill& Flight,V2& Ball,float& Z,float Dt)
{
    // Bound the distance per collision sample, including long forecast ticks.
    // Away from either basket the analytic floor solver can take the whole step.
    const double Range=FMath::Abs(FMath::Abs(Ball.X)-M.Rim(0).X);
    const bool NearHoop=Range<=.65+FMath::Abs(Flight.Velocity.X)*Dt;
    while (Dt>UE_SMALL_NUMBER)
    {
        const float Step=NearHoop ? FMath::Min(Dt,1.f/180) : Dt;
        // A finisher can land off court while the rebound is still playable.
        // Judge the ball at its own floor contact, independent of the shooter.
        if (Flight.Step(Ball,Z,M.T.FumbleGravity,Step,M.ReboundAvailable ? M.T.Length*.5 : 0.)) return true;
        if (NearHoop) Hardware(M,Flight.Velocity,Ball,Z);
        Dt-=Step;
        if (FMath::Abs(Ball.Y)>M.T.Width*.5 || (!M.ReboundAvailable && FMath::Abs(Ball.X)>M.T.Length*.5))
            return true;
    }
    return false;
}

V2 Pursuit(const FMatch& M)
{
    auto Future=M.Spill;
    V2 Target=M.Ball;
    float Height=M.Z;
    Advance(M,Future,Target,Height,.25f);
    return M.Bound(Target);
}

static void Begin(FMatch& M,FVector Exit,bool Continuing)
{
    if (M.Phase!=EPlay::Loose) return;
    static const FTuning R;
    auto& Flight=M.Spill;
    Flight.Footrace=true;
    Flight.Restitution=FMath::Clamp(R.FloorReturn,0.f,.9f);
    if (!M.LooseMove.IsNone())
    {
        const float Return=M.MoveTiming(M.LooseMove).BounceRestitution;
        if (Return>0) Flight.Restitution=FMath::Min(Return,.9f);
    }
    Flight.Retention=FMath::Clamp(R.FloorGrip,0.f,1.f);
    Flight.RollDecel=FMath::Max(.1f,R.RollingDecel);
    M.LooseVelocityZ=float(Exit.Z);
    if (Continuing)
    {
        // No new impulse. Use the normal floor, boundary and pursuit rules.
        Flight.Velocity=Exit;
        M.ReboundSpot=M.Goal=Pursuit(M);
        return;
    }
    Flight.Velocity=FVector(V2(Exit).GetClampedToMaxSize(R.MaxMps),Exit.Z);

    // Limit energy at release. Never turn a ball away from a boundary.
    auto Copy=Flight;
    V2 End=M.Ball;
    float Height=M.Z;
    Copy.Step(End,Height,M.T.FumbleGravity,6.f);
    const double Distance=V2::Distance(End,M.Ball);
    if (Distance>R.MaxTravelM)
        Flight.Velocity=FVector(V2(Flight.Velocity)*(R.MaxTravelM/Distance),Exit.Z);
    Copy=Flight;
    End=M.Ball;
    Height=M.Z;
    Advance(M,Copy,End,Height,M.Duration);
    M.ReboundSpot=M.Goal=M.Bound(End);
}
void ContinueFlight(FMatch& M,FVector Velocity) { Begin(M,Velocity,true); }
void Launch(FMatch& M,FVector Exit) { Begin(M,Exit,false); }
}
