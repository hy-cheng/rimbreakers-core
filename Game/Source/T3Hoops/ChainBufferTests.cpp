#include "Match.h"
#include "DribbleRead.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// 3v3 (Critic b0018): a human B pressed late in a dribble move is buffered and chains at the move's
// chain point, so a follow-up press never meets a dead gap (FMatch::BufferChain).
namespace ChainBufferTest
{
static void Set(FMatch& M,const FName (&Six)[6])
{
    M.Start(0,119,Six,180,false,FString(),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live=5;
    M.Passives=true;
    M.Selected=0;
    for (int J=1; J<6; ++J) M.A[J].P=V2(-6+J,4);
    for (auto& Band : M.T.HandleBands) Band.StartPct=Band.EndPct=0; // no self-fumble in the timing check
    auto& P=M.A[0];
    P.P=M.Rim(0)-V2(2,0);
    P.Face={1,0};
}

static void Tick(FMatch& M,const FCommands& C)
{
    constexpr float Dt=1.f/60;
    M.Live+=Dt;
    M.Act(0,C,Dt);
}

// Where the buffered press leaves the source: its cancel window's end, else its resolve.
static float ChainAt(const FMatch& M,FName Clip)
{
    const auto& Timing=M.MoveTiming(Clip);
    return Timing.ChainCancelEndS>0 ? Timing.ChainCancelEndS : Timing.BreakResolveS;
}

// Tick with no input until the move reaches Age.
static void Until(FMatch& M,float Age)
{
    for (int K=0; K<240 && M.A[0].CrossAge>0 && M.A[0].CrossAge<Age; ++K) Tick(M,{});
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChainBufferTest,"T3.Rules.ChainBuffer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FChainBufferTest::RunTest(const FString&)
{
    using namespace ChainBufferTest;
    FCommands B;
    B.Pick=true;
    const float From=DribbleRead::Rules().ChainBufferFrom;
    TestTrue(TEXT("The buffer opens in the move's second half or earlier"),From>0 && From<=.5f);

    // A plain handler: an early B is dropped as before, a late one chains at the chain point.
    {
        const FName Six[6]={"mina_takahashi","ji_yeon_park","camille_laurent","amara_okafor","ishani_menon","sina_taufa"};
        FMatch M;
        Set(M,Six);
        auto& P=M.A[0];
        Tick(M,B);
        if (!TestTrue(TEXT("B started a dribble move"),P.CrossAge>0 && !P.MoveClip.IsNone())) return false;
        const float First=P.LastCross;
        const FName Source=P.MoveClip;
        const float At=ChainAt(M,Source), Resolve=M.MoveTiming(Source).BreakResolveS;
        TestTrue(TEXT("The source has a chain window before it resolves"),M.MoveTiming(Source).ChainCancelEndS>0 && At<=Resolve);

        Until(M,.8f*From*At);
        Tick(M,B);
        TestFalse(TEXT("A B before the buffer opens is dropped"),P.Link.Queued);
        TestEqual(TEXT("No second move yet"),P.LastCross,First);

        // The Critic's press: about 0.8 s into the crossover.
        Until(M,FMath::Max(From*At,.6f*At)+.02f);
        const float Pressed=M.Live, Age=P.CrossAge;
        Tick(M,B);
        if (!TestTrue(TEXT("A late B is buffered"),P.Link.Queued && P.Link.Plain)) return false;
        TestFalse(TEXT("A buffered B carries no Curtain Call protection"),P.CurtainChain);

        int K=0;
        for (; K<240 && P.LastCross==First; ++K) Tick(M,{});
        if (!TestTrue(TEXT("The buffered B started the next move"),P.LastCross>First)) return false;
        const float Latency=P.LastCross-Pressed, Cadence=P.LastCross-First;
        AddInfo(FString::Printf(TEXT("source=%s at=%.3f resolve=%.3f pressAge=%.3f latency=%.3f cadence=%.3f next=%s"),
            *Source.ToString(),At,Resolve,Age,Latency,Cadence,*P.MoveClip.ToString()));
        TestTrue(TEXT("The next move starts at the chain point, one tick at most later"),Latency<=At-Age+2.f/60+.001f);
        TestTrue(TEXT("Press to next move stays responsive (no 1 s dead gap)"),Latency<=.65f);
        TestTrue(TEXT("The chain cuts the source's tail"),Cadence<Resolve);
        TestTrue(TEXT("The next move is playing"),P.CrossAge>0 || !P.Link.Clip.IsNone());
        TestFalse(TEXT("Still no Curtain Call protection"),P.CurtainChain);
        TestEqual(TEXT("No Curtain Call chain counted"),P.CurtainChains,0);
        // The chain sits inside ResetGapS, so it keeps the repeat penalty or rolls the clean chain.
        TestTrue(TEXT("The chain rolls the repeat penalty or the clean chain"),P.Repeat || P.CleanChain);
    }

    // Ji-yeon: a B buffered before her window becomes her Curtain Call chain when it opens.
    {
        const FName Six[6]={"ji_yeon_park","mina_takahashi","camille_laurent","amara_okafor","ishani_menon","sina_taufa"};
        FMatch M;
        Set(M,Six);
        auto& P=M.A[0];
        Tick(M,B);
        if (!TestTrue(TEXT("Ji-yeon started a dribble move"),P.CrossAge>0)) return false;
        const auto& Timing=M.MoveTiming(P.MoveClip);
        const float First=P.LastCross;
        Until(M,FMath::Max(From*ChainAt(M,P.MoveClip),.6f*ChainAt(M,P.MoveClip))+.02f);
        if (!TestTrue(TEXT("Pressed before her window"),P.CrossAge<Timing.ChainCancelStartS)) return false;
        Tick(M,B);
        TestTrue(TEXT("Her early B is buffered"),P.Link.Queued);
        for (int K=0; K<240 && P.LastCross==First; ++K) Tick(M,{});
        TestEqual(TEXT("It became her Curtain Call chain"),P.CurtainChains,1);
        TestTrue(TEXT("The chained move is protected"),P.CurtainChain);
    }

    // An AI seat keeps the old rule: its mid-move B is not buffered.
    {
        const FName Six[6]={"mina_takahashi","ji_yeon_park","camille_laurent","amara_okafor","ishani_menon","sina_taufa"};
        FMatch M;
        Set(M,Six);
        auto& P=M.A[0];
        Tick(M,B);
        M.Selected=1;
        M.Cpu[0]=true;
        Until(M,.9f*ChainAt(M,P.MoveClip));
        Tick(M,B);
        TestFalse(TEXT("An AI seat's mid-move B is not buffered"),P.Link.Queued);
    }
    return true;
}
#endif
