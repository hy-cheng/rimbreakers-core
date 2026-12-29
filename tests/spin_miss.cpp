#include "roster/roster.h"
#include "SpinPickup.h"
#include "LooseRace.h"
#include "fixture.h"

namespace {
void startReturn(FMatch& m,float dt)
{
    const FName slots[]={"kai","nour_el_sayed","dani_reyes","freya_lindqvist","mina_takahashi","val_kovacs"};
    m.Start(0,1,slots,180,false);
    RimBridge::ConfigureMatch(m,false);
    m.Gain(0);
    m.Selected=0;
    m.Live=4;
    auto& p=m.A[0];
    p.Cancel();
    p.P=p.Prev={};
    p.Face={1,0};
    p.Velocity={6.5,0};
    p.LaySpan=.62f;
    p.ScoreStyle=EScoreStyle::SpinLayup;
    m.Ball={.35,.36};
    m.Z=.32;
    auto& s=m.Stroke;
    s.Valid=true;
    s.Previous=0;
    s.Last=m.Ball;
    s.LastZ=m.Z;
    s.Phase=.06;
    s.Hz=2;
    s.Step=dt;
    s.Incoming=p.Velocity;
    s.Secant=6.1+4.905*dt;
}
void advanceReturn(FMatch& m,float dt)
{
    auto& p=m.A[0];
    p.Prev=p.P;
    p.P+=p.Velocity*dt;
    p.LayElapsed+=dt;
    p.Lay=p.LayElapsed;
    const auto before=m.Ball;
    const float z=m.Z;
    m.Ball=p.P;
    m.Z=1.4;
    m.ApproachBall(dt,before,z,true);
}
}

CORE_TEST(SpinMiss,"Core.SpinPickup.Miss")
bool SpinMiss::RunTest(const FString&)
{
    for(int hz:{60,120,144}) for(int kind=0;kind<5;++kind)
    {
        const float dt=1.f/hz;
        FMatch m;
        startReturn(m,dt);
        auto& s=m.Stroke;
        if(kind==0) s.Side=true;
        if(kind==1) s.Secant+=3;
        if(kind==2) s.Incoming={-3,4};
        if(kind==3) m.A[0].Air=.1;
        if(kind==4) s.Secant=.25+4.905*dt;
        const V2 initial=m.Ball,v=s.Incoming;
        const double z=m.Z,vz=s.Secant-4.905*dt;
        auto rng=m.Rand;
        double t=0;
        bool rejected=false;
        for(int n=0;n<hz && m.Phase==EPlay::Carry;n++)
        {
            advanceReturn(m,dt);
            t+=dt;
            auto a=SpinPickup::Read(m,0);
            if(a && a->pending && a->palmGapM<0) rejected=true;
            TestFalse("Rejected crossing never attaches",s.Caught);
        }
        if(kind==0) TestTrue("Negative gap can remain pending",rejected);
        TestTrue("Free race without a pass",m.Phase==EPlay::Loose && m.Spill.Footrace &&
            !m.Spill.Active() && !m.Spill.Stripped && m.Last==0 && !m.ReboundAvailable);
        TestTrue("No stale request or shot",!s.Requested && !m.A[0].Lay &&
            m.A[0].ScoreStyle==EScoreStyle::Ordinary && !SpinPickup::Read(m,0));
        TestTrue("Continuous centre",m.Ball.Equals(initial+v*t,1.e-8));
        TestEqual("Continuous height",m.Z,z+t*(vz-4.905*t),1.e-6);
        TestTrue("Continuous XY",V2(m.Spill.Velocity).Equals(v,1.e-8));
        TestEqual("Continuous Z tangent",m.Spill.Velocity.Z,vz-9.81*t,1.e-8);
        TestTrue("No scatter roll",m.Rand.GetCurrentSeed()==rng.GetCurrentSeed());
        TestEqual("Loss unresolved",m.A[0].Turnovers,0);
        for(int winner:{0,1,3})
        {
            FMatch next=m;
            next.Gain(winner);
            TestEqual("Only opponent possession costs one",next.A[0].Turnovers,int(winner==3));
            TestFalse("No retry",next.Stroke.Requested);
        }
        FMatch out=m;
        out.Ball={out.T.Length,0};
        out.Travel(dt);
        TestEqual("Out costs one",out.A[0].Turnovers,1);
        LooseRace::Launch(m,FVector(10,0,2));
        TestTrue("Generated impulses still capped",m.Spill.Velocity.Size2D()<=4.201);
    }
    return passed;
}

CORE_TEST(SpinCrossing,"Core.SpinPickup.Crossing")
bool SpinCrossing::RunTest(const FString&)
{
    for(int hz:{60,120,144})
    {
        const float dt=1.f/hz;
        for(double phase:{.36,.5,.64,.640001})
        {
            FMatch m;
            startReturn(m,dt);
            m.Stroke.Phase=phase;
            advanceReturn(m,dt);
            TestTrue("Attached interval inclusive",m.Stroke.Caught==(phase<=.64));
            TestFalse("No free record on held entry",SpinPickup::Read(m,0).has_value());
        }
        FMatch m;
        startReturn(m,dt);
        auto& s=m.Stroke;
        s.Z0=m.Z;
        s.V0=6.1;
        const int n=hz/10;
        const double t=(n-.0001)*dt;
        m.Z+=SpinPickup::PalmGap(s,t);
        s.LastZ=m.Z;
        for(int i=0;i<n;i++) advanceReturn(m,dt);
        auto a=SpinPickup::Read(m,0);
        TestTrue("Final subframe crossing",a && !a->pending && a->fraction>.9998 && a->fraction<=1);
    }
    return passed;
}
