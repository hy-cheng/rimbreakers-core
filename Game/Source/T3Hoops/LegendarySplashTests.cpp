#include "LegendarySplash.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Match.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLegendarySplashTest,"T3.HUD.LegendarySplash",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLegendarySplashTest::RunTest(const FString&)
{
    FLegendarySplash State;
    FMatch Game;
    const FName Lineup[]={"val_kovacs","camille_laurent","sina_taufa","dani_reyes","ishani_menon","tala_dizon"};
    Game.Start(-1,119,Lineup,180,true,FString(),3);
    Game.Clock=18;
    Game.Time=.99f;
    TestFalse(TEXT("Under one second skips splash"),State.Start(Game,1));
    Game.Time=1;
    TestFalse(TEXT("Invalid athlete"),State.Start(Game,6));
    TestTrue(TEXT("One second qualifies"),State.Start(Game,0));
    TestEqual(TEXT("Slash starts left"),State.Slash(),-1.f);
    State.Tick(.15f);
    TestTrue(TEXT("Band centered"),FMath::IsNearlyZero(State.Slash()));
    TestEqual(TEXT("Title impact"),State.Zoom(),1.15f);
    State.Tick(.35f);
    TestEqual(TEXT("Settled"),State.Zoom(),1.f);
    TestTrue(TEXT("Halfway through drift and sheen"),FMath::IsNearlyEqual(State.Hold(),.5f));
    State.Tick(.35f);
    TestTrue(TEXT("Held through .85"),FMath::IsNearlyZero(State.Slash()));
    State.Tick(.075f);
    TestTrue(TEXT("Exiting right"),State.Slash()>0 && State.Slash()<1);
    State.Tick(.075f);
    TestFalse(TEXT("Done at one second"),State.Active());
    TestEqual(TEXT("World restored"),State.Strength(),0.f);
    Game.LegendaryDurationS=0;
    TestFalse(TEXT("Disabled duration"),State.Start(Game,0));
    Game.LegendaryDurationS=1.25f;
    TestFalse(TEXT("Reject short clock for tuned duration"),State.Start(Game,1));
    Game.LegendaryDurationS=.75f;
    TestTrue(TEXT("Tuned duration accepted"),State.Start(Game,1));
    State.Tick(.375f);
    TestTrue(TEXT("Normalized midpoint"),FMath::IsNearlyEqual(State.Hold(),.5f));
    State.Tick(.375f);
    TestFalse(TEXT("Tuned exit"),State.Active());
    Game.LegendaryDurationS=1;
    for (int I:Game.Players())
    {
        TestTrue(TEXT("All six slots"),State.Start(Game,I));
        for (int Frame=0; Frame<60; ++Frame) State.Tick(1.f/60);
        TestFalse(TEXT("Both sides end on frame 60"),State.Active());
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScoringSplashTest,"T3.HUD.ScoringSplash",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScoringSplashTest::RunTest(const FString&)
{
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Live abilities"),Table)) return false;
    TSet<FName> Expected={"val_kovacs","camille_laurent","sina_taufa","dani_reyes","ji_yeon_park",
                          "ishani_menon","luana_ferraz","tala_dizon","nour_el_sayed"};
    FMatch Game;
    Game.TeamSize=3;
    Game.LegendaryDurationS=1;
    Game.Time=90;
    Game.Clock=18;
    TSet<FString> Artwork;
    int Defensive=0;
    for (FName Key:Table->GetRowNames())
    {
        const auto* Row=Table->FindRow<FAthleteRow>(Key,TEXT("Splash"));
        if (!Row) continue;
        Game.Data[5]=*Row;
        FLegendarySplash State;
        const bool Scoring=Expected.Remove(Row->Id)>0;
        TestEqual(Key.ToString(),State.Start(Game,5),Scoring);
        TestEqual(TEXT("Only scoring kits show"),State.Active(),Scoring);
        if (!Scoring)
        {
            if (!Game.DunkOnly(5) && !Row->UltimatePrimary.IsEmpty()) ++Defensive;
            continue;
        }
        const FString Path=FLegendarySplash::ArtPath(Row->Id);
        Artwork.Add(Path);
        TestNotNull(Path,LoadObject<UTexture2D>(nullptr,*Path));
    }
    TestTrue(TEXT("All scoring heroes present"),Expected.IsEmpty());
    TestEqual(TEXT("Nine unique illustrations"),Artwork.Num(),9);
    TestEqual(TEXT("Seven defensive kits"),Defensive,7);
    // Even a copied scoring row cannot give a dunk-only guest a splash.
    Game.Data[5].UltimatePrimary=TEXT("ApexThree");
    Game.Data[5].UltimateName=TEXT("Fixture");
    Game.Data[5].UltimatePoints=3;
    Game.Data[5].Id="JAMES";
    FLegendarySplash Guest;
    TestFalse(TEXT("JAMES has no Ultimate"),Guest.Start(Game,5));
    return true;
}
#endif
