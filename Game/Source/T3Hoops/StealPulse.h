#pragma once
#include "Match.h"

class UStaticMeshComponent;
class UStaticMesh;
class AActor;

namespace StealPulse
{
    constexpr int Count=4;

    inline bool Enabled(int Size,const FString& Kind)
    {
        return Size==3 && (Kind=="FacingSnatch" || Kind=="LaneCutOutlet" || Kind=="CageStrip");
    }

    inline bool Active(const FMatch& M)
    {
        return M.StopLeft>0 && M.IsPlayer(M.Stopper) && M.Phase!=EPlay::Final &&
            Enabled(M.TeamSize,M.Data[M.Stopper].UltimatePrimary);
    }

    // All in-play canvas strokes including rings go through this gate.
    struct FCanvasLines
    {
        bool Suppressed;
        explicit FCanvasLines(const FMatch& M) : Suppressed(M.TeamSize==3 &&
            (M.Phase==EPlay::Tell || M.Ultimate || M.StopLeft>0)) {}
        template<class F> void Draw(F&& Stroke) const
        {
            if (!Suppressed) Stroke();
        }
    };

    struct FShell
    {
        FTransform World=FTransform::Identity;
        float Pressure=0;
    };

    // Sample the same wall clock as the hand transfer. The last shell trails the
    // catch by a few frames and vanishes before Soraia starts her outlet.
    inline FShell Sample(int Index,float Beat,float Left,FVector Source,FVector Palm)
    {
        const float Age=Beat-Left;
        const float Span=FMath::Min(.55f,Beat*.595f);
        if (Left<=0 || Age<0 || Age>=Span) return {};
        const float Delay=.105f*Index;
        const float T=(Age/Span-Delay)/(1.f-.315f);
        if (T<=0 || T>=1) return {};
        const float Travel=FMath::SmoothStep(0.f,1.f,T);
        const FVector Axis=(Palm-Source).GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
        const FVector Center=FMath::Lerp(Source,Palm,Travel);
        // Keep the trailing rims clear of the ball at broadcast distance.
        const float Diameter=(1.f-.045f*Index)*FMath::Lerp(1.34f,.34f,Travel);
        const float Fade=FMath::SmoothStep(0.f,.14f,T)*(1.f-FMath::SmoothStep(.65f,1.f,T));
        return {FTransform(FRotationMatrix::MakeFromX(Axis).ToQuat(),Center*100.,
                    FVector(Diameter*.39f,Diameter,Diameter)), Fade*(1.45f-.14f*Index)};
    }

    using FPool=TArray<TObjectPtr<UStaticMeshComponent>>;
    void Prepare(FPool& Pool,AActor* Arena,UStaticMesh* Sphere);
    void Hide(FPool& Pool);
    void Present(FPool& Pool,const FMatch& M,FVector Palm,FLinearColor Tint);
}
