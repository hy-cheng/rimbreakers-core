#include "Match.h"
#include "Scouting.h"
#include "fixture.h"

CORE_TEST(FHeavyLegsTest, "T3.Rules.HeavyLegs")
bool FHeavyLegsTest::RunTest(const FString&)
{
    FMatch M;
    int Events=0;
    M.OnBlockJump.AddLambda([&](int I,int Stacks,float Fuel)
    {
        TestEqual(TEXT("Accepted defender"),I,3);
        TestEqual(TEXT("Post-jump stacks"),Stacks,M.HeavyLegs(3));
        TestEqual(TEXT("Post-debit turbo"),Fuel,M.Turbo(3));
        ++Events;
    });
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.Live=1;
    auto& D=M.A[3];
    D.P=M.Rim(0);
    D.Face=V2(-1,0);
    D.Fuel=100;
    constexpr float Dt=1.f/60;
    FCommands Y;
    Y.Jump=true;
    auto Trial=M;
    Trial.Act(3,Y,Dt);
    TestEqual(TEXT("Forecast copy has no live listeners"),Events,0);
    for (int N=0;N<=4;++N)
    {
        const int Load=FMath::Min(N,3);
        M.Act(3,Y,Dt);
        TestEqual(TEXT("First is fresh, repeats cap at three"),M.HeavyLegs(3),Load);
        TestEqual(TEXT("One debit per accepted jump"),D.Fuel,100.f-10*(N+1));
        TestTrue(TEXT("Delayed takeoff"),FMath::IsNearlyEqual(M.AirTime(D),M.T.Jump+.04f*Load));
        D.Air=M.BlockOpen(D);
        TestEqual(TEXT("Fresh active window unchanged"),M.BlockActive(D),Load==0);
        D.Air=M.T.Jump*.5f+.04f*Load;
        TestTrue(TEXT("Reduced apex"),FMath::IsNearlyEqual(M.AirHeight(D),M.T.JumpLift*(1-.12f*Load),KINDA_SMALL_NUMBER));
        TestTrue(TEXT("Animation peaks with hands"),FMath::IsNearlyEqual(M.BlockPhase(D),.5f,KINDA_SMALL_NUMBER));
        const FVector Hand(D.P+D.Face*M.T.HandOffset,M.T.Hand+M.AirHeight(D));
        float Gap;
        const float Radius=M.OrdinaryReach(3);
        TestTrue(TEXT("Reduced reach"),FMath::IsNearlyEqual(-M.HandGap(3,D,Hand,Hand,false,Gap),Radius*(1-.12f*Load)));
        D.Air=M.AirTime(D)-Dt*.5f;
        M.Act(3,Y,Dt);
        TestTrue(TEXT("Landing recovery"),FMath::IsNearlyEqual(D.Lock,M.T.Land+.15f*Load));
        M.Act(3,Y,Dt);
        TestEqual(TEXT("Locked input costs nothing"),D.Fuel,100.f-10*(N+1));
        TestEqual(TEXT("One event per accepted jump including repeats"),Events,N+1);
        D.Lock=0;
        M.Live+=1.5f;
    }
    TestFalse(TEXT("AI avoids exhausted jump"),HoopsAI::CanChallenge(M,3));
    const float Last=D.Blocks.Last;
    M.Live=Last+2.99f;
    TestEqual(TEXT("Still loaded"),M.HeavyLegs(3),3);
    for (int N=1;N<=3;++N)
    {
        M.Live=Last+3*N;
        TestEqual(TEXT("Lose one per interval"),M.HeavyLegs(3),3-N);
    }
    M.Act(3,Y,Dt);
    TestEqual(TEXT("Fresh after rest"),M.HeavyLegs(3),0);
    D.Air=0;
    D.NormalJump=false;
    D.Fuel=M.Legs.TurboCost+M.Legs.ReservePerStack-1;
    TestFalse(TEXT("AI budgets for the next pip before it appears"),HoopsAI::CanChallenge(M,3));
    D.Fuel+=1;
    TestTrue(TEXT("A funded repeat is allowed"),HoopsAI::CanChallenge(M,3));
    M.Live+=M.Legs.IntervalS;
    D.Fuel=M.Legs.TurboCost;
    TestTrue(TEXT("Fresh jump needs no extra reserve"),HoopsAI::CanChallenge(M,3));
    return true;
}

CORE_TEST(FBlockBudgetTest, "T3.Rules.HeavyLegsPoster")
bool FBlockBudgetTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.Live=2;
    M.A[0].P=M.Rim(0)-V2(3,0);
    M.A[0].Finish=EFinish::Power;
    M.Launch(0,false);
    M.A[0].P=M.Rim(0)-V2(.25,0);
    auto& D=M.A[3];
    D.P=M.Rim(0);
    D.Face=V2(-1,0);
    D.Fuel=M.A[0].Fuel=60;
    FCommands Y;
    Y.Jump=true;
    constexpr float Dt=1.f/60;
    for (EPlay Phase : {EPlay::Loose,EPlay::Shot})
    {
        auto Board=M;
        Board.Phase=Phase;
        Board.Elapsed=Board.Duration*.95f;
        int Events=0;
        Board.OnBlockJump.AddLambda([&](int,int,float){ ++Events; });
        Board.Act(3,Y,Dt);
        TestEqual(TEXT("No block event on a rebound"),Events,0);
        TestTrue(TEXT("Rebounds free"),Board.A[3].Air>0 && Board.A[3].Fuel==60 && Board.A[3].Blocks.Last<0);
    }
    auto Skill=M;
    Skill.A[3].Blocks={1,3,3};
    Skill.A[3].Roof=true;
    Skill.A[3].NormalJump=true;
    TestTrue(TEXT("Roof ignores fatigue"),Skill.BlockLoad(Skill.A[3])==0 && Skill.AirTime(Skill.A[3])==Skill.SkillAirS);
    TestFalse(TEXT("No initial fuel edge"),M.PosterFuel(M.A[0].Fuel,D.Fuel));
    M.Act(3,Y,Dt);
    TestEqual(TEXT("Block spends before contact"),D.Fuel,50.f);
    TestEqual(TEXT("Normal regen delay"),D.Rest,M.T.RegenDelay);
    auto Recovery = D;
    Recovery.TurboLimit = 60;
    M.RecoverTurbo(Recovery, .25f);
    TestEqual("No early refund during recovery delay", Recovery.Fuel, 50.f);
    Recovery.Rest = 0;
    M.RecoverTurbo(Recovery, .25f);
    TestEqual("A quarter second restores 3.75 fuel", Recovery.Fuel, 53.75f);
    M.RecoverTurbo(Recovery, 1.f);
    TestEqual("Recovery stops at the personal limit", Recovery.Fuel, 60.f);
    D.Air=.30f;
    const auto* Track=M.DunkTrack();
    if (Track)
        D.P=V2(Track->World(M.DunkStart,M.DunkDir,D.ForwardRig,Track->Impact,true));
    M.Elapsed=(Track ? Track->Impact : M.Duration)-Dt;
    M.Travel(Dt);
    TestTrue(TEXT("Paid jump turns a tie into a poster"),M.PosterLocked && M.Posters==1);
    return true;
}
