#include "roster/roster.h"
#include "Match.h"
#include "fixture.h"

CORE_TEST(FEarnedBudgetTest, "T3.Specials.EarnedBudget")
bool FEarnedBudgetTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false);
    RimRoster::Deal(M);
    M.ConfigureQuickMatch();
    const FChargeRules Source=M.ChargeRules();
    M.Economy.Enabled=true;
    M.Gain(0);
    M.T.Specials.TrioScale=.75;
    M.T.Specials.FirstTrioMultiplier=2;
    const int First=int32(Source.Make*.75*2+.5);
    M.Earn(0,FMatch::Make);
    TestEqual(TEXT("First trio charge"),M.Charge(0),First);
    M.Earn(0,FMatch::Make);
    TestEqual(TEXT("One award per category"),M.Charge(0),First);
    TestEqual(TEXT("First charge boost does not stack on refills"),
        M.ChargeRules().UltimateGain(Source.Make,true),
        FMath::Min(Source.Ultimate.Cost,int32(Source.Make*.75*Source.RefillMultiplier+.5)));
    M.Economy.Uses[5]=1;
    M.A[3].Meter=M.A[4].Meter=Source.Ultimate.Cost;
    TestTrue(TEXT("Independent trio charges"),M.CanAfford(3) && M.CanAfford(4));
    return true;
}
