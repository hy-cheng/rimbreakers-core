#include "StealPulse.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

void StealPulse::Prepare(FPool& Pool,AActor* Arena,UStaticMesh* Sphere)
{
    auto* Lens=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Hoops/M_StealPulse.M_StealPulse"));
    if (!ensure(Lens && Sphere) || !Pool.IsEmpty()) return;
    for (int N=0;N<Count;++N)
    {
        auto* Shell=NewObject<UStaticMeshComponent>(Arena);
        Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shell->SetCastShadow(false);
        Shell->SetStaticMesh(Sphere);
        Shell->SetVisibility(false);
        Shell->CreateDynamicMaterialInstance(0,Lens);
        Shell->RegisterComponent();
        Pool.Add(Shell);
    }
}

void StealPulse::Hide(FPool& Pool)
{
    for (auto& Shell:Pool)
        if (Shell->IsVisible()) Shell->SetVisibility(false);
}

void StealPulse::Present(FPool& Pool,const FMatch& M,FVector Palm,FLinearColor Tint)
{
    if (!Active(M)) return Hide(Pool);
    const float Beat=M.Data[M.Stopper].CinemaBeatWallS;
    for (int N=0;N<Pool.Num();++N)
    {
        auto* Shell=Pool[N].Get();
        const auto Wave=Sample(N,Beat,M.StopLeft,FVector(M.StopBall,M.StopZ),Palm);
        Shell->SetVisibility(Wave.Pressure>0);
        if (Wave.Pressure<=0) continue;
        Shell->SetWorldTransform(Wave.World);
        auto* Lens=CastChecked<UMaterialInstanceDynamic>(Shell->GetMaterial(0));
        // A pale core keeps the orange home rim legible against varnished wood.
        Lens->SetVectorParameterValue("Tint",Tint*5.f+FLinearColor(1.35f,1.35f,1.35f,0));
        Lens->SetScalarParameterValue("Pressure",Wave.Pressure);
    }
}
