#include "Match.h"
#include "FrameMods.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrameBlockTest,"T3.Block.Frame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrameBlockTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    const int J=M.First(1);
    auto& Q=M.A[J];
    Q.NormalJump=true;
    Q.Air=M.T.BlockStart-.03f-.03f;
    const float Base=M.T.Reach+.18f+.005f*M.Data[J].Block+.003f*M.Data[J].Power;
    auto Radius=[&]()
    {
        const FVector Hand(Q.P+Q.Face*M.T.HandOffset,M.T.Hand+M.AirHeight(Q));
        float Gap;
        return -M.HandGap(J,Q,Hand,Hand,false,Gap);
    };
    Q.ForwardRig=false;
    TestEqual(TEXT("Guard vertical gap unchanged"),M.ContestShortfall(J,.3f),.3f);
    TestFalse(TEXT("Guard still winding up"),M.BlockActive(Q));
    const float Early=Q.Air;
    auto Meets=[&](float Age,float Distance,bool Fade=false)
    {
        Q.Air=Age;
        const FVector Ball(Q.P+Q.Face*M.T.HandOffset+V2(Distance,0),M.T.Hand+M.AirHeight(Q));
        float Gap;
        return M.BlockActive(Q) && M.HandGap(J,Q,Ball,Ball,Fade,Gap)<=0;
    };
    TestTrue(TEXT("Extra reach connects in both added timing bands"),
        Meets(M.T.BlockStart-.02f,Base-.05f) && Meets(M.T.BlockEnd+.02f,Base-.05f));
    TestFalse(TEXT("Late jump misses"),Meets(M.T.BlockEnd+.04f,Base-.05f));
    TestFalse(TEXT("Out of range misses"),Meets(.3f,Base+.1f));
    TestFalse(TEXT("Fadeaway still shortens reach"),Meets(.3f,Base*.9f,true));
    Q.Air=Early;
    TestEqual(TEXT("Guard reach unchanged"),Radius(),Base);
    Q.ForwardRig=true;
    TestTrue(TEXT("One vertical credit"),FMath::IsNearlyEqual(M.ContestShortfall(J,.3f),.16f,1.e-6f));
    TestEqual(TEXT("Shortfall cannot become horizontal reach"),M.ContestShortfall(J,.1f),0.f);
    TestTrue(TEXT("Forward active at early edge"),M.BlockActive(Q));
    TestTrue(TEXT("One reach bonus"),FMath::IsNearlyEqual(Radius(),Base+.15f));
    Q.Air-=.001f;
    TestFalse(TEXT("No double advance"),M.BlockActive(Q));
    Q.Air=M.T.BlockEnd+.031f;
    TestFalse(TEXT("Same closing edge"),M.BlockActive(Q));
    Q.Air=M.T.BlockStart-.01f;
    for (int Kind=0;Kind<4;++Kind)
    {
        Q.NormalJump=Kind!=0; // Counter trials clear NormalJump.
        Q.Roof=Kind==1;
        Q.Chasing=Kind==2 ? .1f : 0.f;
        Q.RearClaw=Kind==3;
        Q.ForwardRig=false;
        const float Special=Radius();
        Q.ForwardRig=true;
        TestEqual(TEXT("Special reach unchanged"),Radius(),Special);
        TestFalse(TEXT("Special timing unchanged"),M.BlockActive(Q));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrameRimTest,"T3.Block.FrameRim",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrameRimTest::RunTest(const FString&)
{
    const FName Names[]={"val_kovacs","camille_laurent","dani_reyes","amara_okafor","sina_taufa","ishani_menon"};
    FMatch Base;
    Base.Start(-1,73,Names,180,false,FString(),3);
    Base.Gain(0);
    Base.Live=2;
    auto& H=Base.A[0];
    H.Face=V2(1,0);
    H.P=Base.Rim(0)-H.Face*1.65;
    H.Lay=.3f;
    H.Finish=EFinish::Lay;
    Base.Ball=H.P;
    Base.Z=Base.T.Hand;
    constexpr float Dt=1.f/60;
    int Hits[3]={};
    for (int Rig=0;Rig<3;++Rig)
    for (double Gap:{.95,1.15,1.35,1.55})
    for (float Delay:{.09f,.13f,.17f,.21f,.25f})
    {
        auto M=Base;
        auto& Q=M.A[3];
        Q.ForwardRig=Rig!=0;
        // FRAME_BALANCE #3 diagnostic. This copy only attempts an ordinary block.
        // Replace the configured increment without touching the shared frame row.
        if (Rig==2) M.T.Reach+=.08f-FrameMods(true).BlockReachM;
        Q.Face=-H.Face;
        Q.P=H.P+H.Face*Gap;
        M.Shoot();
        M.Travel(Delay);
        M.BeginJump(3,{},Dt,false);
        for (int Frame=0;Frame<24 && M.Phase==EPlay::Shot;++Frame)
        {
            M.Act(3,{},Dt);
            M.Travel(Dt);
        }
        Hits[Rig]+=M.Swat.Active(M) && M.Swat.Player==3;
    }
    UE_LOG(LogTemp,Display,TEXT("FRAME RIM paired=20 guard=%d forward=%d forward08=%d"),Hits[0],Hits[1],Hits[2]);
    TestTrue(TEXT("Smaller reach cannot add stops"),Hits[2]<=Hits[1]);
    TestTrue(TEXT("Rim sample includes contact and misses"),Hits[1]>0 && Hits[1]<20);
    return true;
}
#endif
