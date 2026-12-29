#pragma once
#include "Match.h"

// Court metres. Glass centre + half-height from environments/build.py,
// matching the Backboard bone tip in environments/hoop.py. Excludes trim.
namespace DunkFlight
{
inline constexpr double BoardTopM=3.475+1.05*.5;
// Dunks travel on the court side of the glass. Allow one extra foot at
// the vertex without moving the glass, the free lob or the rim.
inline constexpr double ApexBoostM=.3048;
inline constexpr double DunkCeilingM=BoardTopM+ApexBoostM;
inline double Peak(double Rim,double Distance,bool RimFeed=false)
{
    // The 3v3 rim-side feed owns its 3.26 m grip and receiver alignment.
    const double Base=Rim+(BoardTopM-.15-Rim)*(1.-.78*FMath::Exp(-Distance/2.7));
    return RimFeed ? Base : Base+ApexBoostM;
}

// The free relay has different endpoints than the dunker's jump. Solve
// its own bounded parabola without flattening the top of the arc.
inline FVector Relay(FVector From,FVector To,double U)
{
    constexpr double Limit=BoardTopM-.12;
    const double Top=FMath::Max(Limit,FMath::Max(From.Z,To.Z));
    FVector Out=FMath::Lerp(From,To,U);
    Out.Z=Top-FMath::Square(FMath::Lerp(FMath::Sqrt(Top-From.Z),-FMath::Sqrt(Top-To.Z),U));
    return Out;
}

struct FPath
{
    double Takeoff,Contact,Start,Rim,Distance,Marker=0;
    bool RimFeed=false;
    double Top() const { return Peak(Rim,Distance,RimFeed); }
    double Vertex() const
    {
        const double Rise=FMath::Sqrt(Top()-Start);
        return Rise/(Rise+FMath::Sqrt(Top()-Rim));
    }
    double Progress(double At) const
    {
        const double Span=FMath::Max(Contact-Takeoff,1.e-6);
        const double T=FMath::Clamp((At-Takeoff)/Span,0.,1.);
        if (Marker<=Takeoff || Marker>=Contact) return T;
        // One smooth monotone time map through the authored catch. No
        // change of velocity at the join between ascent and descent.
        const double V=Vertex(), A=(Marker-Takeoff)/Span;
        const double Scale=V*(1-A)/(A*(1-V));
        return Scale*T/(1+(Scale-1)*T);
    }
    double Height(double At) const
    {
        const double U=Progress(At);
        return Top()-FMath::Square(FMath::Lerp(FMath::Sqrt(Top()-Start),-FMath::Sqrt(Top()-Rim),U));
    }
    FVector Point(V2 Plant,V2 Hoop,double At) const
    {
        // A baseline takeoff behind the rim starts on the court side.
        Plant.X=FMath::Clamp(Plant.X,-FMath::Abs(Hoop.X),FMath::Abs(Hoop.X));
        return FVector(FMath::Lerp(Plant,Hoop,Progress(At)),Height(At));
    }
    double Lift(double At) const { return FMath::Max(0.,Height(At)-Start); }
};

double PivotDistance(float Takeoff);
double UltimateGather(const FMatch& M);
// Advance only the generic running plant. Keep the authored finish clock.
float RunningPlant(const FMatch& M);

// A fast runner can reach the rim before the Power take's authored plant.
// Keep the opening stride, then reserve room for the reach and flight.
inline float PowerBeat(const FMatch& M,float Beat,float TravelLimit)
{
    if (M.Ultimate || M.OopFinish || M.DunkRunRate<=1 ||
        M.DunkIndex<0 || M.DunkIndex>=PowerDunks::Count) return Beat;
    const auto& Take=PowerDunks::Takes[M.DunkIndex];
    const float Run=M.DunkRunRate*(Take.Takeoff-Take.Gather)/(Take.Release-Take.Gather);
    const float Short=FMath::SmoothStep(.65f,.73f,Run);
    return FMath::Lerp(Beat,FMath::Min(Beat,TravelLimit/M.DunkRunRate),Short);
}

// Match the last gather stride at launch and still arrive at rest at the rim.
inline constexpr double ProtectedSlope=.55;
inline double ProtectedTravel(double U)
{
    return U*(U*(3.-2.*U)+ProtectedSlope*(1.-U)*(1.-U));
}

inline FPath Path(const FMatch& M)
{
    const auto& P=M.A[M.Owner];
    const auto Hoop=M.Rim(M.Team);
    const double End=M.Duration;
    const auto* K=M.Ultimate ? nullptr : M.DunkTrack();
    if (M.Ultimate && M.IsPlayer(M.Caller) && !M.SwingUltimate())
    {
        const auto& D=M.Data[M.Caller];
        if (D.UltimatePrimary=="PivotSpinDunk")
        {
            const auto& U=D.UltimateTiming;
            return {U.Takeoff,End,M.T.Hand,M.T.RimHeight,PivotDistance(U.Takeoff),U.Apex};
        }
        if (!P.FinishClip.IsNone() && (D.UltimatePrimary=="ShammgodDunk" || D.UltimatePrimary=="UpAndUnder"))
            K=PowerDunks::Timing(M.LastDunk[M.Owner]);
        if (!K)
        {
            const double Plant=FMath::Clamp(double(D.UltimateTakeoffS),0.,End);
            const auto From=M.Caller==M.Owner ? M.Origin : M.FeedSpot;
            const double Run=D.UltimatePrimary=="ProtectedDunk" && End>0 ?
                ProtectedTravel(Plant/End) : FMath::SmoothStep(0.,FMath::Max(End,1.e-6),Plant);
            return {Plant,End,M.T.Hand,M.T.RimHeight,V2::Distance(From,Hoop)*(1-Run)};
        }
    }
    if (K)
    {
        const auto Dir=M.Ultimate ? P.FinishAxis : M.DunkDir;
        const auto Base=Hoop-Dir*K->RimM;
        auto Plant=V2(K->World(Base,Dir,P.ForwardRig,K->Takeoff));
        if (M.Ultimate)
            Plant+=Dir*((K->RimM-UltimateGather(M))*K->OriginWeight(K->Takeoff));
        else
        {
            Plant+=(M.Origin-Base)*K->OriginWeight(K->Takeoff)+M.DunkEntryOffset(K->Takeoff);
            if (M.Alley.Valid()) Plant=M.Alley.Root(M.Origin,Plant,K->Takeoff,K->Takeoff);
        }
        const double Offset=M.Ultimate ? End-K->Contact : 0.;
        return {Offset+K->Takeoff,End,M.T.Hand,M.T.RimHeight,V2::Distance(Plant,Hoop),Offset+K->Apex,
            !M.Ultimate && M.Alley.RimFeed()};
    }
    // Legacy hosts play gather through release over the game clock.
    float Plant=M.OopFinish ? 0.f : RunningPlant(M);
    double Marker=0;
    if (M.DunkIndex>=0 && M.DunkIndex<PowerDunks::Count)
    {
        const auto& Take=PowerDunks::Takes[M.DunkIndex];
        const float Authored=float(Take.Takeoff-Take.Gather)/(Take.Release-Take.Gather);
        Plant=PowerBeat(M,Authored,.55f);
        Marker=End*(Take.Apex-Take.Gather)/(Take.Release-Take.Gather);
    }
    return {Plant*End,End,M.T.Hand,M.T.RimHeight,V2::Distance(M.Origin,Hoop)*(1-M.DunkProgress(Plant)),Marker};
}
}
