#include "CardState.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCardRecoveryTest,"T3.HUD.ChargeAndRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCardRecoveryTest::RunTest(const FString&)
{
    // Force the two counters from the review without relying on evolving AI choices.
    const FName Lineups[][4]={
        {"sina_taufa","nour_el_sayed","ji_yeon_park","freya_lindqvist"},
        {"dani_reyes","saran_batbayar","ji_yeon_park","nour_el_sayed"}};
    for (int N=0; N<2; ++N)
    {
        FMatch M;
        const int Victim=N ? 2 : 0, Defender=Victim^3;
        M.Start(-1,N ? 42 : 13,Lineups[N]);
        M.Gain(Victim);
        M.Live=5;
        for (auto& Q:M.A) Q.Cancel();
        auto& H=M.A[Victim];
        auto& P=M.A[Defender];
        const V2 Rim=M.Rim(M.Team), Axis(FMath::Sign(Rim.X),0);
        H.P=Rim-Axis*4.;
        H.Committed=!N;
        H.Meter=M.Data[Victim].UltimateCost;
        P.P=Rim-Axis*2.;
        P.Face=-Axis;
        P.Plant=M.T.PlantTime;
        P.Pinch=M.Data[Defender].UltimateArmS;
        M.A[M.Teammates(Defender)[0]].Pinch=P.Pinch;
        P.Meter=M.Data[Defender].UltimateCost;
        const FString Name=M.Data[Defender].UltimateName;
        TestTrue(Name+TEXT(" available"),FCardState(M,Defender).CanFire);
        TestTrue(Name+TEXT(" committed"),M.Commit(Defender,Axis));
        const FCardState Down(M,Victim);
        TestTrue(Name+TEXT(" keeps full charge"),Down.Full && Down.Recovering);
        TestFalse(Name+TEXT(" no invitation"),Down.CanFire || Down.Skill || Down.Energized);
        M.Victims=0;
        H.Down=H.Lock=0;
        M.Grace=1;
        const FCardState Grace(M,Victim);
        TestTrue(Name+TEXT(" grace"),Grace.Full && Grace.Guarded && !Grace.Recovering && !Grace.CanFire);
        TestFalse(Name+TEXT(" defense exempt"),FCardState(M,Defender).Guarded);
    }
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimateBlockerTest,"T3.HUD.UltimateBlocker",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The ready pulse and the dimmed reason must agree with gameplay for every kit.
bool FUltimateBlockerTest::RunTest(const FString&)
{
    static const TCHAR* Heroes[]={TEXT("val_kovacs"),TEXT("camille_laurent"),TEXT("dani_reyes"),TEXT("ji_yeon_park"),
        TEXT("amara_okafor"),TEXT("mina_takahashi"),TEXT("soraia_vance"),TEXT("freya_lindqvist"),TEXT("sina_taufa"),
        TEXT("ishani_menon"),TEXT("luana_ferraz"),TEXT("tala_dizon"),TEXT("defne_aksoy"),TEXT("nadege_pierre_louis"),
        TEXT("saran_batbayar"),TEXT("nour_el_sayed")};
    constexpr int Count=UE_ARRAY_COUNT(Heroes);
    int Legal=0,Checked=0;
    for (int N=0;N<Count;++N)
    {
        FName Names[FMatch::MaxPlayers];
        for (int J=0;J<6;++J) Names[J]=Heroes[(N+J*3)%Count];
        FMatch M;
        M.Start(-1,77+N,Names,180,true,FString(),3);
        M.ConfigureQuickMatch();
        FRandomStream Rng(1000+N);
        const double Half=FMath::Abs(M.Rim(0).X);
        for (int Trial=0;Trial<240;++Trial)
        {
            const int Caster=Trial%2 ? 0 : 3;
            const int H=Rng.RandRange(0,5);
            M.Gain(H);
            M.Grace=0;
            M.Victims=0;
            M.Live=M.ControlAt=10;
            M.Takeaway=Rng.FRand()<.5f ? 9.5f : 0.f;
            for (auto& Q:M.A)
            {
                Q.Cancel();
                Q.P=V2(Rng.FRandRange(-Half,Half),Rng.FRandRange(-7,7));
                Q.Face=V2(Rng.FRandRange(-1,1),Rng.FRandRange(-1,1)).GetSafeNormal();
                Q.Caught=Rng.FRandRange(0,3);
                Q.Pinch=Rng.FRandRange(0,1);
                Q.Plant=Rng.FRandRange(0,1);
            }
            auto& Handler=M.A[H];
            Handler.Committed=Rng.FRand()<.3f;
            Handler.Hold=Rng.FRand()<.3f ? Rng.FRandRange(0,.5f) : 0.f;
            const auto& D=M.Data[Caster];
            M.A[Caster].Meter=Rng.FRand()<.85f ? M.ChargeCost(Caster,true) : 0;
            // Near the attacking rim often enough that every kit sees a few legal windows.
            if (Rng.FRand()<.6f)
            {
                const V2 Hoop=M.Rim(M.Team);
                Handler.P=Hoop-V2(FMath::Sign(Hoop.X),0)*Rng.FRandRange(1,9)+V2(0,Rng.FRandRange(-2,2));
                M.A[Caster].P=Handler.P+V2(FMath::Sign(Hoop.X),0)*Rng.FRandRange(.5f,2.5f);
                M.A[Caster].Face=(Handler.P-M.A[Caster].P).GetSafeNormal();
            }
            M.Ball=Handler.P;
            const V2 Move=Rng.FRand()<.5f ? V2::ZeroVector : V2(Rng.FRandRange(-1,1),Rng.FRandRange(-1,1)).GetSafeNormal();
            const bool Can=M.CanUltimate(Caster,Move);
            const FString Why=M.UltimateBlocker(Caster,Move);
            ++Checked;
            Legal+=Can;
            if (Can!=Why.IsEmpty() || (Why.Len()>14 && Why!=TEXT("after the inbound")))
            {
                AddError(FString::Printf(TEXT("%s trial %d can=%d reason='%s'"),*D.UltimateName,Trial,Can,*Why));
                return false;
            }
            const FCardState Card(M,Caster,Move);
            if (Card.Full && !Card.CanFire ? Card.Blocker.IsEmpty() : !Card.Blocker.IsEmpty())
            {
                AddError(FString::Printf(TEXT("%s card full=%d fire=%d blocker='%s'"),*D.UltimateName,Card.Full,Card.CanFire,*Card.Blocker));
                return false;
            }
        }
    }
    AddInfo(FString::Printf(TEXT("UltimateBlocker agreed on %d states, %d legal"),Checked,Legal));
    TestTrue(TEXT("Random states include legal Ultimates"),Legal>0);

    // Named reasons for the two situations from the r12 playtest.
    FName Names[FMatch::MaxPlayers]={"sina_taufa","dani_reyes","val_kovacs","mina_takahashi","amara_okafor","freya_lindqvist"};
    FMatch M;
    M.Start(-1,5,Names,180,true,FString(),3);
    M.ConfigureQuickMatch();
    M.Live=M.ControlAt=10;
    for (auto& Q:M.A) Q.Cancel();
    M.A[0].Meter=M.ChargeCost(0,true);
    M.A[3].Meter=M.ChargeCost(3,true);
    M.Grace=0;
    M.Gain(1);
    M.Grace=0;
    TestEqual(TEXT("Offense Ultimate off the ball"),M.UltimateBlocker(0,{}),FString(TEXT("needs ball")));
    TestTrue(TEXT("Mina is a defense kit"),!M.Data[3].UltimatePoints);
    TestEqual(TEXT("Defense Ultimate waits for the handler to commit"),M.UltimateBlocker(3,{}),FString(TEXT("wait for move")));
    M.Gain(4);
    M.Grace=0;
    TestEqual(TEXT("Offense Ultimate on defense"),M.UltimateBlocker(0,{}),FString(TEXT("on defense")));
    TestEqual(TEXT("Defense Ultimate on offense"),M.UltimateBlocker(3,{}),FString(TEXT("on offense")));
    const FCardState Card(M,0);
    TestTrue(TEXT("Charged but illegal card is steady with a reason"),Card.Full && !Card.CanFire && Card.Blocker==TEXT("on defense"));
    return true;
}
#endif
