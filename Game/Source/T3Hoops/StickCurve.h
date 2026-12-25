#pragma once
#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"

// Analog move stick to locomotion speed (r13, studio head). Radial dead zone, rescaled so the
// edge of the dead zone is a standstill and full deflection is full speed, with a gentle curve
// so a light push walks. Speed only: intent checks keep reading the stick deflection itself.
// Data: DefaultGame.ini [StickCurve] DeadZone, Exponent.
struct FStickCurve
{
    float DeadZone=.2f;
    float Exponent=1.3f;

    // Fraction of full speed for a stick deflection (0..1, already radial).
    float Speed(float Deflection) const
    {
        if (Deflection<=DeadZone || DeadZone>=1.f) return 0.f;
        const float Live=FMath::Clamp((Deflection-DeadZone)/(1.f-DeadZone),0.f,1.f);
        return FMath::Pow(Live,FMath::Max(Exponent,.01f));
    }
    // Same direction, curved magnitude.
    FVector2D Shape(FVector2D Stick) const
    {
        const double Size=Stick.Size();
        return Size>UE_SMALL_NUMBER ? Stick/Size*Speed(float(FMath::Min(Size,1.))) : FVector2D::ZeroVector;
    }
    static const FStickCurve& Get()
    {
        static const FStickCurve Curve=[]{
            FStickCurve C;
            if (GConfig)
            {
                GConfig->GetFloat(TEXT("StickCurve"),TEXT("DeadZone"),C.DeadZone,GGameIni);
                GConfig->GetFloat(TEXT("StickCurve"),TEXT("Exponent"),C.Exponent,GGameIni);
            }
            C.DeadZone=FMath::Clamp(C.DeadZone,0.f,.9f);
            return C;
        }();
        return Curve;
    }
};
