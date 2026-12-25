#include "PassBoundary.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioPassBoundsTest,"T3.Trio.PassBounds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioPassBoundsTest::RunTest(const FString&)
{
    for (int Side:{0,-1})
    {
        FMatch M;
        M.Start(Side,404,nullptr,180,false,FString(),3);
        M.Gain(0);
        M.A[0].P={};
        auto& Q=M.A[1];
        const V2 Corner(M.T.Length*.5,M.T.Width*.5);
        const double Inset=M.T.Decision.ArrivalM;
        TestTrue(TEXT("Positive playable margin"),Inset>0);
        for (double X:{-1.,0.,1.})
        for (double Y:{-1.,0.,1.})
        {
            if (!X && !Y) continue;
            Q.P={X*Corner.X,Y*Corner.Y};
            Q.Velocity=V2(X,Y)*8.;
            const V2 Expected(X*(Corner.X-Inset),Y*(Corner.Y-Inset));
            TestTrue(TEXT("All four lines and corners inset"),M.Lead(Q).Equals(Expected,1.e-5));
            for (bool Lob:{false,true})
            {
                FMatch Flight=M;
                Flight.BeginPass(0,Lob,{},1,true);
                TestTrue(TEXT("Pad and CPU hit the same legal target"),Flight.Phase==EPlay::Pass &&
                    Flight.PassReceiver==1 && Flight.Goal.Equals(Expected,1.e-5));
            }
        }
        Q.P={1,2};
        Q.Velocity={0,2};
        const auto& R=M.T.SharedReference;
        TestTrue(TEXT("Interior lead unchanged"),M.Lead(Q).Equals(
            Q.P+(Q.Velocity*R.PassLeadS).GetClampedToMaxSize(R.PassLeadCapM),1.e-5));
    }
    return true;
}
#endif
