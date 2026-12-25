#include "Match.h"
#include "CardState.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// 19 Dec (director): a person's offensive Ultimate never fires by itself. Orbital Three, Seismic Slam and
// Air Mail were AUTO cards; for a person they now wait for the Ultimate button, which fires on that tick.
// CPU athletes still fire every charged, legal Ultimate, and defensive AUTO answers stay automatic.
// FCardState::Full (charged) and CanFire (the press fires now) must match what the press actually does.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FManualOffenseTest,"T3.Ultimates.ManualOffense",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FManualOffenseTest::RunTest(const FString&)
{
    // Every row: offensive cards never fire alone for a person; defensive AUTO rows still do.
    const FName Heroes[]={"val_kovacs","dani_reyes","ji_yeon_park","ishani_menon","luana_ferraz","tala_dizon",
        "camille_laurent","sina_taufa","nour_el_sayed","amara_okafor","mina_takahashi","soraia_vance",
        "freya_lindqvist","defne_aksoy","nadege_pierre_louis","saran_batbayar"};
    int OffensiveAuto=0;
    for (int Offset=0;Offset<16;Offset+=6)
    {
        FName Six[6];
        for (int K=0;K<6;++K) Six[K]=Heroes[(Offset+K)%16];
        FMatch Rows;
        Rows.Start(0,119,Six,180,false,FString(),3);
        for (int I:Rows.Players())
        {
            const auto& D=Rows.Data[I];
            const FString Name=D.Id.ToString();
            if (D.UltimatePoints)
            {
                TestFalse(Name+TEXT(" offensive card waits for a person's press"),FMatch::AutoForPerson(D));
                if (Offset+I<16 && D.Trigger=="Auto") ++OffensiveAuto;
            }
            else TestEqual(Name+TEXT(" defensive card keeps its mode"),FMatch::AutoForPerson(D),D.Trigger=="Auto");
        }
    }
    TestEqual(TEXT("Orbital Three, Seismic Slam and Air Mail are the offensive AUTO rows"),OffensiveAuto,3);

    // Camille's Orbital Three off a fresh catch: charged and legal on the first tick.
    const FName Lineup[]={"camille_laurent","val_kovacs","luana_ferraz","amara_okafor","mina_takahashi","soraia_vance"};
    auto Stage=[&](FMatch& M,int Selected)
    {
        M.Start(0,119,Lineup,180,false,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.A[0].P=M.Ball=M.Rim(M.Team)*.5;
        M.Live=M.ControlAt=M.Takeaway=2;
        M.Grace=0;
        M.MadePossession=M.MadeBackcourt=false;
        M.Selected=Selected;
        M.A[0].Caught=0;
        M.A[0].Meter=M.ChargeCost(0,true);
    };
    FCommands None, Press;
    Press.Ultimate=true;
    {
        FMatch M;
        Stage(M,0);
        if (!TestEqual(TEXT("Orbital Three kit"),M.Data[0].UltimatePrimary,FString(TEXT("ApexThree"))) ||
            !TestTrue(TEXT("Camille is the person's athlete"),M.HumanControlled(0) && !M.AutoUltimate(0)))
            return false;
        const FCardState Ready(M,0);
        if (!TestTrue(TEXT("Charged and fireable on the press (") + M.UltimateBlocker(0,{}) + TEXT(")"),
            Ready.Full && Ready.CanFire && M.CanFireUltimate(0,{})))
            return false;
        FMatch Pressed=M;
        for (int Frame=0;Frame<6;++Frame) M.Step(1.f/60,None);
        TestEqual(TEXT("No auto-cast without the press"),M.SpecialGrants[0],0);
        TestTrue(TEXT("Still charged, no tell"),M.CanAfford(0,true) && M.Phase!=EPlay::Tell);
        // The card still says "press now", and the press fires on that tick.
        const FCardState Waiting(M,0);
        TestTrue(TEXT("Card still pulses while waiting"),Waiting.Full && Waiting.CanFire==M.CanFireUltimate(0,{}));
        if (TestTrue(TEXT("Still legal after waiting"),Waiting.CanFire))
        {
            M.Step(1.f/60,Press);
            TestTrue(TEXT("Press fires after waiting"),M.SpecialGrants[0]==1 && M.Caller==0);
        }
        Pressed.Step(1.f/60,Press);
        TestTrue(TEXT("Press fires on the first tick"),
            Pressed.SpecialGrants[0]==1 && Pressed.Caller==0 && !Pressed.CanAfford(0,true));
    }
    {
        // Same play with Camille on CPU control: AI fires its charged, legal Ultimate as before.
        FMatch M;
        Stage(M,1);
        TestFalse(TEXT("Teammate selected: Camille is CPU"),M.HumanControlled(0));
        M.Step(1.f/60,None);
        TestTrue(TEXT("CPU fires without a press"),M.SpecialGrants[0]==1 && M.Caller==0);
    }
    {
        // Charged but blocked: the card stays solid (Full) without the pulse, and a press does nothing.
        FMatch M;
        Stage(M,0);
        // 3v3 has no catch timer for Orbital Three any more; the backcourt is what blocks it.
        M.A[0].Caught=M.Data[0].UltimateCatchS+1.f;
        TestTrue(TEXT("Long after the catch, still fireable in the frontcourt"),M.CanFireUltimate(0,{}));
        M.A[0].P=M.Ball=-M.Rim(M.Team)*.5;
        const FCardState Blocked(M,0);
        TestTrue(TEXT("Charged, not fireable, with a reason"),Blocked.Full && !Blocked.CanFire && !Blocked.Blocker.IsEmpty());
        TestFalse(TEXT("Press gate agrees"),M.CanFireUltimate(0,{}));
        M.Step(1.f/60,Press);
        TestEqual(TEXT("Blocked press spends nothing"),M.SpecialGrants[0],0);
    }
    {
        // Defensive AUTO for a person: Hijack answers a committed attempt with no press.
        FMatch M;
        Stage(M,4);
        auto& Guard=M.A[4];
        Guard.Meter=M.ChargeCost(4,true);
        Guard.P=M.A[0].P+V2(1,0);
        Guard.Face=V2(-1,0);
        M.A[0].Hold=M.T.ReadTime;
        M.A[0].Committed=true;
        M.A[0].Meter=0;
        TestTrue(TEXT("Mina is the person's athlete and stays automatic"),M.HumanControlled(4) && M.AutoUltimate(4));
        if (TestTrue(TEXT("Hijack legal (") + M.UltimateBlocker(4,{}) + TEXT(")"),FCardState(M,4).CanFire))
        {
            M.Step(1.f/60,None);
            TestEqual(TEXT("Defensive AUTO fires without a press"),M.SpecialGrants[4],1);
        }
    }
    return true;
}
#endif
