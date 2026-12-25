#pragma once
#include "CoreMinimal.h"

// Camera-space metres. Moving up by L and back by K*L leaves pitch and lens fixed.
struct FCourtHeadroom
{
    float Top = .16f, HudTop = .27f, CountdownTop = .37f, LookAheadS = .42f, RiseOmega = 17.f, ReturnOmega = 8.f, BackRatio = 1.f;
    double Lift = 0, Velocity = 0;
    void Read(const FString& ArenaSection);
    void Advance(double Target, double Dt);
};

struct FCourtProjection
{
    FVector Eye, Forward, Up;
    double TanX, TanY, Countdown = 0;
    FCourtProjection(FVector InEye, double Pitch, double Fov, double Aspect)
        : Eye(InEye), TanX(FMath::Tan(FMath::DegreesToRadians(Fov*.5))), TanY(TanX/Aspect)
    {
        const double A = FMath::DegreesToRadians(Pitch);
        Forward = FVector(0, -FMath::Cos(A), -FMath::Sin(A));
        Up = FVector(0, Forward.Z, -Forward.Y);
    }
    double Margin(FVector Point, const FCourtHeadroom& H) const
    {
        // Reserve the taller roster panels outside the central scoreboard.
        const double X = FMath::Abs(Point.X-Eye.X)/(2*TanX*FMath::Max(.01, (Point-Eye)|Forward));
        const double Normal = FMath::Lerp(double(H.Top), double(H.HudTop), FMath::SmoothStep(.11, .20, X));
        // The countdown tag reaches 370 px at 1920 wide. Cover its entry and
        // leave extra width for a player crossing behind it during a pullback.
        const double Clock = FMath::Lerp(double(H.CountdownTop), double(H.HudTop), FMath::SmoothStep(.12, .20, X));
        const double MarginY = FMath::Lerp(Normal, Clock, Countdown);
        return FMath::Clamp(MarginY*FMath::Max(1., TanX/TanY*9./16.), .12, .46);
    }
    double Required(FVector Point, const FCourtHeadroom& H) const
    {
        const FVector D = Point-Eye;
        const double Slope = (1-2*Margin(Point,H))*TanY;
        // (up - L) / (depth + K*L) <= slope.
        return FMath::Max(0., ((D|Up)-Slope*(D|Forward))/(1+H.BackRatio*Slope));
    }
    FVector Position(const FCourtHeadroom& H) const { return Eye+(Up-Forward*double(H.BackRatio))*H.Lift; }
    double ScreenY(FVector Point, const FCourtHeadroom& H) const
    {
        const FVector D = Point-Position(H);
        return .5-(D|Up)/(2*TanY*FMath::Max(.01,D|Forward));
    }
};
