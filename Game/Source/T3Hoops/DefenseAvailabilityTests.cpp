#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// Defensive kits come back 30% less often (19 Dec, studio head; design/CHARGE.json defenseAvailability).
// Defense-archetype Ultimates refill x0.7 on top of the 1.5 refill multiplier. (The defensive RB skill
// cost retired with RB skills and team POWER on 19 Dec.)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDefenseAvailabilityTest,"T3.Specials.DefenseAvailability",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDefenseAvailabilityTest::RunTest(const FString&)
{
    // 3v3: slots 0-2 offense kits, 3-5 Defense-archetype kits (Air Mail's Nour included).
    const FName Names[]={"camille_laurent","val_kovacs","luana_ferraz","amara_okafor","nour_el_sayed","mina_takahashi"};
    FMatch M;
    M.Start(-1,119,Names,180,false,FString(),3);
    M.ConfigureQuickMatch();
    if (!TestTrue(TEXT("Earned specials"),M.EarnedSpecials())) return false;
    const auto& R=M.ChargeRules();
    TestTrue(TEXT("Baked availability 0.7 (re-bake DT_Rules)"),FMath::IsNearlyEqual(R.DefenseAvailability,.7,1.e-9));

    // Scope: exactly the Defense-archetype athletes, which are the eight defensive Ultimates.
    const auto* Roster=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Roster"),Roster)) return false;
    const TSet<FString> Defensive={TEXT("No Fly Zone"),TEXT("Hijack"),TEXT("The Heist"),TEXT("Seat Filler"),
        TEXT("Total Eclipse"),TEXT("Raptor Dive"),TEXT("Swipe & Send"),TEXT("Air Mail")};
    int Count=0;
    for (const auto& Pair:Roster->GetRowMap())
    {
        const auto& Row=*reinterpret_cast<const FAthleteRow*>(Pair.Value);
        const bool Defense=Row.Archetype=="Defense";
        Count+=Defense ? 1 : 0;
        TestTrue(Row.UltimateName,Defense==Defensive.Contains(Row.UltimateName));
    }
    TestEqual(TEXT("Eight defensive kits"),Count,8);
    for (int I:M.Players())
        TestTrue(M.Data[I].Id.ToString(),M.DefensiveKit(I)==(I>=3));

    // Ultimate charge (19 Dec, about two per game): 3v3 scale 0.135. First charge x2: 46 -> 12.
    // Refill x1.5: 46 -> 9 offense, x0.7 = 7 defense. RefillMultiplier is shared, so other formats keep it.
    TestEqual(TEXT("First charge x2"),R.UltimateGain(3,46,false,false),12);
    TestEqual(TEXT("Offense refill"),R.UltimateGain(3,46,true,false),9);
    TestEqual(TEXT("Defense refill x0.7"),R.UltimateGain(3,46,true,true),7);
    TestEqual(TEXT("Play credit 22 -> 11"),R.UltimateGain(3,80,true,true),11);
    TestEqual(TEXT("No first-use guarantee"),R.FirstTrioByS,0);
    TestEqual(TEXT("First charge unchanged"),R.UltimateGain(3,46,false,true),R.UltimateGain(3,46,false,false));
    M.Gain(0);
    for (int I:{0,3})
    {
        M.Economy.Uses[I][true]=1;
        M.A[I].Meter=0;
        M.A[I].Awards=0;
        M.Earn(I,FMatch::Stop);
        TestEqual(I ? TEXT("Earn refills a defensive kit at 0.7") : TEXT("Earn refills an offensive kit at 1.5"),
            M.A[I].Meter,R.UltimateGain(3,R.Stop,true,M.DefensiveKit(I)));
    }

    // RB skills and team POWER are retired (19 Dec, director): T3.Specials.SkillsRetired covers a funded bar.
    M.Economy.Power[1]=R.PowerSegments*R.Signature.Cost;
    for (int I:M.Players()) M.A[I].Awards=0;
    M.Earn(3,FMatch::Stop);
    TestTrue(TEXT("No defensive skill, even on a full bar"),!M.Ready(3) && !M.Ready(5));
    return true;
}
#endif
