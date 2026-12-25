#pragma once
#include "DunkFlight.h"

class UStaticMeshComponent;
class AActor;
class UStaticMesh;

namespace TakeoffRipple
{
    constexpr double Duration=.413;
    inline double Age(const FMatch& M)
    {
        if (M.TeamSize!=3 || !M.Ultimate || M.Phase!=EPlay::Dunk || !M.IsPlayer(M.Owner) ||
            !M.IsPlayer(M.Caller) || !FMatch::UltimateDunks(M.Data[M.Caller].UltimatePrimary)) return -1;
        return M.Elapsed-DunkFlight::Path(M).Takeoff;
    }
    inline double Radius(double T) { return .32+1.06*T*(2.-T); }
    using FPool=TArray<TObjectPtr<UStaticMeshComponent>>;
    void Prepare(FPool& Pool,AActor* Arena,UStaticMesh* Sphere);
    void Present(FPool& Pool,const FMatch& M,FVector Ball,FLinearColor Tint,float Swish,FVector Rim);
}
