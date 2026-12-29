#include "roster/roster.h"
#include "fixture.h"
#include "StrokeView.h"

CORE_TEST(SplitSupport,"Core.SplitSupport")
bool SplitSupport::RunTest(const FString&)
{
    for (int hz:{60,120,144}) for (int side:{0,1})
    {
        FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if (side) for(int j=0;j<3;++j) Swap(six[j],six[j+3]);
        FMatch m;
        m.Start(side,side?7:1,six,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        const auto tick=[&](int t){ return (t*hz+30)/60; };
        const float dt=1.f/hz;
        const int i=side*3, at=tick(190), edge=at+tick(16), up=at+tick(105);
        const double sign=side?-1.:1.;
        int receive=-1, lift=-1, hold=-1, shot=-1;
        bool moving=false;
        for(int t=0;t<tick(330);++t)
        {
            FCommands c;
            c.Analog=true;
            if(t>=tick(110) && t<at) c.Move={.8*sign,0};
            if(t==at) { c.ScoreMove=c.Pick=true; c.Take=SigMoves::ETake::DirectQuick; }
            if(t>=edge)
            {
                c.Move={-sign,0};
                c.Shoot=t==edge;
                c.ShootHeld=t<up;
                c.Release=t==up;
            }
            const auto before=m.A[i].P;
            const bool pending=m.Split.Stage==4 && m.A[i].Hold;
            if(pending)
            {
                // Synthetic deadline on a copy of the real split rise. There
                // is no longer enough flat time even for an immediate catch.
                auto late=m;
                late.A[i].Hold=.55f;
                const auto exit=m.Split.Exit;
                late.Travel(dt);
                TestTrue("Insufficient landing room preserves the free impulse",
                    late.Phase==EPlay::Loose && late.Spill.Footrace &&
                    V2::Distance(exit,V2(late.Spill.Velocity))<.00001 &&
                    !late.A[i].Hold && late.A[i].SelfLosses==1 &&
                    !late.BoxScore[i].Attempts && late.Rand.GetCurrentSeed()==m.Rand.GetCurrentSeed());
                auto copy=m;
                copy.Paused=true;
                copy.Step(dt,c);
                TestTrue("Pause holds support",copy.Ball==m.Ball && copy.A[i].P==before && copy.Clock==m.Clock);
                copy.Paused=false;
                copy.Step(dt,c);
                m.Step(dt,c);
                TestTrue("Replay contact",copy.Split.Stage==m.Split.Stage && copy.A[i].P==m.A[i].P &&
                    copy.Ball==m.Ball && copy.Z==m.Z && copy.Height(i)==m.Height(i));
            }
            else m.Step(dt,c);
            if(m.A[i].Hold && hold<0) hold=t;
            if(pending && before!=m.A[i].P) moving=true;
            if(m.Split.Stage==5 && receive<0) receive=t;
            if(hold>=0 && lift<0 && m.Height(i)>.0001) lift=t;
            if(m.Phase==EPlay::Shot) { shot=t; break; }
        }
        TestTrue("Keep input and release clocks",hold==(hz==60?217:hz==120?433:520) &&
            shot==(hz==60?294:hz==120?587:705));
        TestTrue("Load through receipt before first hop",moving && receive>hold && lift>receive &&
            shot>lift && !m.A[i].SelfLosses);
    }
    return passed;
}

CORE_TEST(SplitExposure,"Core.SplitExposure")
bool SplitExposure::RunTest(const FString&)
{
    // Unassisted live negatives. A sideline drive loses the opposite return.
    // Stopping on the diagonal loses the first return, before any split grip.
    for (int hz:{60,120,144}) for(int side:{0,1}) for(int route:{0,1,2})
    {
        const bool first=route!=0, wrong=route==2;
        // This particular mirror reversal sends the return behind the
        // receiving side at 60/120. At 144 the incoming beat is different.
        if (wrong && (!side || hz==144)) continue;
        FName six[]={"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if(side) for(int j=0;j<3;++j) Swap(six[j],six[j+3]);
        FMatch m;
        m.Start(side,side?7:1,six,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        const int i=side*3;
        const auto tick=[&](int t){return (t*hz+30)/60;};
        const float dt=1.f/hz;
        const int at=tick(wrong?260:first?280:300);
        const double sign=side?-1.:1.;
        bool lost=false, resolved=false;
        for(int t=0;t<at+4*hz;++t)
        {
            FCommands c;
            c.Analog=true;
            if(t>=tick(110) && t<at) c.Move=V2(.8,wrong?0.:-.38)*sign;
            if(t==at) {c.ScoreMove=c.Pick=true; c.Take=SigMoves::ETake::DirectQuick;}
            if(t>=at && wrong) c.Move={-sign,0};
            if(t>=at && !first) c.Move={0,-sign};
            if(t>=at+tick(16))
            {
                c.Move={-sign,0};
                c.Shoot=t==at+tick(16);
                c.ShootHeld=t<at+tick(105);
                c.Release=t==at+tick(105);
            }
            auto before=m;
            m.Step(dt,c);
            if(!lost && before.Split.Stage && m.Phase==EPlay::Loose)
            {
                lost=true;
                const auto& s=before.Split;
                const auto& f=before.FreeBeat;
                const V2 exit=first?f.V*(f.Rising?1.:.9):s.Exit;
                const auto& p=m.A[i];
                TestTrue("Genuine missed hand",s.Stage==(first?1:4) && p.SelfLosses==1 &&
                    !p.Turnovers && m.Last==i && m.Spill.Footrace && !m.Spill.Active() &&
                    !m.Spill.Stripped && !m.BlockedAttempt && !m.RimHit && !m.ReboundAvailable);
                if (wrong)
                {
                    const V2 sideAxis=V2(-p.Face.Y,p.Face.X)*(s.Left?-1.:1.);
                    TestTrue("Wrong-side reversal remains exposed",((m.Ball-p.P)|sideAxis)<0);
                }
                TestTrue("Continuous exit",V2::Distance(exit,V2(m.Spill.Velocity))<.00001 &&
                    m.Spill.Velocity.Z<=0 && V2::Distance(m.Ball,before.Ball+exit*dt)<.00001);
                TestTrue("No stale shot",!p.Hold && !p.Committed && !p.RetreatHeld &&
                    p.ScoreStyle==EScoreStyle::Ordinary && !m.BoxScore[i].Attempts);
                auto isolated=before;
                isolated.Travel(dt);
                TestTrue("Loss itself takes no random draws",isolated.Phase==EPlay::Loose &&
                    isolated.Rand.GetCurrentSeed()==before.Rand.GetCurrentSeed() &&
                    isolated.HandleRolls.GetCurrentSeed()==before.HandleRolls.GetCurrentSeed() &&
                    isolated.ReadRolls.GetCurrentSeed()==before.ReadRolls.GetCurrentSeed() &&
                    isolated.BiteRolls.GetCurrentSeed()==before.BiteRolls.GetCurrentSeed());
                auto expiry=m;
                expiry.Clock=.25f*dt;
                expiry.Step(dt,{});
                TestTrue("Clock still live",expiry.Phase==EPlay::Inbound && expiry.Team!=side);
            }
            if(lost && m.Phase!=EPlay::Loose)
            {
                resolved=true;
                TestTrue("Opponent recovers once",m.Team!=side && m.Owner!=i &&
                    m.A[i].Turnovers==1 && !m.BoxScore[i].Attempts && !m.A[i].Hold &&
                    (m.Phase==EPlay::Carry || m.Phase==EPlay::Inbound));
                break;
            }
        }
        TestTrue("Real contest completed",lost && resolved);
    }
    return passed;
}
