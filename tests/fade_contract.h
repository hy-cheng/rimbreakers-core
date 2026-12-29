#pragma once
#include "fixture.h"
#include "Match.h"

namespace FadeAudit
{
struct Sample
{
    V2 Root, Ball;
    double Z;
    Sample(const FMatch& m,int i) : Root(m.A[i].P),Ball(m.Ball),Z(m.Z) {}
    V2 Local() const { return Ball-Root; }
};

inline double Error(V2 xy,double z)
{
    return std::sqrt(xy.SizeSquared()+z*z);
}

// Validate observations, never write a simulated state to test a bad catch.
inline bool Live(const FMatch& m,int i,const Sample& sample)
{
    const auto& p=m.A[i];
    const auto& beat=m.DribbleBeat;
    const double palm=116-23*beat.Push();
    const auto center=beat.Center({36,36,palm},{-36,36,palm});
    const V2 expected=(p.Face*center.Y+V2(-p.Face.Y,p.Face.X)*center.X)*.01;
    return m.Dribbling && !p.Hold && !p.Committed &&
        Error(sample.Local()-expected,sample.Z-center.Z*.01)<.001;
}

struct Interception
{
    Sample Start;
    V2 Incoming;
    double Vertical,Dt;
    Interception(const Sample& prior,const Sample& now,double dt)
        : Start(now),Incoming((now.Local()-prior.Local())/dt),Vertical((now.Z-prior.Z)/dt),Dt(dt) {}

    bool Instant(const FMatch& m,int i) const
    {
        const auto& a=m.A[i].FadePickup;
        return Error(a.GripOffset-Start.Local(),a.GripZ-Start.Z)<.001 &&
            Error(a.PalmVelocity-Incoming,a.PalmVz-Vertical)<.001;
    }

    // Independent cubic endpoint calculation. Compare finite differences
    // with the measured incoming tangent and actual swept root, not a
    // stationary world-space target. The fade track peaks at 1.28 m.
    bool Integrated(const FMatch& m,int i,int frame,const Sample& last,const Sample& now) const
    {
        const auto& p=m.A[i];
        const auto& pickup=p.FadePickup;
        const double age=Dt*frame;
        const double duration=m.T.ReadTime+m.T.FadeTime-pickup.ReadS+pickup.ExtraS;
        const double x=std::min(1.,age/duration);
        const double left=std::max(0.,1.-age/m.T.ReadTime);
        const double blend=1.-(1.+2.*x)*(1.-x)*(1.-x);
        const auto socket=m.ReleaseOffset(i,p.Finish);
        const V2 relative=Start.Local()+(V2(socket.X,socket.Y)-Start.Local())*blend+
            Incoming*(age*left*left);
        const double z=Start.Z+(m.T.Hand+socket.Z-1.28-Start.Z)*blend+
            Vertical*age*(1.-x)*(1.-x)+m.Height(i);
        const V2 relativeV=(now.Local()-last.Local())/Dt;
        const V2 expectedV=(relative-last.Local())/Dt;
        const double vz=(now.Z-last.Z)/Dt;
        return Error(now.Local()-relative,now.Z-z)<.001 &&
            Error(relativeV-expectedV,vz-(z-last.Z)/Dt)<.01 &&
            Error(now.Ball-last.Ball,now.Z-last.Z)>.0001;
    }
};
}
