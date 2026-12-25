#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuickPlayRosterTest,"T3.QuickPlay.AllUltimates",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FQuickPlayRosterTest::RunTest(const FString&)
{
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    auto Ids=Table->GetRowNames();
    if (!TestEqual(TEXT("Roster size"),Ids.Num(),26)) return false;
    Ids.Remove(FName("james")); // No Ultimate to exercise.
    Ids.Sort(FNameLexicalLess());
    for (bool Earned:{false,true})
    for (int N=0; N<Ids.Num(); ++N)
    {
        const bool Scorer=Table->FindRow<FAthleteRow>(Ids[N],TEXT("Ultimate"))->UltimatePoints!=0;
        const int I=Scorer?0:2;
        FName Lineup[4];
        for (int J=0; J<4; ++J) Lineup[J]=Ids[(N+J+Ids.Num()-I)%Ids.Num()];
        FMatch M;
        M.Start(-1,119,Lineup,90,true);
        M.Economy.Enabled=Earned;
        M.Gain(0);
        M.Live=M.ControlAt=M.Takeaway=2;
        auto& P=M.A[I];
        const auto& D=M.Data[I];
        const auto& Kind=D.UltimatePrimary;
        const auto Goal=M.Rim(0);
        auto& H=M.A[0];
        H.P=Goal-V2(4.5,0);
        H.Face=V2(1,0);
        M.A[1].P=Goal-V2(1,1);
        P.Meter=M.ChargeCost(I,true);
        if (Scorer)
        {
            if (Kind=="PartnerMonsterDunk" || Kind=="BlindGlassLob")
                H.P=Goal-V2(8,3.5);
            if (Kind=="SplitLaser") H.P=V2(-2,0);
            if (Kind=="PivotSpinDunk") H.P=Goal-V2(D.UltimateTiming.StartDistanceM,0);
            if (Kind=="ShammgodDunk") H.P=Goal-V2(8,0);
            if (Kind=="DoubleSpinFade") H.P=Goal-V2((D.UltimateMinM+D.UltimateMaxM)*.5,0);
            H.Stationary=1;
            H.Caught=0;
            H.Velocity=V2(3,0);
            M.A[2].P=H.P+V2(2,1);
            M.A[3].P=H.P+V2(2,-1);
        }
        else
        {
            P.P=Goal-V2(2.25,0);
            if (Kind=="RimCatch") H.P=Goal-V2(2.5,0);
            H.Committed=true;
            if (Kind=="ChasePin") { H.Finish=EFinish::Power; P.P=H.P-V2(1,0); }
            if (Kind=="LaneCutOutlet") { M.Phase=EPlay::Pass; M.Origin=H.P; M.Goal=H.P+V2(7,0); }
            P.Face=(H.P-P.P).GetSafeNormal();
            P.Pinch=P.Plant=1;
            M.A[3].Pinch=D.UltimateArmS;
        }
        M.Ball=H.P;
        const FString Name=D.Id.ToString();
        if (!TestTrue(Name+TEXT(" legal activation"),M.Commit(I,V2(1,0)))) continue;
        if (Earned) TestTrue(Name+TEXT(" personal debit"),!M.Charge(I,true) && M.RemainingUses(I^1,true)==MAX_int32);
        if (M.LegendaryFrozen()) M.Step(M.LegendaryDurationS,{});
        if (Scorer)
        {
            for (int K=0; K<330 && M.Phase!=EPlay::Inbound; ++K)
            {
                M.Travel(1.f/60);
                if (!TestFalse(Name+TEXT(" finite flight"),M.Ball.ContainsNaN() || !FMath::IsFinite(M.Z))) return false;
            }
            TestTrue(Name+TEXT(" points and dead ball"),M.Score[0]==D.UltimatePoints && M.Phase==EPlay::Inbound);
            for (int K=0; K<600 && M.Phase==EPlay::Inbound; ++K) M.Step(1.f/60,{});
        }
        TestTrue(Name+TEXT(" transfers possession"),M.Team==1 && M.Owner/2==1 && M.Phase==EPlay::Carry);
        M.Start(-1,97,Lineup,90,true);
        TestTrue(Name+TEXT(" rematch reset"),!M.Victims && !M.Grace && !M.PosterLocked && !M.Repair &&
            M.Phase==EPlay::Inbound && M.Time==90 && !M.Score[0] && !M.Score[1] && M.Data[I].Id==Ids[N]);
    }
    return true;
}
#endif
