#include "Scouting.h"

#include "fixture.h"

namespace
{
const FName BringUpSix[] = {"val_kovacs","saran_batbayar","nadege_pierre_louis",
                            "soraia_vance","camille_laurent","amara_okafor"};

void StartBringUp(FMatch &M)
{
    M.Start(-1, 42, BringUpSix, 180, true);
    M.ConfigureQuickMatch();
    M.T.Possession = M.Clock = 12.f;
}
}

CORE_TEST(FOpeningPaceTest, "T3.Policy.Transition.OpeningPace")
bool FOpeningPaceTest::RunTest(const FString &)
{
    FMatch M;
    StartBringUp(M);
    M.Harness = true;
    const auto &B = M.Audit.BringUpAudit;
    // Follow the real tip and any relay. Do not credit an early turnover
    // or a pass still in flight as a frontcourt action.
    for (int Frame = 0; Frame < 16*60 && M.Id <= 1 && !B.Done; ++Frame)
        M.Step(1.f/60, {});
    TestTrue(TEXT("The first possession crosses by four seconds"),
             B.Trip == 1 && B.Inbound && B.Cross >= B.Start && B.Cross - B.Start <= 4.f);
    TestTrue(TEXT("First action by seven seconds with time to finish"),
             B.Done && M.Live - B.Start <= 7.f && M.Clock > M.T.Shot.BestLookByS);
    return true;
}
