#include "roster/roster.h"
#include "fade_contract.h"

namespace {
enum class EApproach { Malik, Nour, ValAway };

void StartApproach(FMatch& m,EApproach path)
{
    const FName malik[]={"malik","nour_el_sayed","dani_reyes","kai","freya_lindqvist","mina_takahashi"};
    const FName nour[]={"nour_el_sayed","dani_reyes","kai","freya_lindqvist","mina_takahashi","val_kovacs"};
    const FName away[]={"kai","freya_lindqvist","mina_takahashi","val_kovacs","nour_el_sayed","dani_reyes"};
    const bool mirrored=path==EApproach::ValAway;
    m.Start(mirrored?1:0,mirrored?7:1,mirrored?away:path==EApproach::Nour?nour:malik,
            180,false,{},mirrored?2:1);
    RimBridge::ConfigureMatch(m,false);
    RimBridge::ConfigureLive(m);
    // Reproduce the normal acceleration in these controller histories.
    m.FirstStepEnabled=false;
}

FCommands Approach(EApproach path,int t,int scale,int press,int edge,bool fade)
{
    FCommands c;
    if (t>=110*scale && t<press) {
        c.Turbo=true;
        c.Move=path==EApproach::Nour ? V2(.996129850025381,.08789381029635715) :
            V2(.9893591353648531,.14549399049483133)*(path==EApproach::ValAway?-1.:1.);
    }
    c.Shoot=t==press;
    c.ScoreMove=c.Shoot && fade;
    c.ShootHeld=t>=press && t<edge;
    c.Release=t==edge;
    if (c.ShootHeld && fade)
        c.Move=path==EApproach::Nour ? V2(-.9814692838196399,-.19161953167295592) :
            path==EApproach::ValAway ? V2(.9977802203500725,.06659303175378613) :
            V2(-.9977831274359463,-.0665494598335845);
    return c;
}
}

CORE_TEST(FadeInputs,"Core.FadeInputs")
bool FadeInputs::RunTest(const FString&)
{
    for (int hz:{60,120}) for (auto path:{EApproach::Malik,EApproach::Nour,EApproach::ValAway})
    {
        FMatch m;
        StartApproach(m,path);
        const int i=path==EApproach::ValAway?3:0,scale=hz/60;
        const int press=(path==EApproach::Nour?244:249)*scale,edge=press+36*scale;
        bool floor=false;
        int receive=-1,release=-1;
        FadeAudit::Sample previous(m,i);
        FadeAudit::Interception catchAt(previous,previous,1./hz);
        bool rejectedRise=false,rejectedSocket=false;
        for (int t=0;t<edge+hz;++t)
        {
            const FadeAudit::Sample before(m,i);
            const float phase=m.DribbleBeat.Phase,z=m.Z;
            m.Step(1.f/hz,Approach(path,t,scale,press,edge,true));
            if (t<press) { previous=before; continue; }
            const FadeAudit::Sample after(m,i);
            if (t==press)
                TestTrue("Approach hemisphere",path==EApproach::ValAway ?
                    phase<.36f && m.Z>z : phase>.64f && m.Z<z);
            if (receive<0)
            {
                if (m.DribbleBeat.Phase<phase) floor=true;
                if (m.A[i].Hold)
                {
                    receive=t;
                    catchAt=FadeAudit::Interception(previous,before,1./hz);
                    TestTrue("Real return with no vertical snap",phase>=.36f && phase<=.64f &&
                        m.A[i].ScoreStyle==EScoreStyle::OneLegFade && catchAt.Instant(m,i));
                }
                else
                {
                    TestTrue("Stroke remains exposed",m.Dribbling && !m.A[i].Committed && !m.Height(i));
                    TestTrue("Ordinary ball until contact",FadeAudit::Live(m,i,after));
                    auto socket=after;
                    const auto point=m.ReleaseOffset(i,EFinish::Fade);
                    socket.Ball=after.Root+V2(point.X,point.Y);
                    socket.Z=m.T.Hand+point.Z;
                    rejectedSocket|=!FadeAudit::Live(m,i,socket);
                    if (phase>.64f && m.DribbleBeat.Phase>phase && after.Z<before.Z)
                    {
                        auto reversed=after;
                        reversed.Z=2*before.Z-after.Z;
                        rejectedRise|=!FadeAudit::Live(m,i,reversed);
                    }
                }
            }
            if (receive>=0 && t<=receive+1)
            {
                const int frame=t-receive+1;
                TestTrue("Moving catch and next integrated sample",
                    catchAt.Integrated(m,i,frame,before,after));
                auto frozen=after;
                frozen.Ball=before.Ball;
                frozen.Z=before.Z;
                TestTrue("Reject frozen translating ball",
                    !catchAt.Integrated(m,i,frame,before,frozen));
                auto snap=after;
                snap.Z+=.05;
                TestTrue("Reject artificial next-sample lift",
                    !catchAt.Integrated(m,i,frame,before,snap));
            }
            previous=before;
            if (m.Phase==EPlay::Shot && release<0) release=t;
        }
        TestTrue("Reject early socket and reversed descent",
            rejectedSocket && (path==EApproach::ValAway || rejectedRise));
        TestTrue("One return and shot",receive>press && release>=edge && floor==(path!=EApproach::ValAway));
    }
    return passed;
}

CORE_TEST(OrdinaryPlant,"Core.OrdinaryPlant")
bool OrdinaryPlant::RunTest(const FString&)
{
    for (int hz:{60,120}) for (bool late:{false,true})
    {
        FMatch m;
        StartApproach(m,EApproach::Malik);
        const int scale=hz/60,press=249*scale,edge=(late?330:300)*scale;
        bool rose=false;
        int release=-1;
        for (int t=0;t<=edge;++t)
        {
            const auto& p=m.A[0];
            m.Step(1.f/hz,Approach(EApproach::Malik,t,scale,press,edge,false));
            if (t<press) continue;
            if (m.Phase==EPlay::Shot) { release=t; break; }
            if (t==press)
                TestTrue("Neutral ordinary three",p.Finish==EFinish::Jumper &&
                    !p.PostTurnS && !p.CatchJumper && p.ScoreStyle==EScoreStyle::Ordinary);
            if (t-press<=14*scale)
                TestTrue("No preparatory hop on a stationary gather",
                    p.Hold && !m.Height(0) && p.P.Equals(p.Prev,.001));
            if (m.Height(0)>.5f) rose=true;
        }
        TestTrue("Actual jump and original meter",rose && release==(late?324:300)*scale &&
            m.Perfect!=late);
    }
    return passed;
}

CORE_TEST(FadeReach,"Core.FadeReach")
bool FadeReach::RunTest(const FString&)
{
    for (int hz:{60,120}) for (auto path:{EApproach::Malik,EApproach::Nour,EApproach::ValAway})
    {
        FMatch m;
        StartApproach(m,path);
        const int i=path==EApproach::ValAway?3:0,scale=hz/60;
        const int press=(path==EApproach::Nour?244:249)*scale,edge=press+36*scale;
        bool reached=false,secured=false;
        for (int t=0;t<edge;++t)
        {
            const auto& p=m.A[i];
            const auto& pickup=p.FadePickup;
            const float z=m.Z,phase=m.DribbleBeat.Phase;
            m.Step(1.f/hz,Approach(path,t,scale,press,edge,true));
            if (t<press) continue;
            if (pickup.Waiting && pickup.ReachS>0)
            {
                reached=true;
                TestTrue("Track a live rising bounce on the floor",phase<.36f && m.Z>z &&
                    m.Dribbling && !m.Height(i) && !p.Hold && !p.Committed);
            }
            if (p.Hold)
            {
                secured=true;
                TestTrue("Overlap only the elapsed grounded read",pickup.ReadS<=pickup.WaitS &&
                    pickup.ReadS<=m.T.ReadTime && phase>=.36f);
                break;
            }
        }
        TestTrue("Downstroke receives a reach, rising entry stays direct",
            secured && reached==(path!=EApproach::ValAway));
    }
    return passed;
}
