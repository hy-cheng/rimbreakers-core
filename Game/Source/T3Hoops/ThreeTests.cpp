#include "Match.h"
#include "Scouting.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FActiveRosterTest,"T3.Roster.ActiveSlots",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FActiveRosterTest::RunTest(const FString&)
{
    FMatch M;
    TestEqual(TEXT("Pairs by default"),M.TeamSize,2);
    for (int Size:{2,3})
    {
        M.Start(0,119,nullptr,0,false,FString(),Size);
        TestEqual(TEXT("Active roster"),M.Players().Num(),2*Size);
        TestEqual(TEXT("Shared regulation"),M.Time,M.T.Regulation);
        TestEqual(TEXT("No phantom seventh player"),M.TeamOf(2*Size),-1);
        TestEqual(TEXT("No teammate for sentinel"),M.Teammates(-1).Num(),0);
        for (int I:M.Players())
        {
            TestEqual(TEXT("Side"),M.TeamOf(I),I/Size);
            TestEqual(TEXT("Outlets"),M.Teammates(I).Num(),Size-1);
            TestEqual(TEXT("Defenders"),M.Opponents(I).Num(),Size);
            M.Owner=I;
            for (bool FirstDefense:{true,false})
            {
                const auto Order=M.ActionOrder(FirstDefense);
                int Mask=0;
                for (int J:Order) Mask|=1<<J;
                TestEqual(TEXT("Every slot once"),Mask,(1<<(2*Size))-1);
                TestEqual(TEXT("No duplicate turns"),Order.Num(),2*Size);
                TestEqual(TEXT("Carrier first"),Order[0],I);
                const int Mirrored=M.First(1-M.TeamOf(I))+I-M.First(M.TeamOf(I));
                TestEqual(TEXT("Opposing slot first"),Order[FirstDefense ? 1 : Size],Mirrored);
                TestEqual(TEXT("Stable outlet order"),Order[FirstDefense ? Size+1 : 1],M.Teammates(I)[0]);
            }
            M.NextReceiver=I;
            M.Restart(M.TeamOf(I));
            TestTrue(TEXT("Separate inbounder"),M.IsTeammate(I,M.Owner));
            TestEqual(TEXT("Requested inbound target"),M.PassReceiver,I);
            if (M.TeamOf(I)==M.Human) TestEqual(TEXT("Follow inbound receiver"),M.Selected,I);
            if (Size==3)
            {
                const auto Outlets=M.Teammates(M.Owner);
                TestTrue(TEXT("Two receiving lanes"),V2::Distance(M.A[Outlets[0]].P,M.A[Outlets[1]].P)>M.T.Gap);
            }
            M.Travel(M.Duration);
            TestEqual(TEXT("Inbounds"),M.Owner,I);
            for (int J:M.Players())
                TestTrue(TEXT("Reciprocal mark"),M.Opponents(J).Contains(M.A[J].Mark) && M.A[M.A[J].Mark].Mark==J);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReceiverRulesTest,"T3.Roster.ReceiverRules",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FReceiverRulesTest::RunTest(const FString&)
{
    for (int Size:{2,3})
        for (int Side:{0,1})
        {
            FMatch M;
            M.Start(Side,119,nullptr,0,false,FString(),Size);
            const int I=M.First(Side);
            M.Gain(I);
            const auto Mates=M.Teammates(I);
            const int J=Mates.Last();
            TestFalse(TEXT("Missing outlet"),M.CanReceive(INDEX_NONE));
            TestFalse(TEXT("Inactive slot"),M.CanReceive(M.PlayerCount()));
            M.FollowReceiver(M.First(1-Side));
            TestEqual(TEXT("Opponent cannot steal the cursor"),M.Selected,I);
            M.A[I].P={};
            for (int K:M.Opponents(I))
            {
                M.A[K].P=M.A[K].Prev=V2(-8,0);
                M.Data[K].Pace=50;
            }
            for (int K:Mates)
            {
                M.Data[K].Pace=60;
                M.A[K].P={3,0};
            }
            M.Data[M.Opponents(I).Last()].Pace=70;
            TestEqual(TEXT("Coverage includes last rival"),HoopsAI::GateCoverage(M,I).ShowM,3.2);
            M.Data[J].Pace=80;
            TestEqual(TEXT("Coverage includes last guard"),HoopsAI::GateCoverage(M,I).ShowM,3.9);
            M.BeginPass(I,false,{},J);
            TestEqual(TEXT("Flight bound before fall"),M.PassReceiver,J);
            M.A[J].Down=1;
            TestFalse(TEXT("Fallen receiver"),M.CanReceive(J));
            const int Fallback=Mates.Num()>1 ? Mates[0] : INDEX_NONE;
            TestEqual(TEXT("Only an available teammate may fill in"),M.PassChoice(I,{},J),Fallback);
            M.Elapsed=M.Duration;
            M.PassFlight(1,M.Duration);
            TestTrue(TEXT("Reachable backup catches or ball comes loose"),Fallback==INDEX_NONE ?
                M.Phase==EPlay::Loose : M.Owner==Fallback && M.Selected==Fallback);
            M.Gain(I);
            for (int K:Mates) M.A[K].Down=1;
            M.Data[I].UltimatePrimary="BlindGlassLob";
            M.Data[I].UltimatePartnerRimM=100;
            M.Data[I].UltimateMinLengthM=0;
            TestEqual(TEXT("No fallen relay partner"),M.UltimatePartner(I,{}),INDEX_NONE);
            M.Caller=I;
            M.RelayReceiver=J;
            M.ReleaseUltimate();
            TestTrue(TEXT("A lost relay cannot score"),M.Phase==EPlay::Loose && M.Owner==I && !M.Made);
            M.Gain(I);
            M.A[J].Down=0;
            // 3v3 arc cap: the relay finisher catches inside the arc.
            M.A[J].P=M.A[J].Prev=M.Rim(M.Team)*.75;
            M.Caller=I;
            M.RelayReceiver=J;
            M.ReleaseUltimate();
            TestTrue(TEXT("Follow relay finisher"),M.Owner==J && M.Selected==J && M.Passer==I);
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThreePossessionTest,"T3.Roster.ThirdAthlete",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FThreePossessionTest::RunTest(const FString&)
{
    FName Names[]={"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","luana_ferraz"};
    TestTrue(TEXT("Two legal attacks"),FMatch::ValidTriplets(Names));
    Names[5]="soraia_vance";
    TestTrue(TEXT("Defense flex"),FMatch::ValidTriplets(Names));
    Names[4]="dani_reyes";
    Names[5]="luana_ferraz";
    TestFalse(TEXT("Cannot start three offense"),FMatch::ValidTriplets(Names));
    Names[4]="amara_okafor";
    for (int Side:{0,1})
    {
        FMatch M;
        M.Start(Side,119,Names,0,false,FString(),3);
        const int H=M.First(Side), L=H+1, R=H+2, D=M.First(1-Side)+2;
        M.Gain(H);
        M.Live=1;
        M.A[H].P={};
        M.A[L].P=V2(2,-3);
        M.A[R].P=V2(2,3);
        for (int J:M.Opponents(H)) M.A[J].Prev=M.A[J].P=V2(-8,0);
        for (int J:{L,R})
        {
            TestEqual(TEXT("Aimed pass"),M.PassChoice(H,M.A[J].P.GetSafeNormal()),J);
            TestEqual(TEXT("Aimed switch"),M.SwitchChoice(H,M.A[J].P.GetSafeNormal()),J);
        }
        M.A[L].Down=M.A[R].Down=1;
        TestEqual(TEXT("No eligible switch"),M.SwitchChoice(H,{}),H);
        TestEqual(TEXT("No downed outlet"),M.PassChoice(H),-1);
        M.A[L].Down=M.A[R].Down=0;
        const int Id=M.Id;
        M.BeginPass(H,false,V2(0,-1),R);
        TestEqual(TEXT("Explicit target beats aim"),M.PassReceiver,R);
        M.Elapsed=M.Duration;
        M.PassFlight(1,M.Duration);
        TestEqual(TEXT("Third slot catch"),M.Owner,R);
        TestEqual(TEXT("Control follows catch"),M.Selected,R);
        TestEqual(TEXT("Passer retained"),M.Passer,H);
        TestEqual(TEXT("Catch holds possession"),M.Id,Id);
        M.Phase=EPlay::Loose;
        M.RimHit=true;
        M.Secure(R);
        TestEqual(TEXT("Offensive board retains ID"),M.Id,Id);
        TestEqual(TEXT("Board reset"),M.Clock,M.T.SecondChance);
        M.Gain(D);
        TestEqual(TEXT("Third defender wins once"),M.Id,Id+1);
        M.Gain(D);
        TestEqual(TEXT("Same side recovery"),M.Id,Id+1);
        M.A[D-1].Chain=M.A[D-2].Chain=2;
        M.Points=3;
        M.Basket();
        TestEqual(TEXT("One score"),M.Score[1-Side],3);
        TestEqual(TEXT("Other two streaks broken"),M.A[D-1].Chain+M.A[D-2].Chain,0);
        TestEqual(TEXT("Single restart"),M.Id,Id+2);
        TestEqual(TEXT("Team mask"),M.TeamMask(1),56);
        M.Gain(H);
        M.Passives=true;
        M.Data[H].Id="tala_dizon";
        M.A[D].P=M.A[H].P;
        M.A[D].Air=M.AirTime(M.A[D]);
        M.RecordBlock(D);
        M.Act(D,{},1.f/60);
        TestTrue(TEXT("A real block cannot trigger Paper Wings"),!M.A[H].Buff && !M.A[D].JumpBlocked);
        M.A[D].Air=M.AirTime(M.A[D]);
        M.Act(D,{},1.f/60);
        TestTrue(TEXT("The next missed jump can"),M.A[H].Buff>0);
    }
    return true;
}
#endif
