#include "Scouting.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockHuntTest,"T3.Policy.BlockHunt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBlockHuntTest::RunTest(const FString&)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1,119,nullptr,180,true,FString(),3);
    M.Gain(0);
    M.Live=4;
    M.LocalTeams=true;
    for (int I:M.Players())
    {
        M.A[I].Cancel();
        M.A[I].P={-8.,double(I)};
        M.Cpu[I]=true;
    }
    auto& H=M.A[0];
    auto& D=M.A[3];
    H.Face={1,0};
    D.Face=-H.Face;
    D.Fuel=M.T.MaxTurbo;
    H.Fuel=0;
    D.Mark=0;
    D.ForwardRig=false;
    M.Data[3].Power=60;
    auto Read=[&]()
    {
        float Start=0;
        V2 Move{};
        return FPlanRead(M,3).Block(3,false,Start,Move);
    };
    for (bool Rim:{true,false})
    {
        H.P=M.Rim(0)-V2(Rim ? 2.2 : 5.,0);
        D.P=H.P+V2(1.,0);
        M.Ball=H.P;
        H.Committed=true;
        H.Finish=Rim ? EFinish::Power : EFinish::Jumper;
        H.Hold=.1f;
        int Counts[3]={};
        const int Ratings[]={38,72,92};
        for (int K=0;K<3;++K)
        {
            M.Data[3].Block=Ratings[K];
            for (int Id=1;Id<=128;++Id)
            {
                M.Id=Id;
                Counts[K]+=Read();
            }
            TestEqual(TEXT("No re-roll on replan"),Read(),Read());
        }
        UE_LOG(LogTemp,Display,TEXT("BLOCK HUNT rim=%d n=128 low=%d chase=%d high=%d"),int(Rim),Counts[0],Counts[1],Counts[2]);
        TestTrue(TEXT("Block specialists hunt the same shot more often"),
            Counts[0]<40 && Counts[1]>Counts[0]+30 && Counts[2]>Counts[1]+10 && Counts[2]>=100);
        D.P=H.P+V2(0,6);
        TestFalse(TEXT("Out of reach"),Read());
    }
    H.Committed=false;
    H.Hold=0;
    H.Pose="PumpFake";
    H.PoseTime=.2f;
    TestEqual(TEXT("Distant fake cannot draw a jump"),PumpMark(M,true),INDEX_NONE);
    D.P=H.P+V2(.95,0);
    TestTrue(TEXT("Close hunter is baitable through the usual fake read"),
        PumpMark(M,true)==3 && HuntBite(M,3,M.T.Defense.BiteMin)>M.T.Defense.BiteMin && !Read());
    return true;
}
#endif
