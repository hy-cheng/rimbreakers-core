#pragma once
#include "CoreMinimal.h"

// Local joint speeds (deg/s) and chest-relative endpoint speeds (cm/s).
// Generous envelopes for quick reaches and throws, not target playback
// rates. For jump shot reference see Okazaki & Rodacki 2012,
// https://pmc.ncbi.nlm.nih.gov/articles/PMC3737873/ .
namespace ArmRate
{
constexpr double Degrees[]={480.,900.,1260.,1440.};
constexpr double Speed[]={240.,720.,1200.};

struct FChain
{
    FTransform Joint[4]; // clavicle, upper arm, forearm, wrist
    void Blend(const FChain& A,const FChain& B,double T)
    {
        for (int J=0;J<4;++J)
        {
            Joint[J].Blend(A.Joint[J],B.Joint[J],T);
            Joint[J].SetRotation(FQuat::Slerp(A.Joint[J].GetRotation(),B.Joint[J].GetRotation(),T).GetNormalized());
        }
    }
    void Points(FVector* Out) const
    {
        auto Bone=Joint[0];
        for (int J=0;J<3;++J)
        {
            Bone=Joint[J+1]*Bone;
            Out[J]=Bone.GetLocation();
        }
    }
};

struct FChange
{
    FVector V[7]{}; // three endpoints, then four local angular velocities
    double Ratio=0, PeakDegrees=0;
    FChange() { for (auto& Axis:V) Axis=FVector::ZeroVector; }
    FChange(const FChain& A,const FChain& B,double Dt)
    {
        FVector From[3], To[3];
        A.Points(From);
        B.Points(To);
        for (int J=0;J<3;++J)
        {
            V[J]=(To[J]-From[J])/Dt;
            Ratio=FMath::Max(Ratio,V[J].Size()/Speed[J]);
        }
        for (int J=0;J<4;++J)
        {
            FQuat Turn=B.Joint[J].GetRotation()*A.Joint[J].GetRotation().Inverse();
            if (Turn.W<0) Turn=Turn*(-1.);
            V[3+J]=Turn.ToRotationVector()*(180./UE_DOUBLE_PI/Dt);
            const double Rate=V[3+J].Size();
            PeakDegrees=FMath::Max(PeakDegrees,Rate);
            Ratio=FMath::Max(Ratio,Rate/Degrees[J]);
        }
    }
    static bool Flip(FVector A,FVector B,int J)
    {
        const double Floor=(J<3 ? Speed[J] : Degrees[J-3])*.30;
        return A.SizeSquared()>Floor*Floor && B.SizeSquared()>Floor*Floor &&
            (A|B)<-.75*A.Size()*B.Size();
    }
};

struct FHistory
{
    FChain Pose;
    double EaseLeft=0;
    FVector Velocity[7]{};
    bool Valid=false;

    void Follow(const FHistory& Prev,const FChain& Goal,double Dt,bool Enter,bool Contact=false)
    {
        Valid=true;
        // A solved ball contact is a hard constraint. Seed the recovery
        // from this exact arm, never from the pre-contact animation.
        if (Contact || !Prev.Valid)
        {
            EaseLeft=0;
            Pose=Goal;
            for (auto& V:Velocity) V=FVector::ZeroVector;
            return;
        }
        if (Dt<=UE_SMALL_NUMBER) { *this=Prev; return; }
        // A cut eases into the destination. Continuous, in-budget motion
        // keeps its exact landmarks. Limit the whole chain with one fraction
        // so a wrist never detaches while its elbow catches up.
        const FChange Want(Prev.Pose,Goal,Dt);
        const double Remaining=Enter ? .05 : Prev.EaseLeft;
        EaseLeft=FMath::Max(0.,Remaining-Dt);
        double Alpha=Remaining>Dt ? Dt/Remaining : 1.;
        Alpha=FMath::Min(Alpha,1./FMath::Max(1.,Want.Ratio));
        bool Reverse=false;
        for (int J=0;J<7;++J)
            Reverse|=FChange::Flip(Prev.Velocity[J],Want.V[J],J);
        if (Reverse) Alpha*=.22;
        // Endpoint travel is nonlinear under rotations. Check the actual
        // blended chain and shrink the step until all budgets are met.
        Pose=Goal;
        if (Alpha<1.)
        {
            for (int Pass=0;Pass<6;++Pass)
            {
                Pose.Blend(Prev.Pose,Goal,Alpha);
                const double Limit=FChange(Prev.Pose,Pose,Dt).Ratio;
                if (Limit<=(Reverse?.28:1.000001)) break;
                Alpha*=(Reverse?.26:.98)/Limit;
                if (Pass==5) Pose=Prev.Pose;
            }
        }
        const FChange Result(Prev.Pose,Pose,Dt);
        for (int J=0;J<7;++J) Velocity[J]=Result.V[J];
    }
};

// Independent observer. A flicker requires two fast reversals in 80 ms.
// An isolated change of direction (for example a crossover) is legal.
struct FProbe
{
    FChain Last;
    FVector Prior[7]{};
    double Since[7]={1,1,1,1,1,1,1};
    bool Valid=false;
    int Observe(const FChain& Sample,double Dt,FChange& Delta)
    {
        if (!Valid || Dt<=UE_SMALL_NUMBER || Dt>.10)
        {
            *this=FProbe{};
            Delta=FChange{};
            for (auto& Axis:Prior) Axis=FVector::ZeroVector;
            Last=Sample;
            Valid=true;
            return 0;
        }
        Delta=FChange(Last,Sample,Dt);
        Last=Sample;
        bool Flicker=false;
        for (int J=0;J<7;++J)
        {
            Since[J]+=Dt;
            if (FChange::Flip(Prior[J],Delta.V[J],J))
            {
                Flicker|=Since[J]<=.08001;
                Since[J]=0;
            }
            Prior[J]=Delta.V[J];
        }
        return (Delta.Ratio>1.005 ? 1 : 0) | (Flicker ? 2 : 0);
    }
};
}
