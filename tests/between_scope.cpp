#include "roster/roster.h"
#include "fixture.h"
#include "StrokeView.h"

CORE_TEST(BetweenScope,"Core.BetweenScope")
bool BetweenScope::RunTest(const FString&)
{
    for (int side:{0,1}) for (int rate:{1,2}) for (bool kira:{false,true})
    {
        FName six[]={kira?"kira":"kenzo","nour_el_sayed","kai","camille_laurent","amara_okafor","soraia_vance"};
        if (side) for (int j=0;j<3;++j) Swap(six[j],six[j+3]);
        FMatch m;
        m.Start(side,side?7:1,six,180,false);
        RimBridge::ConfigureMatch(m,false);
        RimBridge::ConfigureLive(m);
        const float dt=1.f/(60*rate);
        const int press=260*rate;
        auto prev=StrokeView::Read(m);
        int floors=0,grips=0;
        bool load=false;
        for (int t=0;t<=315*rate;++t)
        {
            FCommands c;
            c.Analog=true;
            const float axis=t>=276*rate?-1.f:t>=110*rate && t<press?.8f:0.f;
            c.Move=V2(side?-axis:axis,0);
            if (t==press)
            {
                c.Pick=c.ScoreMove=true;
                c.Take=SigMoves::ETake::DirectQuick;
                TestTrue("Approach is still the ordinary stroke",prev.Hand==0 &&
                    prev.Stage==StrokeView::EStage::OrdinaryDown && !m.Split.Stage);
            }
            c.Shoot=t==276*rate;
            c.ShootHeld=t>=276*rate;
            m.Step(dt,c);
            auto now=StrokeView::Read(m,&prev,dt);
            if (t==press)
            {
                TestTrue("No horizontal impulse on acquisition",(now.Velocity-prev.Velocity).Size()<.001);
                TestEqual("Continue descending under gravity",now.Vz,prev.Vz-4.905*dt,.001);
            }
            if (t>=press)
            {
                TestTrue("Supported stroke resolves",now.Stage!=StrokeView::EStage::Unresolved);
                if (now.Stage==StrokeView::EStage::Load && !load)
                {
                    TestTrue("Load meets rising ball",now.Vz>0 && now.Hand!=0 && m.Height(side*3)==0);
                    load=true;
                }
                floors+=now.SplitFloor;
                grips+=now.Received && now.Stage==StrokeView::EStage::Receive;
            }
            prev=now;
        }
        TestTrue("One split and opposite receipt",load && floors==1 && grips==1);
    }
    return passed;
}
