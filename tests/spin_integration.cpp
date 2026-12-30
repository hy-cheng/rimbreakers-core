#include "roster/roster.h"
#include "fixture.h"
#include "SpinPickup.h"
#include "StrokeView.h"

CORE_TEST(SpinExclusion,"Core.SpinPickup.Exclusion")
bool SpinExclusion::RunTest(const FString&)
{
    for (int hz:{60})
    {
        const float dt=1.f/hz;
        const FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        FMatch m;
        m.Start(0,1,six,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        bool active=false,queued=false;
        for (int t=0;t<320*hz/60;++t)
        {
            FCommands c;
            c.Analog=true;
            if(t>=110*hz/60 && t<260*hz/60) c.Move=V2(.8,0);
            if(t==260*hz/60)
            {
                c.Pick=c.ScoreMove=true;
                c.Take=SigMoves::ETake::DirectQuick;
            }
            if(t>=276*hz/60)
            {
                c.Move=V2(-1,0);
                c.Shoot=t==276*hz/60;
                c.ShootHeld=true;
            }
            m.Step(dt,c);
            const auto& p=m.A[0];
            const bool split=StrokeView::Read(m).SplitActive;
            active|=split;
            queued|=p.RetreatHeld;
            if(!split && !p.RetreatHeld && p.RetreatWaitS<0) continue;
            TestTrue("Single owner of between flight",!m.Stroke.Requested && !SpinPickup::Read(m,0));
            auto fork=m;
            FCommands attack;
            attack.Shoot=attack.ShootHeld=attack.ScoreMove=true;
            attack.Move=(fork.Rim(0)-p.P).GetSafeNormal();
            TestTrue("No spin selection through split or queue",
                fork.ScoreRequest(0,attack,EFinish::Lay)!=EScoreStyle::SpinLayup);
            fork.Step(dt,attack);
            TestTrue("No second acquisition",!fork.Stroke.Requested && !SpinPickup::Read(fork,0));
        }
        TestTrue("Live split and pending retreat exercised",active && queued);
    }
    return passed;
}

CORE_TEST(SpinHeldCarry,"Core.SpinPickup.HeldCarry")
bool SpinHeldCarry::RunTest(const FString&)
{
    const FName six[]={"nour_el_sayed","kai","val_kovacs","camille_laurent","amara_okafor","soraia_vance"};
    FMatch m;
    m.Start(0,1,six,180,false);
    RimBridge::ConfigureMatch(m,false);
    RimBridge::ConfigureLive(m);
    constexpr float dt=1.f/60;
    for(int t=0;t<331;++t)
    {
        FCommands c;
        c.Analog=true;
        if(t>=110){ c.Turbo=true; c.Move=V2(1,0).GetRotated(7); }
        m.Step(dt,c);
    }
    TestTrue("Measured attached entry",m.Owner==0 && m.Stroke.Valid &&
        m.Stroke.Phase>=.36 && m.Stroke.Phase<=.64);
    FMatch baseline=m;
    baseline.Stroke={}; // No pickup history. The existing lay gather owns this path.
    const V2 drive=(m.Rim(0)-m.A[0].P).GetSafeNormal();
    for(int t=0;t<48;++t)
    {
        FCommands c;
        c.Move=drive;
        c.Shoot=c.ScoreMove=t==0;
        c.ShootHeld=t<36;
        c.Release=t==36;
        m.Step(dt,c);
        baseline.Step(dt,c);
        if(!t) TestTrue("Accepted held spin",m.A[0].ScoreStyle==EScoreStyle::SpinLayup && m.Stroke.Caught);
        TestTrue("No hidden pocket",!SpinPickup::Read(m,0) && m.Ball==baseline.Ball && m.Z==baseline.Z &&
            m.A[0].P==baseline.A[0].P && m.Owner==baseline.Owner && m.Phase==baseline.Phase &&
            m.Clock==baseline.Clock && m.Rand.GetCurrentSeed()==baseline.Rand.GetCurrentSeed());
    }
    return passed;
}

CORE_TEST(SpinLiveLoss,"Core.SpinPickup.LiveLoss")
bool SpinLiveLoss::RunTest(const FString&)
{
    const FName six[]={"kai","nour_el_sayed","val_kovacs","camille_laurent","amara_okafor","soraia_vance"};
    FMatch m;
    m.Start(0,1,six,180,false);
    RimBridge::ConfigureMatch(m,false);
    RimBridge::ConfigureLive(m);
    constexpr float dt=1.f/60;
    bool lost=false, recovered=false, crossed=false;
    V2 drive{};
    constexpr int spin=320, release=spin+36;
    for(int t=0;t<=spin+126;++t)
    {
        FCommands c;
        c.Analog=t<spin;
        if(t>=110 && t<spin){ c.Turbo=true; c.Move=V2(1,0).GetRotated(3); }
        if(t==spin) drive=(m.Rim(0)-m.A[0].P).GetSafeNormal();
        if(t>=spin)
        {
            c.Move=drive;
            c.Shoot=c.ScoreMove=t==spin;
            c.ShootHeld=t<release;
            c.Release=t==release;
        }
        const auto prior=SpinPickup::Read(m,0);
        const auto before=m.Ball;
        const auto seed=m.Rand.GetCurrentSeed();
        if(t==spin+1)
        {
            auto horn=m;
            horn.Time=dt;
            horn.Score[0]=1;
            horn.Step(dt,c);
            TestTrue("No paid horn attempt on free return",horn.Phase==EPlay::Final &&
                !horn.HornAttempt && !SpinPickup::Read(horn,0));
            auto expiry=m;
            expiry.Clock=0;
            expiry.Step(dt,c);
            TestTrue("Clock takes precedence",expiry.Phase==EPlay::Inbound &&
                !SpinPickup::Read(expiry,0) && !expiry.Spill.FailedPickup);
            auto conflict=m;
            FCommands other;
            other.Pick=other.ScoreMove=true;
            other.Take=SigMoves::ETake::DirectQuick;
            conflict.Step(dt,other);
            TestTrue("Pending spin excludes split",!conflict.Split.Stage &&
                !StrokeView::Read(conflict).SplitActive);
        }
        m.Step(dt,c);
        if(t<spin) continue;
        const auto v=SpinPickup::Read(m,0);
        if(v)
        {
            TestTrue("Wrong-side return stays free",v->pending && !StrokeView::Read(m).SplitActive);
            crossed|=v->palmGapM<0;
        }
        if(!lost && m.Phase==EPlay::Loose)
        {
            lost=true;
            TestTrue("One physical loss",prior && prior->pending && m.Spill.FailedPickup &&
                !m.Spill.Active() && !m.Spill.Stripped && !m.ReboundAvailable && m.Last==0 &&
                m.LooseMove.IsNone() && !m.A[0].Turnovers && !m.BoxScore[0].Attempts);
            if(!prior) return false;
            const V2 incoming(prior->vel[0],prior->vel[1]);
            TestTrue("No extra roll or second flight step",seed==m.Rand.GetCurrentSeed() &&
                m.Ball.Equals(before+incoming*dt,.000001) &&
                V2(m.Spill.Velocity).Equals(incoming,.000001) &&
                FMath::Abs(m.Spill.Velocity.Z-prior->vel[2]+9.81*dt)<.000001);
            auto flight=m;
            flight.Travel(dt);
            TestTrue("Next step continues once",flight.Ball.Equals(m.Ball+incoming*dt,.000001));
        }
        if(lost && m.Phase!=EPlay::Loose)
        {
            recovered=true;
            TestTrue("Single turnover without a shot",m.A[0].Turnovers==1 &&
                !m.BoxScore[0].Attempts && !m.Stroke.Requested && !m.Spill.FailedPickup);
            break;
        }
    }
    TestTrue("Miss after crossing, then recovery",crossed && lost && recovered);
    return passed;
}
