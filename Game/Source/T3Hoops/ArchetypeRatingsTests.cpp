#include "HoopsData.h"
#include "SigMoves.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// Default budgets are 420 for original heroes and 430 for expansions. Val has 442. The
// Shammgod handlers (Ji-Yeon, Ishani, Tala) can equip it. The Shammgod has no rating gate (director, 19 Dec).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArchetypeRatingsTest,"T3.Roster.ArchetypeRatings",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArchetypeRatingsTest::RunTest(const FString&)
{
    struct FLine { const TCHAR* Id; const TCHAR* Star; int Pace, Handle, Finish, Range, Steal, Block, Power; };
    static const FLine Table[]={
        {TEXT("val_kovacs"),TEXT("Highflyer"),84,70,92,38,44,50,64},
        {TEXT("sina_taufa"),TEXT("Highflyer"),66,44,90,32,38,60,90},
        {TEXT("nadege_pierre_louis"),TEXT("Highflyer"),84,38,82,28,50,72,66},
        {TEXT("luana_ferraz"),TEXT("Scorer"),86,66,84,68,50,38,28},
        {TEXT("tala_dizon"),TEXT("Scorer"),68,82,82,72,52,36,28},
        {TEXT("camille_laurent"),TEXT("Sharpshooter"),60,70,42,94,64,50,40},
        {TEXT("dani_reyes"),TEXT("Sharpshooter"),70,78,48,88,56,44,36},
        {TEXT("ji_yeon_park"),TEXT("Playmaker"),84,92,62,56,58,38,30},
        {TEXT("ishani_menon"),TEXT("Playmaker"),72,88,42,68,62,46,42},
        {TEXT("nour_el_sayed"),TEXT("Playmaker"),68,84,38,58,72,54,46},
        {TEXT("mina_takahashi"),TEXT("Lockdown"),88,64,40,42,92,58,36},
        {TEXT("soraia_vance"),TEXT("Lockdown"),76,56,36,62,90,58,42},
        {TEXT("saran_batbayar"),TEXT("Lockdown"),72,46,42,38,90,58,74},
        {TEXT("amara_okafor"),TEXT("Rim Protector"),46,34,68,30,60,92,90},
        {TEXT("freya_lindqvist"),TEXT("Rim Protector"),48,36,76,26,54,88,92},
        {TEXT("kai"),TEXT("Playmaker"),84,92,55,65,59,34,41},
        {TEXT("malik"),TEXT("Rim Protector"),47,36,73,28,59,94,93},
        {TEXT("dante"),TEXT("Sharpshooter"),66,73,51,92,54,45,49},
        {TEXT("rio"),TEXT("Highflyer"),88,57,91,40,51,52,51},
        {TEXT("bo"),TEXT("Lockdown"),68,42,53,34,85,64,84},
        {TEXT("kenzo"),TEXT("Playmaker"),80,86,39,54,83,45,43},
        {TEXT("ari"),TEXT("Scorer"),78,77,82,74,46,34,39},
        {TEXT("teo"),TEXT("Rim Protector"),42,42,82,31,51,88,94},
        {TEXT("zane"),TEXT("Highflyer"),79,52,93,39,41,58,68},
        {TEXT("defne_aksoy"),TEXT("Rim Protector"),62,34,46,54,58,90,76}};
    const auto* Roster=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Roster"),Roster)) return false;
    TestEqual(TEXT("Standard heroes plus James"),Roster->GetRowMap().Num(),int32(UE_ARRAY_COUNT(Table))+1);
    for (const auto& L:Table)
    {
        const auto* D=Roster->FindRow<FAthleteRow>(FName(L.Id),TEXT("Ratings"),false);
        if (!TestNotNull(L.Id,D)) continue;
        const FString Id(L.Id);
        TestEqual(Id+TEXT(" archetype"),D->StarArchetype.ToString(),FString(L.Star));
        TestEqual(Id+TEXT(" Pace"),D->Pace,L.Pace);
        TestEqual(Id+TEXT(" Handle"),D->Handle,L.Handle);
        TestEqual(Id+TEXT(" Finish"),D->Finish,L.Finish);
        TestEqual(Id+TEXT(" Range"),D->Range,L.Range);
        TestEqual(Id+TEXT(" Steal"),D->Steal,L.Steal);
        TestEqual(Id+TEXT(" Block"),D->Block,L.Block);
        TestEqual(Id+TEXT(" Power"),D->Power,L.Power);
        TestEqual(Id+TEXT(" stat budget"),D->Pace+D->Handle+D->Finish+D->Range+D->Steal+D->Block+D->Power,D->RatingBudget());
    }

    // 20 Dec (director): Sina is now Ruby and Nour is now Jade on screen. Ids and asset keys stay.
    struct FName2 { const TCHAR* Id; const TCHAR* Short; const TCHAR* Full; };
    for (const FName2& N:{FName2{TEXT("sina_taufa"),TEXT("Ruby"),TEXT("Ruby Taufa")},
                          FName2{TEXT("nour_el_sayed"),TEXT("Jade"),TEXT("Jade El-Sayed")}})
        if (const auto* D=Roster->FindRow<FAthleteRow>(FName(N.Id),TEXT("Names"),false))
        {
            TestEqual(FString(N.Id)+TEXT(" display name"),D->DisplayName,FString(N.Short));
            TestEqual(FString(N.Id)+TEXT(" full name"),D->FullName,FString(N.Full));
        }
        else AddError(FString(N.Id)+TEXT(" row missing"));
    for (const auto& Pair:Roster->GetRowMap())
    {
        const auto* D=reinterpret_cast<const FAthleteRow*>(Pair.Value);
        TestFalse(Pair.Key.ToString()+TEXT(" shows no old name"),
            D->DisplayName.Contains(TEXT("Sina"))||D->FullName.Contains(TEXT("Sina"))||
            D->DisplayName.Contains(TEXT("Nour"))||D->FullName.Contains(TEXT("Nour")));
    }

    // The Shammgod is a B-slot handle move with no rating gate, like every other Signature Move.
    const FName Shammgod("Shammgod");
    const auto* Move=SigMoves::FindMove(Shammgod);
    if (!TestNotNull(TEXT("Shammgod move"),Move)) return false;
    TestTrue(TEXT("Shammgod has no rating gate"),Move->MinHandle<=0.f);
    TSet<FName> Handlers;
    for (const auto& Pair:Roster->GetRowMap())
    {
        const auto* D=reinterpret_cast<const FAthleteRow*>(Pair.Value);
        if (SigMoves::Defaults(Pair.Key).BId!=Shammgod) continue;
        Handlers.Add(Pair.Key);
        TestTrue(Pair.Key.ToString()+TEXT(" can equip the Shammgod"),SigMoves::CanEquip(Shammgod,'B',float(D->Handle)));
    }
    TestTrue(TEXT("Shammgod handlers are Ji-Yeon, Ishani and Tala"),Handlers.Num()==3 &&
        Handlers.Contains("ji_yeon_park") && Handlers.Contains("ishani_menon") && Handlers.Contains("tala_dizon"));
    return true;
}
#endif
