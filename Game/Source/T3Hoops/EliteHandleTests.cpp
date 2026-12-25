#include "Match.h"
#include "DribbleRead.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// 3v3 handle skill (director, 19 Dec; DribbleRead.h): clean dribble chains at a chance rising smoothly
// with Handle, ball security and the bite on a clean chain rising from Handle 80 to 99, and the Shammgod
// with no rating gate.
namespace EliteHandleTest
{
// Handler 0 with the ball, his marker (the given Steal) set and square 1 m in front. Guard frame on both, equal Pace.
static int Set(FMatch& M,int Handle,int Guard,int Size=3)
{
    M.Start(0,119,nullptr,180,false,FString(),Size);
    M.Gain(0);
    M.Live=3;
    const int J=M.Opponents(0)[0];
    auto& H=M.A[0];
    auto& Q=M.A[J];
    H.ForwardRig=Q.ForwardRig=false;
    M.Data[0].Handle=Handle;
    M.Data[J].Steal=Guard;
    M.Data[J].Pace=M.Data[0].Pace;
    const V2 Rim=M.Rim(0), Out2=(V2(0,0)-Rim).GetSafeNormal();
    H.P=Rim+Out2*7.;
    H.Face=-Out2;
    H.Velocity={};
    H.Fuel=80;
    H.Mark=J;
    Q.P=H.P-Out2*1.;
    Q.Face=Out2;
    Q.Velocity={};
    Q.Stance=Q.Plant=1.f;
    Q.Fuel=50;
    Q.Mark=0;
    return J;
}

// A crossover, then a second one after the cooldown and inside ResetGapS.
static void Chain(FMatch& M,TFunctionRef<void()> BetweenMoves)
{
    const V2 In=(M.Rim(0)-M.A[0].P).GetSafeNormal(), Side(-In.Y,In.X);
    M.StartCross(0,Side,false);
    BetweenMoves();
    M.Live+=M.T.CooldownS+.01f;
    M.StartCross(0,-Side,false);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEliteHandleChainTest,"T3.Rules.EliteHandleChain",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FEliteHandleChainTest::RunTest(const FString&)
{
    using namespace EliteHandleTest;
    {
        FMatch M;
        Set(M,70,70);
        TestTrue(TEXT("The chain lands after the cooldown and inside ResetGapS"),M.T.CooldownS+.01f<M.T.ResetGapS);
    }
    // Penalty-free chaining is a chance rising smoothly with Handle, no threshold. Each Handle plays the
    // same 300 seeded chains (the clean roll is the chain's first HandleRolls draw), against an equal Steal.
    constexpr int Trials=300;
    float LastChance=-1, LastShare=-1;
    for (int Handle : {40,65,85,92})
    {
        int Clean=0, Bad=0;
        float Chance=0;
        for (int K=0;K<Trials;++K)
        {
            FMatch M;
            const int J=Set(M,Handle,Handle);
            Chance=DribbleRead::CleanChainChance(M,0);
            M.HandleRolls.Initialize(7919*K+17);
            auto& P=M.A[0];
            bool First=true;
            Chain(M,[&]{ First=P.Repeat || P.CleanChain; });
            const float Plain=M.BreakChance(0,J,false), Penalised=M.BreakChance(0,J,true);
            const float Bonus=DribbleRead::Rules().EliteOdds*DribbleRead::Elite(M,0);
            // A clean chain plays as a first move (plus any elite odds); otherwise the repeat penalty applies.
            const bool Right=!First && (P.CleanChain ?
                !P.Repeat && FMath::IsNearlyEqual(M.Odds,FMath::Min(100.f,Plain+Bonus),.001f) :
                P.Repeat && FMath::IsNearlyEqual(M.Odds,Penalised,.001f) && Penalised<Plain);
            Bad+=!Right;
            Clean+=P.CleanChain;
        }
        const float Share=float(Clean)/Trials;
        UE_LOG(LogTemp,Display,TEXT("CLEAN CHAIN handle=%d chance=%.3f share=%.3f (%d of %d)"),Handle,Chance,Share,Clean,Trials);
        const FString Who=FString::Printf(TEXT("Handle %d: "),Handle);
        TestEqual(Who+TEXT("every chain is clean or penalised, never both"),Bad,0);
        TestTrue(FString::Printf(TEXT("%sclean-chain chance rises (%.3f > %.3f)"),*Who,Chance,LastChance),Chance>LastChance);
        TestTrue(FString::Printf(TEXT("%splayed share tracks it (%.3f vs %.3f)"),*Who,Share,Chance),FMath::Abs(Share-Chance)<=.08f);
        TestTrue(FString::Printf(TEXT("%splayed share rises (%.3f > %.3f)"),*Who,Share,LastShare),Share>LastShare);
        LastChance=Chance;
        LastShare=Share;
    }
    {
        FMatch M;
        Set(M,40,40);
        const float Low=DribbleRead::CleanChainChance(M,0);
        M.Data[0].Handle=90;
        const float High=DribbleRead::CleanChainChance(M,0);
        TestTrue(FString::Printf(TEXT("Very rare at 40 (%.3f), near certain at 90 (%.3f)"),Low,High),Low<=.02f && High>=.97f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEliteHandleSecurityTest,"T3.Rules.EliteHandleSecurity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FEliteHandleSecurityTest::RunTest(const FString&)
{
    using namespace EliteHandleTest;
    const auto& R=DribbleRead::Rules();
    // Against a Steal 70 marker. Strip is the chance a reach inside a normal dribble move's exposure
    // window takes the ball (FMatch::Steal); Edge is how much more often the AI bites a clean chain
    // than the same handler's first move.
    float LastStrip=2, LastEdge=-1;
    for (int Handle : {70,75,79,80,81,85,90,92})
    {
        FMatch M;
        const int J=Set(M,Handle,70);
        TestEqual(TEXT("Dribble and AI elite thresholds agree"),R.EliteHandle,M.T.Drive.EliteHandle);
        TestEqual(TEXT("Elite handling starts at 80"),R.EliteHandle,80.f);
        const float Strip=DribbleRead::StripChance(M,0,J);
        const float Unscaled=FMath::Clamp(R.StripBase-R.StripSlope*DribbleRead::Gap(M,0,J),R.StripMin,R.StripMax);
        // The same defender against the same handler's first move and a clean chain.
        auto& P=M.A[0];
        P.CleanChain=false;
        const float FirstBite=1.f-DribbleRead::ReadTrueChance(M,0,J);
        P.CleanChain=true;
        const float Edge=(1.f-DribbleRead::ReadTrueChance(M,0,J))-FirstBite;
        const FString Who=FString::Printf(TEXT("Handle %d: "),Handle);
        UE_LOG(LogTemp,Display,TEXT("ELITE HANDLE handle=%d strip=%.4f unscaled=%.4f firstBite=%.3f chainBite=%.3f"),
            Handle,Strip,Unscaled,FirstBite,FirstBite+Edge);
        if (Handle<=80)
        {
            TestTrue(Who+TEXT("full strip chance"),FMath::IsNearlyEqual(Strip,Unscaled,1e-4f));
            TestTrue(Who+TEXT("no extra bite yet"),FMath::IsNearlyEqual(Edge,0.f,1e-4f));
        }
        else
        {
            TestTrue(FString::Printf(TEXT("%spoke-away falls (%.4f < %.4f)"),*Who,Strip,LastStrip),Strip<LastStrip);
            TestTrue(FString::Printf(TEXT("%sbite on a chain rises (%.3f > %.3f)"),*Who,Edge,LastEdge),Edge>LastEdge);
        }
        if (Handle>=90) TestTrue(FString::Printf(TEXT("%snear-impossible to poke away (%.4f)"),*Who,Strip),Strip<=.03f);
        LastStrip=Strip;
        LastEdge=Edge;
    }
    {
        // An extreme lockdown mismatch keeps working: a locked-down Steal 95 marker on a Handle 75 handler.
        FMatch M;
        const int J=Set(M,75,95);
        M.A[J].GuardState.Handler=0;
        M.A[J].GuardState.RunTarget=-1;
        TestTrue(TEXT("Locked down"),M.IsLockedDown(J));
        TestTrue(TEXT("Lockdown mismatch keeps the full strip chance"),FMath::IsNearlyEqual(DribbleRead::SecureKeep(M,0,J),1.f));
    }
    return true;
}

// Legacy coverage (not a 3v3 gate): other formats keep the repeat rule and the unscaled strip chance.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEliteHandleOtherFormatsTest,"T3.Legacy.EliteHandleOtherFormats",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FEliteHandleOtherFormatsTest::RunTest(const FString&)
{
    using namespace EliteHandleTest;
    FMatch M;
    const int J=Set(M,92,70,2);
    TestTrue(TEXT("2v2 strip chance unscaled, no clean chains"),FMath::IsNearlyEqual(DribbleRead::SecureKeep(M,0,J),1.f) &&
        DribbleRead::CleanChainChance(M,0)==0.f);
    Chain(M,[]{});
    const auto& P=M.A[0];
    TestTrue(TEXT("2v2 keeps the repeat penalty"),P.Repeat && !P.CleanChain &&
        FMath::IsNearlyEqual(M.Odds,M.BreakChance(0,J,true),.001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShammgodAnyHandleTest,"T3.Rules.ShammgodAnyHandle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FShammgodAnyHandleTest::RunTest(const FString&)
{
    // LT+B fires the equipped Shammgod at any Handle, like every other Signature Move.
    for (const TCHAR* Hero : {TEXT("tala_dizon"),TEXT("ji_yeon_park"),TEXT("ishani_menon")})
        for (int Handle : {40,79})
        {
            FMatch M;
            M.Start(0,119,nullptr,180,false,FString(),3);
            M.Gain(0);
            M.Live=3;
            M.Data[0].Id=Hero;
            M.Data[0].Handle=Handle;
            auto& P=M.A[0];
            P.Fuel=80;
            FCommands C;
            C.Pick=C.SigHeld=true;
            M.Act(0,C,1.f/60);
            TestTrue(FString::Printf(TEXT("%s at Handle %d plays the Shammgod for 15 turbo"),Hero,Handle),
                M.SigSlots(0).BId==FName(TEXT("Shammgod")) && P.MoveClip=="UL_Tala_Shammgod" && P.SigId=="Shammgod" &&
                P.CrossAge>0 && P.Fuel==80-M.SigSlots(0).Cost && M.SigSlots(0).Cost==15.f);
        }
    return true;
}
#endif
