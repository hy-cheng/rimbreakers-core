#include "roster/roster.h"
#include "fade_contract.h"
#include <string_view>
#include "LooseRace.h"
#include "ShotOpenness.h"
namespace {
void scoreStart(FMatch& m,int team,int lane,double range) {
    const FName six[]={"kira","defne_aksoy","ari","kai","amara_okafor","tala_dizon"};
    m.Start(team,119,six,180,false);
    RimBridge::ConfigureMatch(m,false);
    RimBridge::ConfigureLive(m);
    const int i=team*3;
    m.Live=3;
    m.Gain(i);
    m.Selected=i;
    m.Dribbling=true;
    for(int j:m.Players()){
        auto& q=m.A[j];
        q.Cancel();
        q.P=q.Prev={0.,double(j)-3};
        q.Velocity={};
        if(j!=i)q.Lock=6;
    }
    auto& p=m.A[i];
    p.Face=V2(1,.2*lane).GetSafeNormal()*(team?-1.:1.);
    p.P=p.Prev=m.Ball=m.Rim(team)-p.Face*range;
    p.Velocity=p.Face*4;
    // Half court help outside the lane, not a breakaway.
    auto& help=m.A[3-i];
    help.P=help.Prev=p.P+p.Face*.5+V2(-p.Face.Y,p.Face.X)*2.2;
}
}
CORE_TEST(FadePickup,"Core.FadePickup")
bool FadePickup::RunTest(const FString&)
{
    for (int hz:{60}) for (int team:{0,1}) for (bool rising:{false,true})
    {
        const int i=team*3,j=3-i;
        const float dt=1.f/hz;
        FMatch start;
        scoreStart(start,team,1,6.2);
        const V2 in=start.A[i].Face;
        FCommands run;
        run.Move=in;
        for (int t=0;t<hz;++t) {
            start.Step(dt,run);
            const float a=start.DribbleBeat.Phase;
            if (rising ? a>=.10f && a<.20f : a>=.77f && a<.88f) break;
        }
        const float phase=start.DribbleBeat.Phase;
        if (!TestTrue("Live approach",start.Dribbling && start.Owner==i &&
            (rising ? phase>=.10f && phase<.20f : phase>=.77f && phase<.88f))) continue;

        if (!rising) for (double gap:{.70,1.25}) for (int lead:{8,12})
        {
            // A late held edge still leaves a live block window after pickup.
            FMatch m=start;
            m.LocalTeams=true;
            const auto& p=m.A[i];
            auto& q=m.A[j];
            // Keep the defender's reach constant across the timing and gap controls.
            m.Data[j].Block=95;
            m.Data[j].Vertical=85;
            q.VerticalM=m.Data[j].VerticalBonusM();
            bool returned=false;
            for (int t=0;t<hz+hz/2 && !m.BlockedAttempt;++t)
            {
                FCommands shot;
                shot.Move=-in;
                shot.ScoreMove=shot.Shoot=!t;
                shot.ShootHeld=t<hz;
                shot.Release=t==hz;
                m.Script[i]=shot;
                if (t==hz-lead*(hz/60))
                {
                    // A planted block cannot borrow speed from a fresh stick input.
                    q.P=q.Prev=p.P+in*gap;
                    q.Face=-in;
                    q.Lock=0;
                    m.Script[j].Jump=true;
                    m.Script[j].Move=-in;
                }
                m.Step(dt,{});
                m.Script[j]={};
                if (p.Hold && p.ScoreStyle==EScoreStyle::OneLegFade) returned=true;
                if (t<hz) TestTrue("No release before held edge",!m.BoxScore[i].Attempts);
            }
            // A miss or make is booked at resolution. A swat is booked at contact.
            for (int k=0;k<2*hz && m.Phase==EPlay::Shot && !m.BlockedAttempt;++k)
                m.Step(dt,{});
            TestTrue("One attempt after pickup",returned && m.BoxScore[i].Attempts==1);
            if (lead==12 && gap<1.)
                TestTrue("Timed jump swats the delayed pickup",m.BlockedAttempt &&
                    m.Phase==EPlay::Loose && m.ReboundAvailable && m.BoxScore[j].Blocks==1);
            else
                TestTrue("Late or distant reach misses",!m.BlockedAttempt && !m.BoxScore[j].Blocks);
        }
        for (bool tap:{false,true}) {
            FMatch m=start, plain=start;
            const auto& p=m.A[i];
            const int edge=tap ? hz/30 : hz/5;
            int pickup=-1,shots=0;
            FadeAudit::Sample previous(m,i);
            FadeAudit::Interception catchAt(previous,previous,dt);
            float offset=0;
            const auto hook=ShotOpenness::OnRelease.AddLambda([&](const FMatch& game,int who,
                const FShotGrade&,const ShotOpenness::FRead& read){
                if (&game==&m && who==i) { ++shots; offset=read.OffsetS; }
            });
            for (int t=0;t<2*hz;++t) {
                FCommands c;
                c.Move=-in;
                c.ScoreMove=c.Shoot=!t;
                c.ShootHeld=t<edge;
                c.Release=t==edge;
                const float a=m.DribbleBeat.Phase;
                const FadeAudit::Sample before(m,i);
                if (pickup<0 && a>=.36f && a<=.64f) pickup=t;
                m.Step(dt,c);
                if (pickup<0) {
                    previous=before;
                    FCommands steer;
                    steer.Move=c.Move;
                    plain.Step(dt,steer);
                    const auto& x=m.DribbleBeat;
                    const auto& y=plain.DribbleBeat;
                    if (!TestTrue("Unsecured stroke stays live",m.Phase==EPlay::Carry && m.Owner==i &&
                        m.Dribbling && !p.Hold && !p.Committed && !m.Height(i) && !shots &&
                        m.Ball==plain.Ball && m.Z==plain.Z && p.P==plain.A[i].P &&
                        p.Velocity==plain.A[i].Velocity && x.Phase==y.Phase && x.Hz==y.Hz &&
                        x.From==y.From && x.To==y.To && m.Window(i,0)==plain.Window(i,0))) break;
                    if (!t && !tap) {
                        FMatch cancelled=m;
                        cancelled.Step(dt,{});
                        for (int k=0;k<hz/2;++k) cancelled.Step(dt,{});
                        TestTrue("Lost level without a release clears intent",
                            !cancelled.A[i].FadePickup.Waiting && !cancelled.A[i].Hold);
                        FMatch lost=m;
                        lost.Gain(j);
                        lost.Gain(i);
                        for (int k=0;k<hz/2;++k) lost.Step(dt,{});
                        TestTrue("No replay after reacquisition",!lost.A[i].Hold &&
                            lost.A[i].ScoreStyle==EScoreStyle::Ordinary && !lost.BoxScore[i].Attempts);
                        FMatch expired=m;
                        expired.Time=2*dt;
                        expired.Score[team]=1;
                        for (int k=0;k<6;++k) expired.Step(dt,{});
                        TestTrue("Horn cancels pending pickup",expired.Phase==EPlay::Final &&
                            !expired.HornAttempt && !expired.BoxScore[i].Attempts);
                        if (!rising) {
                            FMatch defend=m;
                            defend.LocalTeams=true;
                            defend.Cpu[i]=defend.Cpu[j]=false;
                            auto& q=defend.A[j];
                            q.Lock=0;
                            q.P=q.Prev=defend.A[i].P+in*1.25;
                            q.Face=-in;
                            defend.Script[i]=c;
                            defend.Script[i].ScoreMove=defend.Script[i].Shoot=false;
                            defend.Script[j].Reach=true;
                            defend.Step(dt,{});
                            TestTrue("Reach can start during pending shot",q.Reach>0 &&
                                q.Victim==i && defend.Dribbling && !defend.A[i].Committed);
                        }
                    }
                    continue;
                }
                if (tap) break;
                if (t==pickup) catchAt=FadeAudit::Interception(previous,before,dt);
                if (t==pickup) TestTrue("Gather starts at receipt",p.Hold>0 && p.Hold<=m.T.ReadTime+.0001f &&
                    p.ScoreStyle==EScoreStyle::OneLegFade && !m.Height(i) &&
                    catchAt.Instant(m,i));
                if (t<=pickup+1)
                    TestTrue("Continuous translating pickup",catchAt.Integrated(m,i,t-pickup+1,
                        before,FadeAudit::Sample(m,i)));
                if (shots) {
                    const float duration=(t-pickup)*dt;
                    TestTrue("Only the read can overlap the live return",
                        duration+.0001f>=m.T.Perfect-m.T.ReadTime && duration<m.T.Perfect+dt &&
                        t*dt+.0001f>=m.T.Perfect && m.Phase==EPlay::Shot && !m.Perfect);
                    break;
                }
            }
            ShotOpenness::OnRelease.Remove(hook);
            TestTrue("One physical pickup",pickup>0 && (tap ? !shots && p.Pose=="PumpFake" :
                shots==1 && FMath::Abs(offset-(edge*dt-m.T.Perfect))<.0002f));
        }
    }
    return passed;
}
