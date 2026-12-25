#pragma once
#include "Match.h"

namespace HoopsAI
{
// Decide when to gather with the same forward carry that the finish
// will use. The shortest legal clip is the conservative trigger.
inline double LayReach(const FMatch& M,int I,V2 Velocity,float Span)
{
    if (M.HumanControlled(I) || M.Basics) return M.T.LayTravel;
    const auto& P=M.A[I];
    const double Forward=Velocity|(M.Rim(M.Team)-P.P).GetSafeNormal();
    const double Carry=FMath::Min(Forward,M.Speed(I,true))-M.Braking(I)*M.T.ReadTime;
    return Carry>M.T.DriveSpeed ? FMath::Max(double(M.T.LayTravel),Carry*Span) : M.T.LayTravel;
}

// A running gather can spend the incoming stride through the plant. The
// same footprint is used for the shot forecast and actual approach. Short
// approaches still stop short of the rim, and a euro has its own cut path.
inline float LayTravel(const FMatch& M,int I,V2 Velocity,double Range,float Span)
{
    if (M.HumanControlled(I) || M.Basics) return FMath::Clamp(float(Range)-.6f,0.f,M.T.LayTravel);
    const double Limit=LayReach(M,I,Velocity,Span);
    return float(FMath::Clamp(Range-.6,0.,Limit));
}

// Invert the integral supplied by the motor. Do not copy its force curve:
// tuning acceleration or changing the effort must change the read too.
inline double PushSpeed(const FMatch& M,int I,double Entry,double Cap,double Seconds,bool Turbo)
{
    if (Seconds>=M.PushTime(I,Entry,Cap,Turbo)) return Cap;
    double V=FMath::Min(Cap,Entry+M.Acceleration(I,Turbo,Entry)*Seconds);
    for(int K=0;K<3;++K)
        V=FMath::Clamp(V+(Seconds-M.PushTime(I,Entry,V,Turbo))*M.Acceleration(I,Turbo,V),Entry,Cap);
    return V;
}

// Signed progress along a lane. A reversal first pays for all the ground
// lost while braking. A coasting player can briefly be faster than the cap.
inline double AdvanceM(const FMatch& M,int I,double Entry,double Cap,double Seconds,bool Turbo)
{
    if (Seconds<=0) return 0.;
    double Travel=0.;
    if (Entry<0 || Entry>Cap)
    {
        const double Speed=FMath::Abs(Entry), End=Entry<0 ? 0. : Cap;
        const double Stop=M.StopTime(I,Speed,End);
        const double Left=Seconds<Stop ? M.Motor(I,V2(Speed,0),{},float(Seconds),false).X : End;
        Travel=FMath::Sign(Entry)*M.StopDistance(I,Speed,Left);
        if (Seconds<=Stop) return Travel;
        Seconds-=Stop;
        Entry=End;
    }
    const double Ramp=M.PushTime(I,Entry,Cap,Turbo);
    if (Seconds>=Ramp) return Travel+M.PushDistance(I,Entry,Cap,Turbo)+Cap*(Seconds-Ramp);
    return Travel+M.PushDistance(I,Entry,PushSpeed(M,I,Entry,Cap,Seconds,Turbo),Turbo);
}

// Time to cross a point (a lane, catch or takeoff). The caller already
// projected steering and contact. Spend any remaining Turbo once, even if
// it runs out during the push. Keep the speed reached for the next leg.
inline double TravelTime(const FMatch& M,int I,double Entry,double Distance,double Fuel)
{
    if (Distance<=0) return 0.;
    double Time=0.;
    const double Budget=Fuel<=0 || !M.CanSprint(I) ? 0. : (M.A[I].Hot || M.T.SprintCost<=0) ?
        UE_BIG_NUMBER : Fuel/M.T.SprintCost;
    if (Entry<0)
    {
        Time=M.ReverseTime(I,-Entry);
        Distance-=.5*Entry*Time;
        Entry=0.;
    }
    const bool Burst=Budget>Time;
    if (Burst && Budget<UE_BIG_NUMBER)
    {
        const double Cap=M.Speed(I,true);
        const double Left=Budget-Time;
        // Ignore the unused tail of a normal bank on short races.
        if (Left<Distance/Cap+M.PushTime(I,Entry,Cap,true))
        {
            const double Covered=AdvanceM(M,I,Entry,Cap,Left,true);
            if (Covered<Distance)
            {
                Entry=Entry>Cap ? FMath::Max(Cap,Entry-Left*M.Braking(I)) :
                    PushSpeed(M,I,Entry,Cap,Left,true);
                Time=Budget;
                Distance-=Covered;
            }
        }
    }
    const bool Turbo=Budget>Time;
    const double Cap=M.Speed(I,Turbo);
    if (Entry>Cap)
    {
        const double ToCap=M.StopDistance(I,Entry,Cap);
        if (Distance<=ToCap)
            return Time+2.*Distance/(Entry+FMath::Sqrt(FMath::Max(0.,Entry*Entry-2.*M.Braking(I)*Distance)));
        Time+=M.StopTime(I,Entry,Cap);
        Distance-=ToCap;
        Entry=Cap;
    }
    const double ToCap=M.PushDistance(I,Entry,Cap,Turbo);
    if (Distance>=ToCap)
        return Time+M.PushTime(I,Entry,Cap,Turbo)+(Distance-ToCap)/Cap;
    double V=FMath::Min(Cap,FMath::Sqrt(Entry*Entry+2.*M.Acceleration(I,Turbo,Entry)*Distance));
    for(int K=0;K<3;++K)
        V=FMath::Clamp(V+(Distance-M.PushDistance(I,Entry,V,Turbo))*M.Acceleration(I,Turbo,V)/FMath::Max(.001,V),Entry,Cap);
    return Time+M.PushTime(I,Entry,V,Turbo);
}

struct FGatherStride
{
    V2 Delta,ToHandoff;
    float Step,LeadEnd;
    bool Handoff;
};
FGatherStride GatherStride(const FMatch& M,int I,const FHooper& P,float BeforeS);

// A drive from outside the gather has to earn its speed. Commit to a
// paid run only with enough meter to carry it and still afford the finish.
inline float ApproachTime(const FMatch& M,int I,EMidDrive Route,float Distance,bool& Burn)
{
    const auto& P=M.A[I];
    const V2 To=(M.Rim(M.Team)-P.P).GetSafeNormal();
    const double Entry=FMath::Max(0.,P.Velocity|To);
    const double Reserve=Route==EMidDrive::Running ? M.T.DunkCost : 0.;
    Burn=M.CanSprint(I) && M.RunReady(P,To,P.Velocity);
    const double Rush=TravelTime(M,I,Entry,Distance,Burn ? UE_BIG_NUMBER : 0.);
    if (!Burn || P.Hot || P.Fuel>=Reserve+Rush*M.T.SprintCost) return float(Rush);
    Burn=false;
    return float(TravelTime(M,I,Entry,Distance,0.));
}

inline double ApproachAt(const FMatch& M,int I,const FHooper& P,float Seconds,float Span)
{
    if (Seconds>=Span) return P.LeadM;
    if (Seconds<=0) return 0.;
    if (M.HumanControlled(I) || M.Basics) return P.LeadM*(Seconds/Span);
    const double Entry=FMath::Max(0.,P.RunIn|P.Lean);
    return FMath::Min(double(P.LeadM),AdvanceM(M,I,Entry,M.Speed(I,P.LeadTurbo),Seconds,P.LeadTurbo));
}
}
