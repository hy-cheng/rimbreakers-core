#include "roster/roster.h"
#include "fixture.h"

namespace {
void approach(FMatch& m, int team, int lane, double speed, double range)
{
    const FName six[]={"kai","nour_el_sayed","dani_reyes","freya_lindqvist","mina_takahashi","val_kovacs"};
    FName slots[6];
    for (int j=0;j<6;++j) slots[j]=six[(j+3*team)%6];
    m.Start(team,1,slots,180,false);
    RimBridge::ConfigureMatch(m,false);
    RimBridge::ConfigureLive(m);
    const int i=3*team;
    m.Live=274.f/60;
    m.Gain(i);
    m.Selected=i;
    m.Dribbling=true;
    for (int j:m.Players())
    {
        auto& q=m.A[j];
        q.Cancel();
        q.P=q.Prev={0.,double(j)-3};
        q.Velocity={};
        if (j!=i) q.Lock=6;
    }
    auto& p=m.A[i];
    p.Face=V2(1,.35*lane).GetSafeNormal()*(team?-1.:1.);
    p.P=p.Prev=m.Ball=m.Rim(team)-p.Face*range;
    p.Velocity=p.Face*speed;
    auto& help=m.A[3-i];
    help.P=help.Prev=p.P+p.Face*.5+V2(-p.Face.Y,p.Face.X)*2.3;
}
}

CORE_TEST(Ground3Timing,"Core.Ground3.Timing")
bool Ground3Timing::RunTest(const FString&)
{
    for (int hz:{60}) for (int team:{0,1}) for (int lane:{-1,1})
    for (bool fast:{false,true}) for (int edge:{1,hz*3/5})
    {
        const int i=3*team;
        const double speed=fast?6.5:4.;
        FMatch m;
        approach(m,team,lane,speed,fast?1.85:2.25);
        auto& p=m.A[i];
        const V2 start=p.P,dir=p.Face;
        int lift=-1,release=-1;
        double previous=speed,peakBrake=0;
        for (int t=0;t<=hz;++t)
        {
            FCommands c;
            c.Move=dir;
            c.Shoot=c.ScoreMove=t==0;
            c.ShootHeld=t<edge;
            c.Release=t==edge;
            m.Step(1.f/hz,c);
            if (m.Phase==EPlay::Shot) { release=t; break; }
            TestTrue("Live spin",m.Phase==EPlay::Carry && m.Owner==i &&
                p.ScoreStyle==EScoreStyle::SpinLayup && p.MoveClip=="OB_Reverse");
            if (m.Height(i)>.0001f && lift<0) lift=t;
            if (lift>=0) TestTrue("Single rise",m.Height(i)>0);
            const double now=p.Velocity.Size();
            TestTrue("No second push",now<=previous+.005);
            peakBrake=FMath::Max(peakBrake,(previous-now)*hz);
            previous=now;
            if (t==edge && p.ShotCue()==EShotCue::Layup)
                TestEqual("Button uses elapsed seconds",p.LayButton,p.LayElapsed,.00001);
        }
        TestEqual("Release clock",release,37*(hz/60));
        TestEqual("First positive lift",lift,fast?10*(hz/60):(hz==60?11:23));
        TestTrue("Free release follows actual travel",m.Origin==p.P && m.Scoop);
        TestEqual("Travel budget",(p.P-start)|dir,fast?1.25:1.65,.002);
        if (fast) TestTrue("Brake spread over support",peakBrake<45.);
    }
    return passed;
}

CORE_TEST(Ground3Contact,"Core.Ground3.Contact")
bool Ground3Contact::RunTest(const FString&)
{
    for (int hz:{60}) for (int team:{0,1}) for (int lane:{-1,1})
    {
        FMatch m;
        approach(m,team,lane,6.5,1.85);
        const int i=3*team;
        auto& p=m.A[i];
        const V2 dir=p.Face,start=p.P;
        bool checked=false;
        for (int t=0;t<37*(hz/60);++t)
        {
            if (t==7*(hz/60))
            {
                auto& q=m.A[3-i];
                q.Lock=0;
                q.P=q.Prev=start+dir*.8+V2(-dir.Y,dir.X)*(.54*lane);
                q.Face=-dir;
            }
            FCommands c;
            c.Move=dir;
            c.Shoot=c.ScoreMove=t==0;
            c.ShootHeld=true;
            m.Step(1.f/hz,c);
            if (p.Bowl.Keep<1 && m.Height(i)==0)
            {
                checked=true;
                TestTrue("Gather contact leaves the helper able to contest",
                    !m.A[3-i].Bowl.StumbleSpan && !m.A[3-i].Stun);
            }
        }
        TestTrue("Late helper can still check the planted drive",checked);
        TestTrue("No forced catch-up",((p.P-start)|dir)<1.23);
    }
    return passed;
}
