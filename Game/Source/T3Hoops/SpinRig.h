#pragma once
#include "Match.h"

namespace SpinRig
{
inline double Scale(FName Athlete)
{
    static const TMap<FName,double> Ratios={
#include "SpinRig.inl"
    };
    const double* Ratio=Ratios.Find(Athlete);
    return Ratio ? *Ratio : 1.;
}

inline double Scale(const FMatch& M,int I,const FHandleBranch& Branch)
{
    return M.MoveTiming(Branch.Source).SpinExitM.IsNearlyZero() &&
           M.MoveTiming(Branch.Destination).SpinExitM.IsNearlyZero() ? 1. : Scale(M.Data[I].Id);
}
}
