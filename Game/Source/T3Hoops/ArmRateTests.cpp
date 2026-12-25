#include "ArmRate.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmRateTest,"T3.Stride.ArmRate",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArmRateTest::RunTest(const FString&)
{
    using namespace ArmRate;
    FChain Rest;
    for (int J=0;J<4;++J)
        Rest.Joint[J]=FTransform(FVector(J==0 ? 0 : J==1 ? 16 : 30,0,0));
    for (int Hz:{30,60,120})
    {
        const double Dt=1./Hz;
        for (int Bone=0;Bone<4;++Bone)
        {
            FChain Reach=Rest;
            Reach.Joint[Bone].SetRotation(FQuat(FVector::UpVector,2.6));
            FChange Delta;
            FProbe Raw, Output;
            Raw.Observe(Rest,Dt,Delta);
            TestTrue(TEXT("Unfiltered jump exceeds the budget"),(Raw.Observe(Reach,Dt,Delta)&1)!=0);
            Raw.Observe(Rest,Dt,Delta);
            TestTrue(TEXT("Repeated reversals fail"),(Raw.Observe(Reach,Dt,Delta)&2)!=0);
            FHistory Current, Next;
            Current.Follow(Next,Rest,Dt,false);
            Output.Observe(Rest,Dt,Delta);
            for (int N=0;N<Hz;++N)
            {
                const auto& Target=N<8 && N%2 ? Rest : Reach;
                Next.Follow(Current,Target,Dt,N<=8);
                TestEqual(TEXT("Transition stays within budget"),Output.Observe(Next.Pose,Dt,Delta),0);
                Current=Next;
            }
            TestTrue(TEXT("Converges without permanently trailing the pose"),
                Current.Pose.Joint[Bone].Equals(Reach.Joint[Bone],.0001));
            Next.Follow(Current,Rest,Dt,true,true);
            TestTrue(TEXT("Solved swat remains on the ball"),Next.Pose.Joint[Bone].Equals(Rest.Joint[Bone],.0001));
            FHistory Recovery;
            Recovery.Follow(Next,Reach,Dt,true);
            TestTrue(TEXT("Recovery starts from contact"),FChange(Rest,Recovery.Pose,Dt).Ratio<=1.005);
            Next.Follow(Current,Rest,0,true);
            TestTrue(TEXT("Frozen clock holds the pose"),Next.Pose.Joint[Bone].Equals(Reach.Joint[Bone],.0001));
        }
    }
    return true;
}
#endif
