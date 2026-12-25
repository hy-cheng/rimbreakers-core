#pragma once

#include "CoreMinimal.h"

struct FMatch;
struct FHooper;

// Metres in match space. Zero elapsed loose time is the contact marker,
// including all renders during hit stop.
struct FBlockContact
{
    int32 Player=INDEX_NONE;
    FVector Point=FVector::ZeroVector;
    FVector Swing=FVector::ZeroVector;
    bool Left=false;
    bool Boosted=false, Counter=false, Pop=false;
    FVector ExitTangent(const FVector& Travel) const;
    float ClosingMps=0, PeakS=0, LiftM=0;
    float PalmOffsetM=0;
    FVector2D PalmLean{};
    FVector2D Feet=FVector2D::ZeroVector;

    float ContactS=0, StartS=0, Gap=0;
    FVector From=FVector::ZeroVector;
    FVector Palm(const FMatch& Game,const FHooper& P) const;
    bool FitPalm(const FMatch& Game,const FHooper& P,FVector Target,float LateM=0);

    bool Sweep(const FMatch& Game,int32 I,FVector Before,FVector After);
    void Resolve(FMatch& Game) const;
    bool Active(const FMatch& Game) const;
};

// Component-space centimetres. Lengths from the Guard and Forward reference
// skeletons are also checked against loaded meshes by T3.Block.Contact.
struct FBlockPose
{
    static constexpr double ToeOff=11.; // flat foot to full extension (cm)
    FVector Target=FVector::ZeroVector;
    FQuat Lean=FQuat::Identity;
    float Weight=0;
    bool Left=false;
    static FBlockPose Sample(const FMatch& Game,int32 I,const FTransform& Component);
    static FQuat Incline(FVector ToBall);
    static double Margin(bool Forward,bool Left,FVector LocalCm);
    void Arm(FTransform& Clavicle,FTransform& Upper,FTransform& Elbow,
             FTransform& Wrist,FTransform& Palm) const;
};
