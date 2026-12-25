#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDunkReachabilityTest,"T3.Rules.DunkReachability",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDunkReachabilityTest::RunTest(const FString&)
{
    FMatch Base;
    Base.Start(-1,119,nullptr,180,true,FString(),3);
    Base.ConfigureQuickMatch();
    Base.Gain(0);
    Base.Live=5;
    Base.Data[0].Finish=90;
    for (int J:Base.Players())
    {
        auto& P=Base.A[J];
        P.Cancel();
        P.P=P.Prev=Base.Rim(1)+V2(1,J-Base.First(1));
        P.Velocity={};
        P.Fuel=Base.T.MaxTurbo;
    }
    FCommands Drive;
    Drive.Move=Base.Rim(0).GetSafeNormal();
    Drive.Shoot=Drive.Turbo=true;
    // The legacy windows overlap here, but an ordinary drive cannot use them.
    auto& P=Base.A[0];
    P.P=P.Prev=Base.Ball=Base.Rim(0)-Drive.Move*5.1;
    P.Face=Drive.Move;
    P.Velocity=Drive.Move*4.;
    TestFalse(TEXT("Legacy overlap outside power range"),Base.CanPowerDunk(0,Drive));
    TestFalse(TEXT("Legacy overlap outside poster range"),Base.PosterRange());
    {
        FMatch Long=Base;
        Long.A[0].P=Long.A[0].Prev=Long.Ball=Long.Rim(0)-Drive.Move*5.85;
        Long.A[0].Velocity=P.Velocity;
        Long.A[0].Face=Drive.Move;
        Long.Act(0,Drive,1.f/60);
        const auto* Track=Long.DunkTrack();
        TestTrue(TEXT("Long breakaway requires an approved timed take"),
            Long.Phase==EPlay::Dunk && Track && Long.DunkLimits.LongClips.Contains(Track->Clip) && !Long.PosterRange());
    }
    // Measure the launch after the RT+X gather across deterministic draws.
    TSet<int> Powers,Pairs;
    FRandomStream Seeds(119);
    for (int N=0; N<512; ++N)
    {
        FMatch M=Base;
        M.DunkRolls.Initialize(Seeds.RandHelper(1000000));
        auto& A=M.A[0];
        A.P=A.Prev=M.Ball=M.Rim(0)-Drive.Move*3.49;
        A.Face=Drive.Move;
        A.Velocity=Drive.Move*(1.8+.3*(N%4));
        for (int Tick=0; Tick<24 && M.Phase==EPlay::Carry; ++Tick)
            M.Act(0,Drive,1.f/60);
        if (!TestTrue(TEXT("Drive reaches dunk"),M.Phase==EPlay::Dunk)) return false;
        if (!TestTrue(TEXT("Ordinary launch stays capped"),M.Distance<=M.T.DunkRadius)) return false;
        if (M.DunkTrack() || M.DunkIndex<0) continue;
        const auto& Take=PowerDunks::Takes[M.DunkIndex];
        if (!TestTrue(Take.Clip,M.Distance>=Take.NearM-1.e-6 && M.Distance<=Take.FarM+1.e-6)) return false;
        TestEqual(TEXT("Launch commits the match take"),M.FinishHistory.Scale(PowerDunks::ClipName(M.DunkIndex)),.3);
        Powers.Add(M.DunkIndex);
        // Supply a normal block at rim contact. Keep the original
        // launch distance, charged turbo and draw stream for TryPoster.
        M.Elapsed=M.Duration-.012f;
        A.P=M.Rim(0)-Drive.Move*.25;
        const int Defender=M.First(1);
        auto& D=M.A[Defender];
        D.P=M.Rim(0);
        D.Air=.3f;
        D.NormalJump=true;
        D.Fuel=10;
        if (!TestTrue(TEXT("Winning rim matchup"),M.TryPoster(Defender))) return false;
        if (M.PosterVariant<0) continue;
        const auto& Pair=PosterPair::Takes[M.PosterVariant];
        if (!TestTrue(Pair.Tag,M.Distance>=Pair.NearM-1.e-6 && M.Distance<=Pair.FarM+1.e-6)) return false;
        TestEqual(TEXT("Contact commits the pair"),M.FinishHistory.Scale(PosterPair::Clip(M.PosterVariant,true,false)),.3);
        Pairs.Add(M.PosterVariant);
        if (Powers.Num()==PowerDunks::Count && Pairs.Num()==int(UE_ARRAY_COUNT(PosterPair::Takes))) break;
    }
    UE_LOG(LogTemp, Display, TEXT("DUNK_REACH 3v3 seed=119 distinctLegacyPowers=%d distinctLegacyPairs=%d"),Powers.Num(),Pairs.Num());
    for (int K=0; K<PowerDunks::Count; ++K)
        TestTrue(PowerDunks::Takes[K].Clip,Powers.Contains(K));
    for (int K=0; K<int(UE_ARRAY_COUNT(PosterPair::Takes)); ++K)
        TestTrue(PosterPair::Takes[K].Tag,Pairs.Contains(K));

    // Public team history is a soft preference, never a veto. Restrict
    // the timed draw to one grip-compatible take, even on repeat.
    const int B=PowerDunks::TrackFor(FName(TEXT("Dunk_B")),3.4);
    const int F=PowerDunks::TrackFor(FName(TEXT("Dunk_F")),3.4);
    if (!TestTrue(TEXT("B/F overlap"),B>=0 && F>=0)) return false;
    for (int K:{1,4})
        TestTrue(TEXT("Comparable base weight in overlap"),PowerDunks::Takes[K].Weight==PowerDunks::Timing(B)->Weight &&
            PowerDunks::Takes[K].Weight==PowerDunks::Timing(F)->Weight);
    Base.FinishHistory.Record("Dunk_B");
    const auto OnlyB=[B](const PowerDunks::FTiming& T){return &T==PowerDunks::Timing(B);};
    auto Control=Seeds;
    Control.FRand();
    TestEqual(TEXT("Lob filter before variety"),PowerDunks::Pick(0,6,3.4,Base.FinishHistory,Seeds,false,false,OnlyB),B);
    TestEqual(TEXT("Exactly one draw"),Seeds.GetCurrentSeed(),Control.GetCurrentSeed());
    Base.FinishHistory.Record(PosterPair::Clip(3,true,false),true);
    TestEqual(TEXT("Protected contact retains stagger only"),PowerDunks::Pick(0,0,3.4,Base.FinishHistory,Seeds,true,true),3);
    return true;
}
#endif
