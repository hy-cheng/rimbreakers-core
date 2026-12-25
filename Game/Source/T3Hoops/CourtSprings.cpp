#include "Hoops.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace
{
struct FHairResponse
{
    double K, Damping, Drive, Upper, Lower;
};

FHairResponse ResponseFor(FName Id)
{
    if(Id=="val_kovacs") return {145,.87,.0075,.063,.042};
    if(Id=="camille_laurent") return {155,.91,.006,.055,.032};
    if(Id=="soraia_vance") return {126,.84,.008,.073,.046};
    if(Id=="ji_yeon_park") return {150,.88,.007,.061,.038};
    if(Id=="sina_taufa") return {185,.84,.007,.065,.034};
    if(Id=="freya_lindqvist") return {165,.90,.006,.055,.032};
    return {};
}

struct FHairCapsule
{
    FVector A,B;
    double Radius;

    // Move a pivot onto the capsule tangent plane without extending the parent link.
    bool Project(const FVector& Origin, FVector& Point) const
    {
        const FVector Delta=Point-FMath::ClosestPointOnSegment(Point,A,B);
        const double Distance=Delta.Size();
        if(Distance>=Radius-.001) return false;
        const FVector N=Distance>1.e-6 ? Delta/Distance : FVector::ForwardVector;
        const FVector Link=Point-Origin;
        const double Length=Link.Size();
        const double H=Link|N;
        const double NewH=FMath::Clamp(H+Radius-Distance,-Length,Length);
        FVector T=Link-H*N;
        if(!T.Normalize())
        {
            FVector Other;
            N.FindBestAxisVectors(T,Other);
        }
        Point=Origin+NewH*N+FMath::Sqrt(FMath::Max(0.,Length*Length-NewH*NewH))*T;
        return true;
    }
};
}

double ACourtHUD::SpringPose(int I,float Dt,bool Legacy)
{
    auto* Body=Players[I].Get();
    const auto& P=M.A[I];
    const V2 Local(P.Velocity|V2(-P.Face.Y,P.Face.X),P.Velocity|P.Face);
    const FName Id=M.Data[I].Id;
    const auto HairTune=ResponseFor(Id);
    const bool Tuned=!Legacy && HairTune.K>0;
    auto Spring=[&](V2& Angle,V2& Velocity,V2 Target,double K,double Damping)
    {
        for(float Left=FMath::Min(.1f,Dt);Left>0 && !M.Paused;)
        {
            const double H=FMath::Min(1.f/120,Left);
            Velocity+=((Target-Angle)*K-Velocity*(2*Damping*FMath::Sqrt(K)))*H;
            Angle+=Velocity*H;
            Left-=H;
        }
    };
    if(Id=="freya_lindqvist")
    {
        const V2 Target=V2(-Local.X,FMath::Max(0.,Local.Y)).GetClampedToMaxSize(9.);
        Spring(Coat[I],CoatV[I],Target*(Tuned?.095:.10),Tuned?115:92,Tuned?.88:.725);
        if(Tuned)
        {
            Coat[I]=Coat[I].GetClampedToMaxSize(.86);
            if(Coat[I].Y<0) Coat[I].Y=CoatV[I].Y=0;
        }
        Body->SetMorphTarget("CoatSwing",Coat[I].Y);
        Body->SetMorphTarget("CoatSide",Coat[I].X);
    }
    if(Id=="nour_el_sayed")
    {
        // Nour has no follower bones. Both ear layers share one rest-position mask.
        // Reuse the per-player garment state with a world-space offset in centimetres.
        const FVector Tilt=Body->GetSocketLocation("head")-Body->GetSocketLocation("spine_05");
        const V2 Target=(-P.Velocity*.075-V2(Tilt.X,Tilt.Y)*.025).GetClampedToMaxSize(.8);
        if(!Legacy)
        {
            Spring(Coat[I],CoatV[I],Target,195,.80);
            Coat[I]=Coat[I].GetClampedToMaxSize(.85);
        }
        Body->SetVectorParameterValueOnMaterials("EarOffset",Legacy?FVector::ZeroVector:FVector(Coat[I],0));
    }
    if(!Hair[I]) return 0;
    double Worst=0;
    auto* F=Hair[I].Get();
    F->SetWorldTransform(HeadBind[I].Inverse()*Body->GetSocketTransform("head"));
    const auto& Ref=F->GetSkinnedAsset()->GetRefSkeleton();
    const FTransform ToHair=F->GetComponentTransform().Inverse();
    auto Socket=[&](FName Name){return ToHair.TransformPosition(Body->GetSocketLocation(Name));};
    const double Scale=HeadBind[I].GetTranslation().Z/164.;
    const FVector Head=HeadBind[I].GetTranslation();
    const FHairCapsule Caps[]={
        {Head,Head+FVector(0,0,13*Scale),7.5*Scale},
        {Socket("upperarm_l"),Socket("upperarm_r"),6.2*Scale},
        {Socket("spine_01"),Socket("spine_05"),10.*Scale}
    };
    TArray<FTransform,TInlineAllocator<64>> FK;
    FK.Reserve(Ref.GetNum());
    TArray<FTransform,TInlineAllocator<64>> Reference;
    Reference.Reserve(Ref.GetNum());
    const V2 Drive=Local.GetClampedToMaxSize(9.)*(Tuned?HairTune.Drive:.006);
    for(int B=0;B<Ref.GetNum();++B)
    {
        const int Parent=Ref.GetParentIndex(B);
        FTransform Bone=Ref.GetRefBonePose()[B];
        Reference.Add(Parent<0?Bone:Bone*Reference[Parent]);
        if(Parent<0 || Ref.GetBoneName(B)=="head")
        {
            FK.Add(Parent<0?Bone:Bone*FK[Parent]);
            continue;
        }
        V2& Angle=SpringAngle[I][B];
        V2& Velocity=SpringVelocity[I][B];
        Spring(Angle,Velocity,Drive+SpringAngle[I][Parent]*(Tuned?.22:.32),
               Tuned?HairTune.K:132+(B%5)*11,Tuned?HairTune.Damping:.725);
        // Bind height avoids switching limits mid-swing. Keep the legacy path for replay.
        const double Z=Tuned ? Reference.Last().GetTranslation().Z :
            F->GetBoneLocationByName(Ref.GetBoneName(B),EBoneSpaces::ComponentSpace).Z;
        const double Limit=Z<155?(Tuned?HairTune.Lower:.025):(Tuned?HairTune.Upper:.064);
        Angle=Angle.GetClampedToMaxSize(Limit);
        if(Tuned && Angle.SizeSquared()>=Limit*Limit-1.e-10)
            Velocity-=Angle*(FMath::Max(0.,Angle|Velocity)/(Limit*Limit));
        Bone.SetRotation(Bone.GetRotation()*FQuat(FVector::RightVector,Angle.X)*FQuat(FVector::UpVector,Angle.Y));
        if(Tuned && Ref.GetBoneName(Parent)!="head")
        {
            const FTransform& Base=FK[Parent];
            FVector Point=Base.TransformPosition(Bone.GetTranslation());
            for(int Pass=0;Pass<8;++Pass)
            {
                bool Changed=false;
                for(const auto& C:Caps) Changed|=C.Project(Base.GetTranslation(),Point);
                if(!Changed) break;
            }
            Bone.SetTranslation(Base.InverseTransformPosition(Point));
        }
        FK.Add(Bone*FK[Parent]);
        F->BoneSpaceTransforms[B]=Bone;
#if WITH_EDITOR
        if(SpringFrame>0 && Ref.GetBoneName(Parent)!="head")
        {
            const FVector Pivot=FK.Last().GetTranslation();
            for(const auto& C:Caps)
                Worst=FMath::Max(Worst,C.Radius-FVector::Dist(Pivot,FMath::ClosestPointOnSegment(Pivot,C.A,C.B)));
        }
#endif
    }
    F->MarkRefreshTransformDirty();
    F->RefreshBoneTransforms();
    return Worst;
}
