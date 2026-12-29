#include "roster/roster.h"
#include "SpinPickup.h"
#include "fixture.h"

namespace {
void prepare(FMatch& m, bool left, float dt, double z=.32, double speed=6.1)
{
    const FName slots[]={"kai","nour_el_sayed","dani_reyes","freya_lindqvist","mina_takahashi","val_kovacs"};
    m.Start(0,1,slots,180,false);
    RimBridge::ConfigureMatch(m,false);
    m.Gain(0);
    m.Selected=0;
    m.Live=4;
    auto& p=m.A[0];
    p.Cancel();
    p.Face={1,0};
    p.P=p.Prev=m.Rim(0)-p.Face*2.;
    p.Velocity={6.5,0};
    p.Left=left;
    m.Dribbling=true;
    m.DribbleBeat={.06f,left,left,2};
    // Two consecutive samples from a rising stroke. No spin request yet.
    const V2 at=p.P+V2(.35,left?-.36:.36);
    m.Ball=at-p.Velocity*dt;
    m.Z=z-dt*(speed+4.905*dt);
    m.ApproachBall(dt,m.Ball-p.Velocity*dt,m.Z-.1f,true);
    const V2 before=m.Ball;
    const float old=m.Z;
    m.Ball=at;
    m.Z=z;
    m.ApproachBall(dt,before,old,true);
}

void spin(FMatch& m)
{
    auto& p=m.A[0];
    m.Dribbling=false;
    p.LayLeft=p.Left=!p.Left;
    p.ScoreStyle=EScoreStyle::SpinLayup;
    p.MoveClip="OB_Reverse";
    p.LayElapsed=0;
    p.LaySpan=.62f;
}

void move(FMatch& m,float dt)
{
    auto& p=m.A[0];
    p.Prev=p.P;
    p.P+=p.Velocity*dt;
    p.LayElapsed+=dt;
    p.Lay=p.LayElapsed;
    const V2 before=m.Ball;
    const float old=m.Z;
    m.Ball=p.P+V2(.18,0);
    m.Z=1.4;
    m.ApproachBall(dt,before,old,true);
}
}

CORE_TEST(SpinPickupMotion,"Core.SpinPickup.Motion")
bool SpinPickupMotion::RunTest(const FString&)
{
    for(int hz:{60,120,144}) for(bool left:{false,true})
    {
        const float dt=1.f/hz;
        FMatch m;
        prepare(m,left,dt);
        TestFalse("Ordinary dribble",SpinPickup::Read(m,0).has_value());
        spin(m);
        double fraction=-1,lastAge=-1;
        bool pending=false,joined=false;
        for(int n=0;n<144*.55;n++)
        {
            const V2 before=m.Ball;
            const float old=m.Z;
            const float step=lastAge>0 ? 1.f/144 : dt;
            move(m,step);
            const auto a=SpinPickup::Read(m,0);
            if(!a)
            {
                joined=lastAge>0 && lastAge+step>=.38;
                TestTrue("Join reaches ordinary target",m.Ball==m.A[0].P+V2(.18,0) &&
                    FMath::Abs(m.Z-1.4)<1.e-5);
                break;
            }
            TestTrue("Single slot",!SpinPickup::Read(m,1) && !SpinPickup::Read(m,-1) &&
                !SpinPickup::Read(m,m.PlayerCount()));
            TestEqual("Incoming hand",a->hand,left?-1:1);
            TestTrue("Actual centre",a->pos[0]==m.Ball.X && a->pos[1]==m.Ball.Y && a->pos[2]==m.Z);
            if(a->pending)
            {
                pending=true;
                TestTrue("Pending boundaries",a->ageS<0 && a->fraction==-1 && fraction<0);
                const auto& s=m.Stroke;
                const double palm=1.16-.23*(.5+.5*FMath::Cos(2*PI*(s.Phase+s.Hz*s.T-.045)));
                TestEqual("Palm above ball top in metres",a->palmGapM,palm-(m.Z+.135),1.e-6);
                TestTrue("Pending on approach",a->palmGapM>0);
                TestEqual("Gravity",a->vel[2],m.Stroke.V0-9.81*m.Stroke.T,1.e-8);
                TestEqual("Momentum",a->vel[0],6.5,1.e-5);
                TestTrue("Still rising",m.Z>old);
            }
            else
            {
                if(fraction<0)
                {
                    fraction=a->fraction;
                    TestTrue("Substep",fraction>=0 && fraction<=1);
                    TestEqual("Remainder",a->ageS,dt*(1.-fraction),1.e-8);
                    TestTrue("Within reach",m.Stroke.GripZ>.65 && m.Stroke.GripZ<1.05);
                }
                else TestEqual("Clock continuity",a->ageS-lastAge,double(step),1.e-8);
                TestEqual("Latched fraction",a->fraction,fraction);
                TestEqual("Zero gap after receipt",a->palmGapM,0.);
                TestEqual("Controlled X",a->vel[0],(m.Ball.X-before.X)/step,1.e-7);
                TestEqual("Controlled Y",a->vel[1],(m.Ball.Y-before.Y)/step,1.e-7);
                TestEqual("Controlled Z",a->vel[2],(double(m.Z)-old)/step,1.e-7);
                lastAge=a->ageS;
            }
            FMatch copy=m;
            TestTrue("Read is repeatable on a copied match",SpinPickup::Read(copy,0)->Pack()==a->Pack());
        }
        TestTrue("Pending then secured then absent",pending && fraction>=0 && joined);
    }
    return passed;
}

CORE_TEST(SpinPickupGuards,"Core.SpinPickup.Guards")
bool SpinPickupGuards::RunTest(const FString&)
{
    for(int hz:{60,120,144})
    {
        const float dt=1.f/hz;
        for(int mode=0;mode<6;mode++)
        {
            FMatch m;
            prepare(m,false,dt,.32,mode==2?9.:6.1);
            if(mode==0) m.Stroke.Phase=.5;
            if(mode==1) m.Stroke.Side=true;
            if(mode==3) m.Stroke.Valid=false;
            if(mode==4) m.Ball+=V2(0.,2.);
            if(mode==5) m.Stroke.Phase=.85;
            spin(m);
            bool saw=false;
            for(int t=0;t<hz*.25 && m.Phase==EPlay::Carry;++t)
            {
                move(m,dt);
                const auto a=SpinPickup::Read(m,0);
                if(a) saw=true;
                TestTrue("Never an unearned catch",!a || a->pending);
            }
            if(mode==1 || mode==2)
                TestTrue("Miss becomes recoverable",saw && m.Phase==EPlay::Loose && m.Spill.Footrace);
            else TestFalse("Held, missing, stale or descending",saw);
        }
    }
    return passed;
}

CORE_TEST(SpinPickupInterrupt,"Core.SpinPickup.Interrupt")
bool SpinPickupInterrupt::RunTest(const FString&)
{
    for(int stage:{1,9})
    {
        FMatch start;
        prepare(start,false,1.f/60);
        spin(start);
        for(int t=0;t<stage;t++) move(start,1.f/60);
        const auto a=SpinPickup::Read(start,0);
        if(!TestTrue("Live segment",a && a->pending==(stage==1))) return false;
        for(int mode=0;mode<10;mode++)
        {
            FMatch m=start;
            switch(mode)
            {
                case 0: m.A[0].Cancel(); break;
                case 1: m.Gain(3); break;
                case 2: m.PokeLoose(3); break;
                case 3: m.BeginPass(0,true,{},1,true); break;
                case 4: m.Loose(3,false); break;
                case 5: m.StopTrack.Duration=.4f; m.StopTrack.Hit=.2f; m.BeginPlannedStop(3);
                        m.AdvanceStop(.01f); break;
                case 6: m.A[0].CrossShot.Side=1; break;
                case 7: m.GatheringLoose=true; break;
                case 8: m.Phase=EPlay::Final; break;
                case 9: m.A[0].Stun=.1f; break;
            }
            for(int i:m.Players())
                TestFalse("No stale pickup after interruption",SpinPickup::Read(m,i).has_value());
        }
        start.Paused=true;
        start.Step(1.f/60,{});
        const auto still=SpinPickup::Read(start,0);
        TestTrue("Pause does not age the record",still && still->Pack()==a->Pack());
    }
    return passed;
}


// Exercise arbitration through Step rather than granting shot or pass outcomes.
CORE_TEST(SpinPickupRaces,"Core.SpinPickup.Races")
bool SpinPickupRaces::RunTest(const FString&)
{
    for(int hz:{60,120,144}) for(bool left:{false,true})
    {
        const float dt=1.f/hz;
        FMatch m;
        prepare(m,left,dt);
        for(int j:m.Players()) if(j)
        {
            m.A[j].P=m.A[j].Prev=V2(-2.,double(j)-3.);
            m.A[j].Lock=4;
        }
        FCommands c;
        c.Move=m.A[0].Face;
        c.Shoot=c.ScoreMove=c.ShootHeld=true;
        m.Step(dt,c);
        auto sample=SpinPickup::Read(m,0);
        if(!TestTrue("Live approach requested",sample && sample->pending)) return false;
        FMatch resumed=m;
        c.Shoot=c.ScoreMove=false;
        bool received=false,ended=false;
        for(int n=1;n<=hz;++n)
        {
            m.Step(dt,c);
            resumed.Step(dt,c);
            auto a=SpinPickup::Read(m,0),b=SpinPickup::Read(resumed,0);
            TestTrue("Copied simulation stays aligned",m.Phase==resumed.Phase && m.Clock==resumed.Clock &&
                m.Owner==resumed.Owner && m.Ball==resumed.Ball && m.Z==resumed.Z &&
                bool(a)==bool(b) && (!a || a->Pack()==b->Pack()));
            if(a && !a->pending) received=true;
            if(!a && received) ended=true;
            if(ended) TestFalse("No re-entry",bool(a));
        }
        TestTrue("Reachable moving hand completes",received && ended);
    }
    FMatch pass;
    prepare(pass,false,1.f/60);
    pass.BeginPass(0,true,{},1,true);
    TestTrue("Ordinary assisted lob",pass.Phase==EPlay::Pass && pass.LobFlight);
    TestFalse("Pass has no pickup",SpinPickup::Read(pass,0).has_value());
    pass.SpillPass(3,V2(0,1),true);
    TestTrue("Deflection has loose priority",pass.Phase==EPlay::Loose && pass.Spill.Footrace);
    for(int t=0;t<90 && pass.Phase==EPlay::Loose;t++)
    {
        pass.Step(1.f/60,{});
        for(int i:pass.Players()) TestFalse("Loose race never inherits capture",SpinPickup::Read(pass,i).has_value());
    }
    return passed;
}
