#include "SolsticeSection.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"

ASolsticeSection::ASolsticeSection()
{
    auto *Batch = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Section"));
    Batch->SetMobility(EComponentMobility::Static);
    Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetRootComponent(Batch);
}
