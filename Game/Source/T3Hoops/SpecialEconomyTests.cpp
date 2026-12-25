#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEarnedBudgetTest,"T3.Specials.EarnedBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FEarnedBudgetTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    M.ConfigureQuickMatch();
    FChargeRules Source;
    if (!TestTrue(TEXT("Charge schema"),Source.Import()) ||
        !TestTrue(TEXT("Cooked charge table matches design"),FChargeRules::StaticStruct()->CompareScriptStruct(
            &Source,&M.ChargeRules(),0))) return false;
    M.Economy.Enabled=true;
    for (int Size:{2,3})
    {
        FMatch Probe=M;
        Probe.TeamSize=Size;
        // Exercise different scales even when the current live tuning is neutral.
        Probe.T.Specials.PairScale=1.25;
        Probe.T.Specials.TrioScale=0.75;
        Probe.T.Specials.FirstTrioMultiplier=2;
        const double ExpectedScale=Size==2 ? 1.25 : 0.75*2;
        TestEqual(TEXT("First charge boost does not stack on refills"),
            Probe.ChargeRules().UltimateGain(Size,Source.Make,true),
            FMath::Min(Source.Ultimate.Cost,int32(Source.Make*(Size==2 ? 1.25 : .75)*Source.RefillMultiplier+.5)));
        Probe.Earn(0,FMatch::Make);
        TestEqual(TEXT("Signature ignores format"),Probe.Charge(0,false),Source.PowerGain(Source.Make));
        TestEqual(TEXT("Ultimate uses this format"),Probe.Charge(0,true),
            int32(Source.Make*ExpectedScale+0.5));
        Probe.Earn(0,FMatch::Make);
        TestEqual(TEXT("Scaled award still deduplicates"),Probe.Charge(0,true),int32(Source.Make*ExpectedScale+0.5));
    }
    M.Gain(0);
    M.Live+=30;
    M.Change(1);
    M.Change(0,true);
    for (int Category:{0,int(FMatch::Timing),int(FMatch::ForcedStumble)})
        M.Award(0,Category,99);
    TestTrue(TEXT("Idle, change, timing, stumble pay nothing"),!M.Charge(0,false) && !M.Charge(0,true));
    for (int Twice=0;Twice<2;++Twice)
    {
        M.Award(0,FMatch::Make,0);
        M.Award(0,FMatch::Assist,0);
        M.Award(0,FMatch::Stop,0);
    }
    TestEqual(TEXT("One award per category"),M.Charge(0,true),FMath::Min(Source.Ultimate.Cost,Source.UltimateGain(2,Source.Make)+Source.UltimateGain(2,Source.Assist)+Source.UltimateGain(2,Source.Stop)));
    const int Cost=Source.Signature.Cost;
    const int First=Source.PowerGain(Source.Make)+Source.PowerGain(Source.Assist)+Source.PowerGain(Source.Stop);
    TestEqual(TEXT("Shared, deduplicated awards"),M.Charge(1,false),First);
    TestEqual(TEXT("Rivals isolated"),M.TeamPower(1),0);
    M.Earn(1,FMatch::Make);
    const int Pool=First+Source.PowerGain(Source.Make);
    TestEqual(TEXT("Teammate contribution"),M.TeamPower(0),Pool);
    int Events=0,Segment=-1;
    M.PowerSpent.AddLambda([&](int Side,int Index){ if (!Side) { ++Events; Segment=Index; } });
    M.Data[0].Id="tala_dizon";
    M.A[0].Fuel=0;
    M.A[0].P=M.Rim(0);
    TestFalse(TEXT("Invalid start"),M.Signature(0,{},1.f/60));
    TestTrue(TEXT("Unspent"),M.Ready(0));
    M.A[0].P-=V2(3,0);
    const int Saved=M.Charge(0,true);
    TestTrue(TEXT("Valid with empty turbo"),M.Signature(0,{},1.f/60));
    TestTrue(TEXT("Separate tracks and change preserved"),M.Charge(0,true)==Saved && M.TeamPower(0)==Pool-Cost && !M.A[0].Fuel);
    TestTrue(TEXT("Only valid spend broadcasts"),Events==1 && Segment==Pool/Cost-1);
    M.Economy.Power[0]=Cost*Source.PowerSegments;
    M.Earn(1,FMatch::Assist);
    TestFalse(TEXT("Same possession"),M.CanSpendPower(0));
    M.SpendSpecial(0,false);
    TestTrue(TEXT("Capacity and rejection"),M.TeamPower(0)==3*Cost && Events==1);
    TestTrue(TEXT("Teammate can spend"),M.CanSpendPower(1));
    M.SpendSpecial(1,false);
    TestTrue(TEXT("Top full segment shattered"),Events==2 && Segment==2 && M.PowerSegmentsFull(0)==2);
    for (int K=0;K<2;++K)
    {
        M.Change(0,true);
        M.SpendSpecial(0,false);
    }
    TestTrue(TEXT("Over three spends, now empty"),Events==4 && !M.TeamPower(0));
    M.OT=true;
    for (int K=0;K<20 && !M.PowerSegmentsFull(0);++K)
    {
        M.Change(0,true);
        M.Earn(1,FMatch::Stop);
    }
    TestTrue(TEXT("Earned refill across OT"),M.CanSpendPower(0));
    M.SpendSpecial(0,false);
    TestEqual(TEXT("Fifth spend"),Events,5);
    M.A[0].Meter=M.A[1].Meter=Source.Ultimate.Cost;
    M.SpendSpecial(1,true);
    M.OT=true;
    M.Change(1,true);
    TestTrue(TEXT("Independent Ultimate in OT"),!M.TeamUsesLeft(0,false) && M.CanAfford(0,true) &&
        !M.CanAfford(1,true) && M.RemainingUses(1,true)==MAX_int32);
    for (int N=0;N<3;++N)
    {
        M.Change(0,true);
        M.Earn(1,FMatch::Make);
        TestEqual(TEXT("Only earned actions accelerate the refill"),M.Charge(1,true),
            Source.UltimateGain(M.TeamSize,Source.Make,true));
        for (int K=0;K<10 && !M.CanAfford(1,true);++K)
        {
            M.Change(0,true);
            M.Earn(1,FMatch::Make);
        }
        TestTrue(TEXT("Earn another full meter"),M.CanAfford(1,true));
        M.SpendSpecial(1,true);
        TestEqual(TEXT("Reset after each activation"),M.Charge(1,true),0);
    }
    M.TeamSize=3;
    M.Economy.Uses[5][true]=1;
    M.A[3].Meter=M.A[4].Meter=Source.Ultimate.Cost;
    TestTrue(TEXT("Independent trio charges"),M.CanAfford(3,true) && M.CanAfford(4,true));
    M.Start(-1,119);
    TestTrue(TEXT("Legacy fresh game"),!M.EarnedSpecials() && M.Ready(0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEarnedPlayTest,"T3.Specials.OutgoingCredit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FEarnedPlayTest::RunTest(const FString&)
{
    FMatch M;
    auto Reset=[&]()
    {
        M.Start(-1,119);
        M.Economy.Enabled=true;
        M.Gain(0);
        M.Live=5;
    };
    Reset();
    const auto& R=M.ChargeRules();
    M.CreditSupport(0,true);
    TestEqual(TEXT("Idle teammate earns nothing"),M.Charge(1,true),0);
    M.Economy.Screener=1;
    M.Economy.ScreenAt=M.Live;
    M.CreditSupport(0,true);
    M.CreditSupport(0,true);
    TestTrue(TEXT("One screen assist, both tracks"),M.Charge(1,true)==R.UltimateGain(M.TeamSize,R.ScreenAssist) && M.TeamPower(0)==R.PowerGain(R.ScreenAssist));
    Reset();
    M.Economy.OffBallM[1]=2;
    M.CreditSupport(0,true);
    TestEqual(TEXT("Active off-ball contribution"),M.Charge(1,true),R.UltimateGain(M.TeamSize,R.SupportPair));
    Reset();
    M.Phase=EPlay::Shot;
    M.Economy.Challenger=3;
    M.RecordBlock(2);
    M.RecordBlock(2);
    M.Loose(2,false);
    TestEqual(TEXT("No credit before recovery"),M.Charge(2,true),0);
    M.Gain(2);
    TestEqual(TEXT("Block beats same player's board"),M.Charge(2,true),R.UltimateGain(M.TeamSize,R.Stop));
    TestEqual(TEXT("Teammate contest"),M.Charge(3,true),R.UltimateGain(M.TeamSize,R.Contest));
    TestEqual(TEXT("Outgoing ID cleared"),M.A[2].Awards,0);
    Reset();
    M.Phase=EPlay::Shot;
    M.Economy.Challenger=2;
    M.Loose(0,true);
    M.Gain(2);
    TestEqual(TEXT("Board beats contest"),M.Charge(2,true),R.UltimateGain(M.TeamSize,R.DefensiveBoard));
    Reset();
    M.Phase=EPlay::Shot;
    M.Economy.Challenger=2;
    M.Loose(0,true);
    M.Gain(0);
    TestEqual(TEXT("No secured miss"),M.Charge(2,true),0);
    M.Points=2;
    M.Phase=EPlay::Shot;
    M.Basket();
    TestEqual(TEXT("Board plus later score"),M.Charge(0,true),R.UltimateGain(M.TeamSize,R.OffensiveBoard)+R.UltimateGain(M.TeamSize,R.Make));
    Reset();
    M.Phase=EPlay::Pass;
    M.PoweredPass=M.LobFlight=true;
    M.Gain(1);
    M.Launch(1,false);
    TestTrue(TEXT("Automatic dunk off powered lob is a direct signature"),M.Economy.Direct);
    M.Basket();
    TestTrue(TEXT("Powered lob and finish pay neither teammate"),!M.Charge(0,true) && !M.Charge(1,true));
    Reset();
    M.Phase=EPlay::Shot;
    M.A[2].Roof=true;
    M.RecordBlock(2);
    M.Loose(2,false);
    M.Gain(3);
    TestTrue(TEXT("Special stop pays only the ordinary rebounder"),!M.Charge(2,true) && M.Charge(3,true)==R.UltimateGain(M.TeamSize,R.DefensiveBoard));
    for (int Case=0;Case<4;++Case)
    {
        Reset();
        M.Phase=EPlay::Pass;
        M.PoweredPass=Case==1;
        M.Gain(1);
        M.A[1].Caught=R.AssistWindowS+(Case==2 ? .01f : 0.f);
        M.Economy.Direct=Case==3;
        if (Case==1) M.Economy.OffBallM[0]=2; // No indirect credit for a powered assist.
        M.Phase=EPlay::Shot;
        M.Points=2;
        M.Basket();
        TestEqual(TEXT("Ordinary assist at boundary only"),M.Charge(0,true),Case==0?R.UltimateGain(M.TeamSize,R.Assist):0);
        TestEqual(TEXT("Special finish cannot fund itself"),M.Charge(1,true),Case==3?0:R.UltimateGain(M.TeamSize,R.Make));
    }
    return true;
}
#endif
