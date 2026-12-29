#pragma once
#include "Match.h"

namespace SpinSupport
{
// The grip, read and button clocks retain their authored marker times.
// Only borrow ascent time for direct spins carrying excess approach speed.
inline double Extra(const FHooper& P,const FMoveTiming& Profile)
{
    if (P.ScoreStyle!=EScoreStyle::SpinLayup || P.LeadS>0 || P.TravelM<=0 ||
        P.GroundRate<=0 || Profile.LaneOpenS<=0) return 0;
    const double Approach=P.RunIn.Size();
    // Compare the path under uniform braking to rest with the travel budget.
    const double StoppingDistance=.5*Approach*P.LaySpan;
    if (StoppingDistance<=P.TravelM) return 0;
    const double Plant=Profile.LaneOpenS/P.GroundRate;
    const double Budget=P.LaySpan-FHooper::LayLandingS(P.LaySpan);
    // Start no earlier than the command and retain a descent's time for rise.
    constexpr double MaxExtraS=5./60.; // Upper bound of the studied support interval.
    const double Load=FMath::Min(MaxExtraS,Budget*(1.-P.TravelM/StoppingDistance));
    return FMath::Max(0.,FMath::Min(FMath::Min(Load,Plant),Budget-Plant));
}

// Turn from the incoming heading during support. The lateral offset starts
// with the incoming tangent and returns to zero with zero slope at toe-off.
// Integrate the forward brake and solve the free coast without correcting
// for contact. Slower approaches blend back into the existing gather.
inline V2 Offset(const FHooper& P,const FMoveTiming& Profile,double Half,double Time)
{
    const double Corner=Profile.LaneOpenS/P.GroundRate;
    const double End=Corner+Half;
    const double Width=FMath::Min(End,3*Half);
    // The lateral tangent reverses a third of the way through support.
    // Allow that turn only if the forward brake is already underway.
    const double Blend=FMath::Clamp(3*Width/End-2.,0.,1.);
    const V2 Incoming=(P.Lean*(1.-Blend)+P.RunIn.GetSafeNormal()*Blend).GetSafeNormal()*P.RunIn.Size();
    const double Forward=Incoming|P.Lean;
    const V2 Side=Incoming-P.Lean*Forward;
    const double Pivot=End-.5*Width;
    const double Coast=(P.TravelM-Forward*Pivot)/(P.LaySpan-Pivot);
    const double Ramp=FMath::Clamp(Time-End+Width,0.,Width);
    const double Along=Forward*Time-(Forward-Coast)*(.5*Ramp*Ramp/Width+FMath::Max(0.,Time-End));
    const double Left=FMath::Max(0.,1.-Time/End);
    return P.Lean*Along+Side*(Time*Left*Left);
}
}
