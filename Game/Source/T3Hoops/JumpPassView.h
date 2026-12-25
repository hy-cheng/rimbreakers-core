#pragma once

#include "Match.h"

// E02 (K029 f328-352) supplies the two-hand pass, mirrored for the
// delivering hand. K173 (f41-86) supplies only the airborne lower body.
// The motor owns position, lift, release and the actual flight of the ball.
namespace JumpPassView
{
inline constexpr float EndS=.60f;
inline constexpr float ReleaseFrame=9.f;

struct FSample
{
    float PassS, LegsS, AirWeight, Look;
    bool Left;
    FName Socket() const { return Left ? "ball_socket_l" : "ball_socket_r"; }
};

inline FSample Sample(const FHooper& P,float ReleaseS,float ChestLimit)
{
    const float Age=FMath::Clamp(P.JumpPassAge,0.f,EndS);
    const float Release=FMath::Clamp(ReleaseS,.001f,EndS-.001f);
    const float Wind=FMath::Min(Age/Release,1.f);
    const float After=FMath::Max(0.f,Age-Release)/(EndS-Release);
    const float Frame=Age<Release ? 6.f+3.f*Wind : ReleaseFrame+15.f*After;
    const float Air=P.JumpPassLandS>0 ? FMath::Min(Age/P.JumpPassLandS,1.f) : 1.f;
    const float Turn=float(FMath::RadiansToDegrees(FMath::Atan2(P.Face^P.JumpPassDir,P.Face|P.JumpPassDir)));
    const float Look=FMath::Clamp(Turn,-ChestLimit,ChestLimit)*(1-FMath::SmoothStep(.15f,.9f,After));
    return {Frame/30.f,(24.f+21.f*Air)/30.f,1-FMath::SmoothStep(.68f,1.f,Air),Look,P.JumpPassLeft};
}
}
