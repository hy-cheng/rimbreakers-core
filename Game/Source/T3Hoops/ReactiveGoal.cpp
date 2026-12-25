#include "Hoops.h"
#include "CourtEcho.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

void ACourtHUD::InstallGoals()
{
    auto* Presentation=NewObject<UCourtEcho>(Arena);
    Presentation->RegisterComponent();
    Presentation->BindVenue();
    USkeletalMesh *Rig = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Hoops/Goal/SK_Hoop.SK_Hoop"));
    if (!Rig)
        return;
    Rock.Read();
    GConfig->GetFloat(TEXT("Basket"), TEXT("MonsterPowerM"), MonsterPowerM, GGameIni);
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        UStaticMesh *Asset = It->GetStaticMeshComponent()->GetStaticMesh();
        if (Asset && (Asset->GetFName() == "Goal" || Asset->GetFName() == "RimNet"))
            It->SetActorHiddenInGame(true);
    }
    for (int I : {0, 1})
    {
        auto *Goal = NewObject<UPoseableMeshComponent>(Arena);
        Goal->SetSkinnedAssetAndUpdate(Rig);
        Goal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Goal->SetWorldLocationAndRotation(FVector(M.Rim(I), 0) * 100, FRotator(0, I ? 180 : 0, 0));
        Goal->SetBoundsScale(1.3f);
        Goal->RegisterComponent();
        Goals.Add(Goal);
        // The moving net cannot use the baked illumination of the static backboard.
        auto *Fill = NewObject<UPointLightComponent>(Arena);
        Fill->SetMobility(EComponentMobility::Movable);
        Fill->SetCastShadows(false);
        Fill->SetWorldLocation(FVector(M.Rim(I) + V2(I ? 1.1 : -1.1, 1.0), 3.65) * 100);
        Fill->SetAttenuationRadius(320);
        Fill->SetIntensity(2200);
        Fill->RegisterComponent();
    }
    for(FString Part:{TEXT("Support"),TEXT("Frame"),TEXT("RimDrop"),TEXT("RimBent"),TEXT("Replacement")})
    {
        auto* C=NewObject<UPoseableMeshComponent>(Arena);
        C->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr,*(TEXT("/Game/Hoops/Goal/SK_")+Part+TEXT(".SK_")+Part)));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetVisibility(false); C->RegisterComponent(); RigParts.Add(C);
    }
    for(int K=0;K<76;++K)
    {
        FString Part=K<72 ? FString::Printf(TEXT("SM_Shard_%02d"),K) : K<74 ? TEXT("SM_Winch") : TEXT("SM_Cable");
        auto* C=NewObject<UStaticMeshComponent>(Arena);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/Hoops/Goal/")+Part+TEXT(".")+Part)));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetVisibility(false); C->RegisterComponent(); Debris.Add(C);
    }
    for (int K = 0; K < 14; ++K)
    {
        auto *Speck = Shape(1, {}, FVector(.025), FColor(224, 190, 143));
        Speck->SetVisibility(false);
        Speck->SetCastShadow(false);
        Dust.Add(Speck);
    }
}

void ACourtHUD::AnimateGoal(float Dt)
{
    RepairGoal();
    if (GoalAge < 0 || !Goals.IsValidIndex(GoalSide))
        return;
    auto *Mesh = Goals[GoalSide].Get();
    const auto &Ref = Mesh->GetSkinnedAsset()->GetRefSkeleton();
    GoalAge += Dt;
    // Analytic underdamped response, in radians, evaluated from the original bind pose each frame.
    auto Spring = [](double T, double Load, double Degrees, double K, double Drag) {
        if (T <= 0)
            return 0.;
        double A = FMath::DegreesToRadians(Degrees);
        if (T < Load)
            return A * FMath::SmoothStep(0., Load, T);
        T -= Load;
        double B = Drag * .5, W = FMath::Sqrt(K - B * B);
        return A * FMath::Exp(-B * T) * (FMath::Cos(W * T) + B / W * FMath::Sin(W * T));
    };
    const float Settle=DunkHit && !Monster ? FMath::Max(1.4f,(Rock.Release<0 ? GoalAge : Rock.Release)+Rock.SettleS()+.2f) : 1.4f;
    double Return = 1 - FMath::SmoothStep(Settle-.2f, Settle, GoalAge);
    auto Rotate = [&](FName Name, FVector Axis, double Angle) {
        int Bone = Ref.FindBoneIndex(Name);
        if (Bone == INDEX_NONE)
            return;
        FQuat Rest = FQuat::Identity;
        for (int B = Bone; B != INDEX_NONE; B = Ref.GetParentIndex(B))
            Rest = Ref.GetRefBonePose()[B].GetRotation() * Rest;
        auto Local = Ref.GetRefBonePose()[Bone];
        Local.SetRotation(Local.GetRotation() * FQuat(Rest.UnrotateVector(Axis), Return * Angle));
        Mesh->BoneSpaceTransforms[Bone] = Local;
    };
    if (DunkHit && Rock.Release<0 && GoalAge>=Rock.LoadS && !Mix.Hanging[Rock.Player])
        Rock.Release=GoalAge;
    const double Drop = DunkHit ? Rock.Down(GoalAge) : 0;
    const double Scale = !DunkHit ? 0 : Rock.Poster ? 1.5 : Rock.Big ? 1. : .55;
    const double Delay=FMath::Max(0.,double(GoalAge)-.05);
    const double Wobble=Scale*exp(-Rock.Damping*Delay)*sin(2*PI*Rock.Hz*.78*Delay);
    Rotate("Arm",FVector::RightVector,Monster ? Spring(GoalAge,.167,5.6,288,6.7)
        : FMath::DegreesToRadians(-Rock.SupportDeg*Wobble));
    Rotate("Rim_Hinge",FVector::RightVector,-FMath::Asin(Drop/62.5));
    Rotate("Backboard",FVector::RightVector,FMath::DegreesToRadians(Rock.BoardDeg*Wobble));
    for (int N = 0; N < 12; ++N)
    {
        double A = N * PI / 6;
        FVector Axis(-sin(A), -cos(A), 0);
        for (int J = 0; J < 5; ++J)
        {
            double Wave = Spring(GoalAge - J * .032, .085, J ? 13 : 21, 390, 11);
            const double Since=FMath::Max(0.,double(GoalAge)-J*.026);
            Wave+=FMath::DegreesToRadians(Scale*Rock.NetDeg*.42)*cos(A)*exp(-Rock.Damping*Since)*sin(2*PI*4.3*Since);
            Rotate(FName(*FString::Printf(TEXT("Net_%02d_%d"), N, J)), Axis, Wave);
        }
    }
    Mesh->MarkRefreshTransformDirty();
    Mesh->RefreshBoneTransforms();
    for (int K = 0; K < Dust.Num(); ++K)
    {
        float U = GoalAge / .65f;
        Dust[K]->SetVisibility(Monster && U < 1);
        if (!Monster || U >= 1)
            continue;
        V2 Offset = V2(1, 0).GetRotated(360. * K / Dust.Num()) * (.08 + U * .6);
        Offset.X += GoalSide ? -2.95 : 2.95;
        Dust[K]->SetWorldLocation(FVector(M.Rim(GoalSide) + Offset, 2.45 + .2 * U - U * U) * 100);
        Dust[K]->SetWorldScale3D(FVector(.035 * (1 - U)));
    }
    if (GoalAge >= Settle)
        GoalAge = -1;
}

void ACourtHUD::RepairGoal()
{
    // A long frame can span repair completion. Simulation clears BrokenEnd
    // before the next pose, so restore visibility from current state on both ends.
    if (Goals.Num()!=2 || RigParts.Num()!=5) return;
    for (int GoalIndex=0; GoalIndex<2; ++GoalIndex)
        if (GoalIndex!=M.BrokenEnd && !Goals[GoalIndex]->IsVisible())
        {
            Goals[GoalIndex]->SetVisibility(true);
            for (auto& C:RigParts) C->SetVisibility(false);
            for (auto& C:Debris) C->SetVisibility(false);
        }
    if (M.BrokenEnd<0) return;
    auto* Whole=Goals[M.BrokenEnd].Get();
    float T=1.8f-M.Repair;
    bool Show=T>=.12f && M.Repair>0;
    Whole->SetVisibility(!Show);
    if(!Show)
    {
        for(auto& C:RigParts) C->SetVisibility(false);
        for(auto& C:Debris) C->SetVisibility(false);
        if(!M.Repair) M.BrokenEnd=-1;
        return;
    }
    static const FVector Starts[]={
#include "ShardLayout.inl"
    };
    static const FVector Track[]={
#include "Winch.inl"
    };
    float Frame=T*30;
    int J=FMath::Clamp(int(Frame),0,int(UE_ARRAY_COUNT(Track))-2);
    FVector Lift=FMath::Lerp(Track[J],Track[J+1],Frame-J);
    FTransform Base=Whole->GetComponentTransform();
    auto Place=[&](USceneComponent* C,bool Visible,FVector At,FQuat Rotation=FQuat::Identity){
        C->SetVisibility(Visible);
        if(Visible) C->SetWorldLocationAndRotation(Base.TransformPosition(At),Base.GetRotation()*Rotation);
    };
    Place(RigParts[0],true,{});
    Place(RigParts[1],T<.9,{0,0,-45});
    Place(RigParts[4],true,{Lift.X,0,Lift.Y});
    double AgeS=T-.12, U=FMath::Min(1.,AgeS/.33);
    FQuat Spin=FRotator(108*U,0,0).Quaternion();
    FVector At=FVector(-100*FMath::Min(.56,AgeS),0,305-255*U*U+35*FMath::Abs(sin(12*FMath::Max(0.,AgeS-.33)))*exp(-6*FMath::Max(0.,AgeS-.33)))-Spin.RotateVector(FVector(0,0,305));
    Place(RigParts[2],AgeS<.33,At,Spin);
    Place(RigParts[3],AgeS>=.33 && T<1.45,At,Spin);
    for(int K=0;K<72;++K)
    {
        FVector V=Starts[K]-FVector(41,0,310);
        // Spread along the court as well as across the backboard plane.
        const double Flight=.29+(K*17%41)*.001;
        const double S=FMath::Min(AgeS,Flight);
        FVector X=Starts[K]+(V.GetSafeNormal()*(160+K*53%250)+FVector(-60-K*97%540,0,45))*S;
        const double Bounce=FMath::Max(0.,AgeS-Flight);
        X.Z=FMath::Lerp(X.Z,2.,FMath::Square(S/Flight))+32*FMath::Abs(sin(24*Bounce))*exp(-9*Bounce);
        Place(Debris[K],T<1.05+.01*(K%40),X,FRotator(K*24*S,K*17*S,0).Quaternion());
    }
    for(int K=72;K<76;++K)
    {
        Place(Debris[K],true,{41+Lift.X,K%2?72.:-72.,Lift.Z});
        if(K>=74) Debris[K]->SetWorldScale3D({1,1,900-Lift.Z});
    }
}
