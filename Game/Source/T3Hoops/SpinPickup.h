#pragma once
#include "Match.h"
#include <array>
#include <optional>

// Read after Step, once per simulation sample. Never advances a clock or a roll.
// Native metres, Z up. The host applies its court transform exactly once.
namespace SpinPickup
{
// A fast incoming tangent starts a short receiving motion from rest.
// Position is the integral of the same velocity used for closure. The
// free ball and the pocket still use the measured ballistic trajectory.
struct Presentation { double Lift, Speed; };
inline Presentation Receive(const FMatch::FApproachStroke& s,double t)
{
    constexpr double span=.12;
    const double speed=FMath::Clamp(.5*(s.V0-7.),0.,.30);
    if (!speed || t<=0) return {};
    const double u=FMath::Min(2.,t/span);
    const double angle=PI*u;
    return {.5*speed*span*(u-FMath::Sin(angle)/PI),
            .5*speed*(1.-FMath::Cos(angle))};
}

// Signed vertical clearance in metres, in the solver's Z-up basis. This
// uses the double flight curve before the display centre is rounded to float.
inline double PalmGap(const FMatch::FApproachStroke& s,double t)
{
    const double h=s.Z0+t*(s.V0-.5*9.81*t);
    const double palm=1.16-.23*(.5+.5*FMath::Cos(2*PI*(s.Phase+s.Hz*t-.045)));
    return palm+Receive(s,t).Lift-.01*CarryBounce::RadiusCm-h;
}

struct Sample
{
    bool pending;
    int hand;
    std::array<double,3> pos,vel;
    double fraction,ageS,palmGapM;

    // Explicit scalars for a host binding. Neither struct padding nor FMatch
    // object memory is a transport format.
    std::array<double,11> Pack() const
    {
        return {double(pending),double(hand),pos[0],pos[1],pos[2],
            vel[0],vel[1],vel[2],fraction,ageS,palmGapM};
    }
};

inline std::optional<Sample> Read(const FMatch& m,int slot)
{
    const auto& s=m.Stroke;
    if (m.Split.I>=0 || !m.IsPlayer(slot) || m.Phase!=EPlay::Carry || m.Owner!=slot || s.I!=slot ||
        !s.Requested || !s.Valid || s.Phase>=.36 || m.StopLeft>0 || m.GatheringLoose)
        return std::nullopt;
    const auto& p=m.A[slot];
    if (p.ScoreStyle!=EScoreStyle::SpinLayup || p.Lay<=0 || p.CrossShot.Side ||
        p.Throw.Left>0 || p.Down || p.Stun || s.Step<=0)
        return std::nullopt;

    Sample out{!s.Caught,s.Left?-1:1,{m.Ball.X,m.Ball.Y,m.Z},
        {s.V.X,s.V.Y,s.V0-9.81*s.T},-1.,-1.,s.Caught?0.:PalmGap(s,s.T)};
    if (s.Caught)
    {
        if (s.ContactFraction<0 || s.ContactFraction>1 || s.Age<0) return std::nullopt;
        out.fraction=s.ContactFraction;
        out.ageS=s.Age;
        // Discrete derivative of the actual centre, including pocket travel,
        // the partial crossing step and any subsequent contact correction.
        out.vel={(m.Ball.X-s.Last.X)/s.Step,(m.Ball.Y-s.Last.Y)/s.Step,
            (double(m.Z)-s.LastZ)/s.Step};
    }
    return out;
}
}
