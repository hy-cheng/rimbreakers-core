#include "TrioFront.h"
#include "GameDifficulty.h"
#include "TeamSelect.h"
#include "CourtGlyphs.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "CourtCamera.h"
#include "Engine/EngineBaseTypes.h"
#include "Misc/AutomationTest.h"
#include "CourtSeats.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioDifficultyTest,"T3.Trio.Front.Difficulty",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioDifficultyTest::RunTest(const FString&)
{
    FConfigCacheIni Config(EConfigCacheType::Temporary);
    const FString Ini=FPaths::ProjectSavedDir()/TEXT("DifficultyTest.ini");
    Config.Add(Ini,FConfigFile());
    bool Pending=FGameDifficulty::Read(Config,Ini);
    TestFalse(TEXT("Fresh launch is Normal"),Pending);
    TestEqual(TEXT("Normal label"),FString(FGameDifficulty::Label(Pending)),FString(TEXT("DIFFICULTY: NORMAL")));
    Pending=!Pending;
    TestEqual(TEXT("Easy label"),FString(FGameDifficulty::Label(Pending)),FString(TEXT("DIFFICULTY: EASY")));
    TestFalse(TEXT("Back discards pending Easy"),FGameDifficulty::Read(Config,Ini));
    FGameDifficulty::Apply(Config,Ini,Pending);
    TestTrue(TEXT("Reopen after Apply"),FGameDifficulty::Read(Config,Ini));
    bool Saved=false;
    TestTrue(TEXT("User settings key"),Config.GetBool(TEXT("Rimbreakers"),TEXT("EasyDifficulty"),Saved,Ini) && Saved);
    FGameDifficulty::Apply(Config,Ini,false);
    TestFalse(TEXT("Apply Normal"),FGameDifficulty::Read(Config,Ini));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJerseyIdentityTest,"T3.Trio.Front.HeroIdentityLock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJerseyIdentityTest::RunTest(const FString&)
{
    // Snapshot of design/ART_BIBLE.md, Hero Identity Lock. The release test export omits Markdown.
    const TMap<FName,FString> Identity={
        {TEXT("james"),TEXT("23")},
        {TEXT("val_kovacs"),TEXT("10")},
        {TEXT("camille_laurent"),TEXT("11")},
        {TEXT("dani_reyes"),TEXT("7")},
        {TEXT("ji_yeon_park"),TEXT("1")},
        {TEXT("amara_okafor"),TEXT("21")},
        {TEXT("mina_takahashi"),TEXT("8")},
        {TEXT("soraia_vance"),TEXT("24")},
        {TEXT("freya_lindqvist"),TEXT("33")},
        {TEXT("sina_taufa"),TEXT("44")},
        {TEXT("ishani_menon"),TEXT("5")},
        {TEXT("luana_ferraz"),TEXT("2")},
        {TEXT("tala_dizon"),TEXT("12")},
        {TEXT("defne_aksoy"),TEXT("3")},
        {TEXT("nadege_pierre_louis"),TEXT("32")},
        {TEXT("saran_batbayar"),TEXT("55")},
        {TEXT("nour_el_sayed"),TEXT("13")},
    };
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Baked roster"),Table)) return false;
    TestEqual(TEXT("Every hero has a locked jersey"),Table->GetRowNames().Num(),Identity.Num());
    for (const auto& Pair:Identity)
    {
        const auto* Row=Table->FindRow<FAthleteRow>(Pair.Key,TEXT("Identity lock"));
        if (TestNotNull(*Pair.Key.ToString(),Row))
            TestEqual(*Pair.Key.ToString(),Row->JerseyNumber,Pair.Value);
    }
    return true;
}

namespace TrioFrontTests
{
TArray<FName> Draft()
{
    return {"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","soraia_vance"};
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioFormatTest,"T3.Trio.Front.Format",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioFormatTest::RunTest(const FString&)
{
    TestEqual(TEXT("Home row count"),FTrioFront::HomeRows,4);
    TestEqual(TEXT("Home title"),FString(FTrioFront::HomeTitle),FString(TEXT("RIMBREAKERS")));
    const TCHAR* ExpectedLabels[]={TEXT("QUICK PLAY"),TEXT("WATCH"),TEXT("CONTROLS"),TEXT("QUIT")};
    for (int I=0;I<FMath::Min(FTrioFront::HomeRows,int(UE_ARRAY_COUNT(ExpectedLabels)));++I)
        TestEqual(TEXT("Home label without format"),FString(FTrioFront::HomeLabels[I]),FString(ExpectedLabels[I]));
    for (int Direction:{-1,1})
    {
        int Row=0;
        TSet<int> Seen;
        for (int I=0;I<FTrioFront::HomeRows;++I)
        {
            TestTrue(TEXT("Visible row"),Row>=0 && Row<FTrioFront::HomeRows);
            TestEqual(TEXT("No vertical edge retains focus"),FTrioFront::HomeFocus(Row,0),Row);
            Seen.Add(Row);
            Row=FTrioFront::HomeFocus(Row,Direction);
        }
        TestEqual(TEXT("Every entry reachable"),Seen.Num(),FTrioFront::HomeRows);
        TestEqual(TEXT("Wrap to Quick Play"),Row,0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioDraftTest,"T3.Trio.Front.Draft",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioDraftTest::RunTest(const FString&)
{
    auto Ids=TrioFrontTests::Draft();
    TestTrue(TEXT("Offense and defense flex"),FTrioFront::ValidateLineup(Ids).IsEmpty());
    Swap(Ids[0],Ids[1]);
    Swap(Ids[3],Ids[5]);
    TestTrue(TEXT("No position lock"),FTrioFront::ValidateLineup(Ids).IsEmpty());
    Ids[0]="val_kovacs";
    TestTrue(TEXT("Home needs defense"),FTrioFront::ValidateLineup(Ids).Contains(TEXT("HOME NEEDS A DEFENSE")));
    Ids[0]="mina_takahashi";
    Ids[5]="freya_lindqvist";
    TestTrue(TEXT("Away needs offense"),FTrioFront::ValidateLineup(Ids).Contains(TEXT("AWAY NEEDS AN OFFENSE")));
    Ids[5]=Ids[1];
    TestTrue(TEXT("Mirror pick across teams"),FTrioFront::ValidateLineup(Ids).IsEmpty());
    Ids[5]=Ids[4];
    TestTrue(TEXT("No duplicate inside a team"),FTrioFront::ValidateLineup(Ids).Contains(TEXT("ALREADY")));
    Ids[5]="not_on_roster";
    TestTrue(TEXT("Invalid sixth ID"),FTrioFront::ValidateLineup(Ids).Contains(TEXT("AWAY")));
    Ids.Pop();
    TestFalse(TEXT("Short"),FTrioFront::ValidateLineup(Ids).IsEmpty());
    Ids.Add("ji_yeon_park");
    TestTrue(TEXT("Edit and retry"),FTrioFront::ValidateLineup(Ids).IsEmpty());
    Ids.Add("val_kovacs");
    TestFalse(TEXT("Long"),FTrioFront::ValidateLineup(Ids).IsEmpty());

    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Draft roster"),Table)) return false;
    struct FCard { const FAthleteRow* Row=nullptr; };
    FCard Heroes[26];
    const auto Names=Table->GetRowNames();
    if (!TestEqual(TEXT("Loaded roster"),Names.Num(),int(UE_ARRAY_COUNT(Heroes)))) return false;
    for (int I=0;I<Names.Num();++I) Heroes[I].Row=Table->FindRow<FAthleteRow>(Names[I],TEXT("Shuffle"));
    FTrioFront::FPicks Picks{};
    bool SawGuard=false, SawForward=false;
    for (const auto& H:Heroes)
    {
        const auto& R=*H.Row;
        const bool Forward=IsForwardHero(R.Id);
        SawGuard|=!Forward;
        SawForward|=Forward;
        const int32 Shown=FTeamSelect::CardHandle(R);
        if (R.Id=="james")
        {
            TestTrue(TEXT("James Forward card"),Forward && Shown==75 && R.UltimateName.IsEmpty());
            continue;
        }
        TestEqual(Forward ? TEXT("Forward Handle adjusted once") : TEXT("Guard Handle unchanged"),
            Shown,Forward ? R.Handle+FrameMods(true).HandleDelta : int32(R.Handle));
        UE_LOG(LogTemp,Display,TEXT("UI CARD HANDLE hero=%s forward=%d raw=%d effective=%d"),
            *R.Id.ToString(),int(Forward),int(R.Handle),Shown);
        TestTrue(TEXT("Both card faces have data"),!R.JerseyNumber.IsEmpty() && R.HeightInches>0 && !R.TraitDesc.IsEmpty() &&
            !R.SignatureCopy.ShortDesc.IsEmpty() && !R.SignatureCopy.LongDesc.IsEmpty() &&
            !R.SignatureCopy.UseWhen.IsEmpty() && !R.UltimateCopy.ShortDesc.IsEmpty() &&
            !R.UltimateCopy.LongDesc.IsEmpty() && !R.UltimateCopy.UseWhen.IsEmpty());
    }
    TestTrue(TEXT("Draft covers both frames"),SawGuard && SawForward);
    FTeamSelect Draft;
    Draft.HomePad=1;
    Draft.AwayPad=2;
    TSet<int> VisibleHeroes;
    for (int I=0;I<Names.Num();++I)
    {
        const bool Public=Names[I]!="james";
        TestEqual(TEXT("Standard portraits only"),FTeamSelect::Visible(Heroes[I].Row),Public);
        if (Public) VisibleHeroes.Add(I);
        for (int Team:{0,1})
            TestEqual(TEXT("Either pad can select exactly the visible heroes"),Draft.CanPick(Picks,Heroes,Team,I),Public);
    }
    if (!TestEqual(TEXT("Visible selectable heroes"),VisibleHeroes.Num(),25)) return false;
    for (int Direction:{-1,1})
    {
        int Index=FTeamSelect::NextVisible(Heroes,0,Direction);
        const int Start=Index;
        TSet<int> Seen;
        for (int Step=0;Step<VisibleHeroes.Num();++Step)
        {
            if (!TestTrue(TEXT("Focus stays on public cards"),VisibleHeroes.Contains(Index))) return false;
            Seen.Add(Index);
            Index=FTeamSelect::NextVisible(Heroes,Index,Direction);
        }
        TestEqual(TEXT("Every portrait reached"),Seen.Num(),25);
        TestEqual(TEXT("Cursor wraps"),Index,Start);
    }
    TestTrue(TEXT("Separate pad ownership"),Draft.Picker(0)==1 && Draft.Picker(1)==2);
    Draft.Focus[1]=Draft.Focus[0]=FTeamSelect::NextVisible(Heroes,Names.Num()-1,1);
    TestTrue(TEXT("P2 can pick first"),Draft.Pick(Picks,Heroes,1,false));
    TestTrue(TEXT("Mirror pick"),Draft.Pick(Picks,Heroes,0,false) && Picks[3]==Picks[0]);
    TestFalse(TEXT("No repeat teammates"),Draft.Pick(Picks,Heroes,0,false));
    Draft.Confirm(1);
    TestTrue(TEXT("Undo only own slot"),!Draft.Ready[1] && Draft.Undo(1) && !Draft.Count[1] && Draft.Count[0]==1);
    Draft.AwayPad=INDEX_NONE;
    Draft.BrowseCPU(Picks,Heroes,.4f);
    TestTrue(TEXT("CPU visibly browses before picking"),Draft.Focus[1]!=Draft.Focus[0] && Draft.Count[1]==0);
    for (int K=0;K<60;++K) Draft.BrowseCPU(Picks,Heroes,.7f);
    TestTrue(TEXT("CPU confirms independently"),Draft.Ready[1] && !Draft.Complete() && !Draft.Ready[0]);
    TestTrue(TEXT("Random completes home"),Draft.Pick(Picks,Heroes,0,true) && Draft.Pick(Picks,Heroes,0,true));
    Draft.Confirm(0);
    TestTrue(TEXT("Undo withdraws just one confirmation"),Draft.Complete() && Draft.Ready[0] &&
        Draft.Undo(0) && !Draft.Ready[0] && Draft.Ready[1] && Draft.Count[0]==3);
    for (int Pass=0;Pass<2;++Pass)
    {
        if (!TestTrue(TEXT("New matchup"),FTrioFront::Shuffle(Picks,Heroes))) return false;
        TArray<FName> Next;
        for (int I:Picks) Next.Add(Names[I]);
        TestTrue(TEXT("Shuffle is playable"),FMatch::ValidTriplets(Next));
        if (Pass) TestTrue(TEXT("Change the matchup"),Next!=Ids);
        Ids=MoveTemp(Next);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSharedDraftTest,"T3.Trio.Front.SharedDraft",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSharedDraftTest::RunTest(const FString&)
{
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Draft roster"),Table)) return false;
    for (bool Pad:{false,true})
    {
        const auto Glyphs=FCourtGlyphs::Identify(Pad,TEXT("Xbox"));
        const auto& Pair=FTrioFront::Layout(2);
        const auto& Trio=FTrioFront::Layout(3);
        TestTrue(TEXT("Pair shuffle only for CPU teams"),Pair.Help(Glyphs,true,false).Contains(TEXT("RANDOM CPU")) &&
            !Pair.Help(Glyphs,false,false).Contains(TEXT("RANDOM CPU")));
        TestTrue(TEXT("Quick Play uses court"),Trio.Help(Glyphs,true,false).Contains(Pad ? TEXT("Y   SHUFFLE") : TEXT("Q   SHUFFLE")) &&
            Trio.Help(Glyphs,true,false).Contains(TEXT("COURT")));
        TestTrue(TEXT("Plain court plays directly"),Trio.Help(Glyphs,false,true).Contains(TEXT("PLAY")));
    }
    // Deliberately interleave the two roles. No division at card index eight.
    struct FCard { const FAthleteRow* Row; };
    FCard Cards[6];
    const auto Ids=TrioFrontTests::Draft();
    for (int I=0;I<Ids.Num();++I) Cards[I].Row=Table->FindRow<FAthleteRow>(Ids[I],TEXT("Pairs"));
    FTrioFront::FPicks Picks={1,0,3,4,5,2};
    auto PairIds=[&]() { return TArray<FName>{Ids[Picks[0]],Ids[Picks[1]],Ids[Picks[2]],Ids[Picks[3]]}; };
    TestTrue(TEXT("Reversed pair is legal"),FMatch::ValidLineup(PairIds(),2));
    Picks[0]=2;
    TestTrue(TEXT("Two offense warning"),FTrioFront::ValidateLineup(PairIds(),2).Contains(TEXT("HOME HAS TWO OFFENSE")));
    Picks[0]=4;
    TestFalse(TEXT("Reject duplicate"),FMatch::ValidLineup(PairIds(),2));
    if (!TestTrue(TEXT("Randomize Watch"),FTrioFront::Shuffle(Picks,Cards,2))) return false;
    TestTrue(TEXT("Both pairs valid"),FMatch::ValidLineup(PairIds(),2));
    TestTrue(TEXT("No extra picks"),Picks[4]==INDEX_NONE && Picks[5]==INDEX_NONE);
    const auto Before=PairIds();
    TestTrue(TEXT("Random CPU away"),FTrioFront::Shuffle(Picks,Cards,2,2));
    TestTrue(TEXT("No changes to home"),Before[0]==Ids[Picks[0]] && Before[1]==Ids[Picks[1]]);
    TestTrue(TEXT("Still valid"),FMatch::ValidLineup(PairIds(),2));
    Picks[0]=0;
    Picks[1]=2;
    TestTrue(TEXT("Random CPU while editing home"),FTrioFront::Shuffle(Picks,Cards,2,2));
    TestTrue(TEXT("Human picks stay editable"),Picks[0]==0 && Picks[1]==2 &&
        FTrioFront::ValidateLineup(PairIds(),2).Contains(TEXT("HOME HAS TWO OFFENSE")));
    Picks[1]=Picks[3]==1 ? 4 : 1;
    TestTrue(TEXT("One edit unlocks court"),FMatch::ValidLineup(PairIds(),2));
    FTrioFront::FPicks Cycle={0,1,2,3,4,5};
    FTrioFront::Cycle(Cycle,4,0,1,7);
    TestEqual(TEXT("Only active picks reserve cards"),Cycle[0],4);
    Cycle[0]=0;
    FTrioFront::Cycle(Cycle,6,0,1,7);
    TestEqual(TEXT("Both extra slots now reserved"),Cycle[0],6);
    FTrioFront::Cycle(Cycle,6,0,-1,7);
    TestEqual(TEXT("Wrap backward"),Cycle[0],0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioTravelTest,"T3.Trio.Front.Travel",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioTravelTest::RunTest(const FString&)
{
    TArray<FString> Arenas;
    GConfig->GetArray(TEXT("QuickPlay"),TEXT("Arena"),Arenas,GGameIni);
    if (!TestFalse(TEXT("Configured courts"),Arenas.IsEmpty())) return false;
    FTrioFront::FTravel Game;
    Game.Lineup=TrioFrontTests::Draft();
    Game.Seed=119;
    FString Options,Error;
    for (const FString& Arena:Arenas)
    {
        for (const TCHAR* Code:{TEXT("1000"),TEXT("000005"),TEXT("120340"),TEXT("000000")})
        {
            Game.Seats=Code;
            FCourtSeats Seats(Game.TeamSize);
            if (!TestTrue(TEXT("Local or spectator"),Seats.Decode(Game.Seats))) return false;
            Game.Side=Seats.Seat(4)>=0 ? 1 : 0;
            Game.ContinueWatch=Seats.Watching();
            if (!TestTrue(TEXT("Build match"),FTrioFront::BuildTravel(Game,Options,Error))) return false;
            FURL URL(nullptr,*(Arena+TEXT("?")+Options),TRAVEL_Absolute);
            FTrioFront::FTravel Restored;
            if (!TestTrue(TEXT("Receive match"),FTrioFront::DecodeTravel(URL,Restored,Error))) return false;
            TestEqual(TEXT("Selected venue"),URL.Map,Arena);
            TestTrue(TEXT("Exact order"),Restored.Lineup==Game.Lineup);
            TestEqual(TEXT("Seat layout"),Restored.Seats,Seats.Encode());
            TestEqual(TEXT("Side"),Restored.Side,Game.Side);
            TestEqual(TEXT("Seed"),Restored.Seed,119);
            TestEqual(TEXT("Auto-advance opt-in"),Restored.ContinueWatch,Game.ContinueWatch);
            FString Rematch;
            TestTrue(TEXT("Replay from received state"),FTrioFront::BuildTravel(Restored,Rematch,Error));
            TestEqual(TEXT("Lossless rematch"),Rematch,Options);
        }
    }

    // Corrupt one field at a time in an otherwise complete Watch URL.
    const auto Previous=Game.Lineup;
    const FString Valid=Arenas[0]+TEXT("?")+Options;
    const FString Malformed[]={
        Valid.Replace(TEXT("?Trio?"),TEXT("?Exhibition?")),
        Valid.Replace(TEXT("?Trio?"),TEXT("?Trio=0?")),
        Valid.Replace(TEXT("Side=0"),TEXT("Side=2")),
        Valid.Replace(TEXT("119"),TEXT("119oops")),
        Valid.Replace(TEXT("Seats=000000"),TEXT("Seats=110000")),
        Valid.Replace(TEXT("?Seats=000000?ContinueWatch"),TEXT("")),
        Valid.Replace(TEXT("?Seats=000000?ContinueWatch"),TEXT("?Seats=")),
        Valid.Replace(TEXT("ContinueWatch"),TEXT("ContinueWatch=0")),
        Valid.Replace(TEXT("Draft="),TEXT("Draft=,")),
        Valid.Replace(TEXT("soraia_vance"),TEXT("amara_okafor")),
        Valid.Replace(TEXT("soraia_vance"),TEXT("unknown_pick")),
        Arenas[0]+TEXT("?Seats=0000")};
    for (const FString& Bad:Malformed)
    {
        FURL URL(nullptr,*Bad,TRAVEL_Absolute);
        TestFalse(TEXT("No fallback"),FTrioFront::DecodeTravel(URL,Game,Error));
        TestFalse(TEXT("Explain the failure"),Error.IsEmpty());
        TestTrue(TEXT("Return to edit intact"),Game.Lineup==Previous && Game.ContinueWatch &&
            Game.Seats==TEXT("000000") && Game.Seed==119 && Game.Side==0);
    }
    Game.Seats=TEXT("100000");
    TestFalse(TEXT("No local auto-advance"),FTrioFront::BuildTravel(Game,Options,Error));
    TestTrue(TEXT("No stale destination"),Options.IsEmpty());
    Game.ContinueWatch=false;
    Game.Seats=TEXT("110000");
    TestFalse(TEXT("Invalid seat map"),FTrioFront::BuildTravel(Game,Options,Error));
    Game.Seats=TEXT("000000");
    TestTrue(TEXT("Watch without auto-advance"),FTrioFront::BuildTravel(Game,Options,Error));
    TestFalse(TEXT("Opt out preserved"),Options.Contains(TEXT("ContinueWatch")));
    Game.Lineup[5]=Game.Lineup[0];
    TestTrue(TEXT("Mirror pick travels"),FTrioFront::BuildTravel(Game,Options,Error));
    Game.Lineup[5]=Game.Lineup[3];
    TestFalse(TEXT("Block duplicate travel"),FTrioFront::BuildTravel(Game,Options,Error));

    Game.Lineup={"val_kovacs","mina_takahashi","ji_yeon_park","amara_okafor"};
    Game.TeamSize=2;
    TestFalse(TEXT("No six seats for pairs"),FTrioFront::BuildTravel(Game,Options,Error));
    Game.Seats=TEXT("1002");
    if (!TestTrue(TEXT("Build pairs"),FTrioFront::BuildTravel(Game,Options,Error))) return false;
    TestTrue(TEXT("Legacy pair URL"),Options.StartsWith(TEXT("Side=0?GameSeed=119?Draft=")));
    const FString Pair=Arenas[0]+TEXT("?")+Options;
    FTrioFront::FTravel Arrived;
    auto Decode=[&](const FString& Path)
    {
        FURL URL(nullptr,*Path,TRAVEL_Absolute);
        return FTrioFront::DecodeTravel(URL,Arrived,Error);
    };
    if (!TestTrue(TEXT("Receive pairs"),Decode(Pair))) return false;
    TestTrue(TEXT("Exact pair layout"),Arrived.TeamSize==2 && Arrived.Seats==Game.Seats &&
        Arrived.Lineup==Game.Lineup && !Arrived.IsExhibition());
    for (const FString& Bad:{Pair+TEXT("?ContinueWatch"),Pair+TEXT("?Trio"),
        Pair.Replace(TEXT("1002"),TEXT("1001")),Pair.Replace(TEXT("119"),TEXT("119oops")),
        Pair.Replace(TEXT("amara_okafor"),TEXT("missing")),Pair.Replace(TEXT("amara_okafor"),TEXT("mina_takahashi")),
        Pair.Replace(TEXT("amara_okafor"),TEXT("sina_taufa")),Pair.Replace(TEXT(",amara_okafor"),TEXT(""))})
    {
        TestFalse(TEXT("Bad pair input"),Decode(Bad));
        TestTrue(TEXT("Keep previous draft"),!Error.IsEmpty() && Arrived.Lineup==Game.Lineup && Arrived.TeamSize==2);
    }
    Game.ContinueWatch=true;
    Game.Seats=TEXT("0000");
    TestTrue(TEXT("Pair Watch"),FTrioFront::BuildTravel(Game,Options,Error) &&
        Decode(Arenas[0]+TEXT("?")+Options) && Arrived.ContinueWatch && Arrived.TeamSize==2);
    Game.TeamSize=1;
    TestFalse(TEXT("Unknown size"),FTrioFront::BuildTravel(Game,Options,Error));
    Game.TeamSize=3;
    Game.Lineup=TrioFrontTests::Draft();
    Game.Seats.Reset();
    Game.ContinueWatch=false;
    TestTrue(TEXT("Plain exhibition roundtrip"),FTrioFront::BuildTravel(Game,Options,Error) &&
        Decode(TEXT("/Game/Court_Exhibition?")+Options) && Arrived.IsExhibition() && Arrived.Seats.IsEmpty() &&
        Arrived.TeamSize==3 && Arrived.Lineup==Game.Lineup);
    return true;
}
#endif

#if WITH_EDITOR
#include "Hoops.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

// -game -TrioJourney -quickplaytestpad. Feed the controller before the next
// input frame, including the virtual XInput mapping in FSeatLobby::Poll.
// Only the clock and score are staged, after a real inbound and pause/resume.
void ACourtHUD::TickFrontJourney(float Dt)
{
    enum class EStep { Title, Home, Navigate, Join, Choose, Shuffle, Court, Edit, Return, Venue,
        Load, Tip, Pause, Resume, Final, Rematch, Exit, Change, Again, PauseNav, Done };
    struct FRun
    {
        EStep Step=EStep::Title;
        int Round=0, Court=-1, MatchSeed=0, DraftStep=0;
        int Navigation=0;
        bool InitialMotion=false,InitialEasy=false,KeyboardPass=false;
        float Wait=0, Live=0;
        FKey Held,Second;
        FString Layout;
        TArray<FName> Roster;
    };
    // One process per capture. Level travel replaces the HUD on each tip.
    static FRun Run;
    // InputKey may be observed immediately or on the next controller tick.
    // Keep both simultaneous pad edges through the release frame.
    Seats.ReplayMenu=Menu;
    Seats.ReplayOne=Run.Held;
    Seats.ReplayTwo=Run.Second;
    auto Send=[&](FKey Key,EInputEvent Event)
    {
        if (Event==IE_Pressed)
        {
            Seats.ReplayOne=Run.Held;
            Seats.ReplayTwo=Run.Second;
        }
        PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
            Key,Event,FPlatformTime::Cycles64()));
    };
    if (Run.Held.IsValid())
    {
        Send(Run.Held,IE_Released);
        Run.Held=FKey();
    }
    if (Run.Second.IsValid())
    {
        Send(Run.Second,IE_Released);
        Run.Second=FKey();
    }
    Run.Wait+=Dt;
    if (Run.Wait<.28f || Run.Step==EStep::Done) return;
    const bool PostGame=FParse::Param(FCommandLine::Get(),TEXT("PostGameCheck"));
    const bool TeamSweep=FParse::Param(FCommandLine::Get(),TEXT("TeamSelectSweep"));
    if (PostGame && !TeamSweep) { UE_LOG(LogTemp,Error,TEXT("PostGameCheck requires TeamSelectSweep")); FPlatformMisc::RequestExit(false); return; }
    const bool VirtualPad=(TeamSweep && !Run.KeyboardPass) || Run.Round!=0;
    const bool Spectate=Run.Round==2;
    constexpr int Size=FTrioFront::PerTeam;
    const FKey ConfirmKey=VirtualPad ? EKeys::N : EKeys::Enter;
    const FKey BackKey=VirtualPad ? EKeys::M : EKeys::Escape;
    const FKey RightKey=VirtualPad ? EKeys::L : EKeys::D;
    const FKey ShuffleKey=VirtualPad ? EKeys::O : EKeys::Q;
    auto Advance=[&](EStep Next,FKey Key=FKey())
    {
        UE_LOG(LogTemp,Display,TEXT("U1 JOURNEY round=%d pad=%d watch=%d step=%d page=%d key=%s"),
            Run.Round,int(VirtualPad),int(Spectate),int(Run.Step),int(Front),*Key.ToString());
        Run.Wait=0;
        Run.Step=Next;
        Run.Held=Key;
        if (Key.IsValid()) Send(Key,IE_Pressed);
    };
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("U1 JOURNEY FAIL %s round=%d step=%d page=%d size=%d time=%.2f paused=%d"),
            Reason,Run.Round,int(Run.Step),int(Front),M.TeamSize,M.Time,int(Seats.Paused));
        Run.Step=EStep::Done;
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (Run.Wait>12.f) return Fail(TEXT("timeout"));
    if (FScreenshotRequest::IsScreenshotRequested()) return;
    const auto Layout=Seats.Encode();
    const auto Names=[&]()
    {
        TArray<FName> Ids;
        for (int I:M.Players()) Ids.Add(M.Data[I].Id);
        return Ids;
    };
    switch (Run.Step)
    {
    case EStep::Title:
        if (WalkClock>=3.f) Advance(EStep::Home,ConfirmKey);
        break;
    case EStep::Home:
        if (Front!=EFront::Home) break;
        if (M.TeamSize!=Size || CourtView.TeamSize!=Size) return Fail(TEXT("3v3 home"));
        if (PostGame && Run.Round>0)
        {
            if (!HomeCast.Scene || Arcs[0][0]) return Fail(TEXT("animated Home on arc-free court"));
            if (Run.Round==2)
            {
                UE_LOG(LogTemp,Display,TEXT("POSTGAME PASS rematch, main menu, change teams, animated home"));
                Advance(EStep::Done);
                FPlatformMisc::RequestExit(false);
                break;
            }
        }
        if (Run.Round==3)
        {
            UE_LOG(LogTemp,Display,TEXT("U1 JOURNEY PASS 3v3 keyboard and virtual pad plus Watch"));
            Advance(EStep::Done);
            if (FParse::Param(FCommandLine::Get(),TEXT("autotest")))
                UGameplayStatics::OpenLevel(this,FName(Arenas[0]),true,TEXT("JourneyComplete"));
            else FPlatformMisc::RequestExit(false);
            break;
        }
        if (HomeChoice!=0) return Fail(TEXT("default Quick Play focus"));
        if (PostGame) { Advance(EStep::Join); break; }
        Run.KeyboardPass=TeamSweep;
        Run.InitialMotion=ReducedMotion;
        Run.InitialEasy=FGameDifficulty::IsEasyDifficulty();
        Run.Navigation=0;
        Advance(EStep::Navigate);
        break;
    case EStep::Navigate:
    {
        // Exercise the real keyboard and virtual controller paths before drafting.
        const FKey Up=VirtualPad ? EKeys::I : EKeys::Up;
        const FKey Down=VirtualPad ? EKeys::K : EKeys::Down;
        const FKey Left=VirtualPad ? EKeys::J : EKeys::Left;
        const FKey Settings=VirtualPad ? EKeys::U : EKeys::X;
        struct FEdge { EFront Page; int Row; FKey Key; bool Guide=false, Advanced=false, Quit=false, MotionChanged=false, EasyChanged=false; };
        const FEdge Edges[]={
            {EFront::Home,0,Left},{EFront::Home,0,RightKey},{EFront::Home,0,Up},
            {EFront::Home,3,ConfirmKey},{EFront::Home,3,BackKey,false,false,true},{EFront::Home,3,Up},
            {EFront::Home,2,ConfirmKey},{EFront::Home,2,RightKey,true},{EFront::Home,2,Left,true,true},
            {EFront::Home,2,BackKey,true},{EFront::Home,2,Settings},
            {EFront::Display,2,Up},{EFront::Display,2,Up},{EFront::Display,2,RightKey},
            {EFront::Display,2,Left,false,false,false,false,true},
            {EFront::Display,2,ConfirmKey},{EFront::Display,2,Up,false,false,false,false,true},
            {EFront::Display,2,ConfirmKey,false,false,false,false,true},
            {EFront::Display,2,BackKey,false,false,false,true,true},
            {EFront::Home,2,Settings},{EFront::Display,2,BackKey},
            {EFront::Home,2,Up},{EFront::Home,1,RightKey},{EFront::Home,1,Left},
            {EFront::Home,1,ConfirmKey},{EFront::Controllers,1,BackKey},
            {EFront::Home,1,Up},{EFront::Home,0,ShuffleKey},{EFront::Draft,0,BackKey},
            {EFront::Home,0,ConfirmKey},{EFront::Controllers,0,BackKey},
            {EFront::Home,0,Spectate ? Down : FKey()}
        };
        const auto& Edge=Edges[Run.Navigation];
        if (TeamSweep && VirtualPad && Run.Navigation==1 && !Capture.IsEmpty())
            BrandStill(TEXT("Home-3v3"),true);
        if (Front!=Edge.Page || HomeChoice!=Edge.Row || M.TeamSize!=Size || CourtView.TeamSize!=Size)
            return Fail(TEXT("3v3 menu focus"));
        if (HomeControls!=Edge.Guide || QuitPrompt!=Edge.Quit || (HomeControls && ControlsPage.Advanced!=Edge.Advanced))
            return Fail(TEXT("Home Controls or quit confirmation"));
        if (FGameDifficulty::IsEasyDifficulty()!=Run.InitialEasy ||
            (Front==EFront::Display && PendingEasy!=(Run.InitialEasy!=Edge.EasyChanged)))
            return Fail(TEXT("difficulty toggle or cancel"));
        if (TeamSweep && VirtualPad && Front==EFront::Display && DisplayRow==7 && !Edge.EasyChanged && !Capture.IsEmpty())
            BrandStill(TEXT("Settings-Difficulty"),true);
        if (ReducedMotion!=Run.InitialMotion) return Fail(TEXT("motion changed before Apply"));
        if (Front==EFront::Display && PendingReducedMotion!=(Run.InitialMotion!=Edge.MotionChanged))
            return Fail(TEXT("motion toggle or cancel"));
        if (Front==EFront::Controllers && Watching()!=(HomeChoice==1)) return Fail(TEXT("lobby mode"));
        if (Front==EFront::Draft && !IsExhibition()) return Fail(TEXT("exhibition shortcut"));
        const bool Finished=++Run.Navigation==int(UE_ARRAY_COUNT(Edges));
        if (Finished && Run.KeyboardPass)
        {
            Run.KeyboardPass=false;
            Run.Navigation=0;
            Advance(EStep::Navigate);
        }
        else Advance(Finished ? EStep::Join : EStep::Navigate,Edge.Key);
        break;
    }
    case EStep::Join:
        if (HomeChoice!=int(Spectate)) return Fail(TEXT("mode"));
        if (M.TeamSize!=Size || CourtView.TeamSize!=Size) return Fail(TEXT("format"));
        Advance(EStep::Choose,ConfirmKey);
        break;
    case EStep::Choose:
        if (Front!=EFront::Controllers) break;
        if (Watching()!=Spectate || (!Spectate && Layout[0]!=(VirtualPad ? '2' : '1')))
            return Fail(TEXT("device"));
        Run.Layout=Layout;
        Advance(EStep::Shuffle,ConfirmKey);
        break;
    case EStep::Shuffle:
        if (Front!=EFront::Draft) break;
        {
            // Use the same virtual XInput edges as controller select, including an undo,
            // two independent cursors and separate confirmations before travel.
            auto Shot=[&](const TCHAR* Label)
            {
                if (TeamSweep && !PostGame && !Capture.IsEmpty() && !Saved.Contains(Label))
                {
                    Saved.Add(Label);
                    FScreenshotRequest::RequestScreenshot(Capture / (FString(Label)+TEXT(".png")),false,false);
                }
            };
            const FKey RandomKey=VirtualPad ? EKeys::U : EKeys::X;
            if (!TeamSweep)
            {
                if (!Selection.Complete()) { Advance(EStep::Shuffle,Selection.Count[0]<3 ? RandomKey : FKey()); break; }
                Advance(EStep::Court);
                break;
            }
            auto Both=[&](FKey One,FKey Two)
            {
                Advance(EStep::Shuffle,One);
                Run.Second=Two;
                if (Two.IsValid()) Send(Two,IE_Pressed);
                ++Run.DraftStep;
            };
            if (Selection.AwayPad!=2) return Fail(TEXT("second Xbox seat"));
            switch (Run.DraftStep)
            {
            case 0: Both(ConfirmKey,EKeys::NumPadOne); break;
            case 1: Both(RightKey,EKeys::NumPadSix); break;
            case 2:
                if (Selection.Count[0]!=1 || Selection.Count[1]!=1 || Selection.Focus[0]!=1 || Selection.Focus[1]!=12)
                    return Fail(TEXT("simultaneous pick and browse"));
                Shot(TEXT("TeamSelect-Dual-Mid"));
                if (!FScreenshotRequest::IsScreenshotRequested()) Both(ShuffleKey,EKeys::NumPadThree);
                break;
            case 3:
                if (Selection.Count[0]!=1 || Selection.Focus[0]!=1 || Selection.Count[1]!=2) return Fail(TEXT("Y leaves draft unchanged"));
                Both(FKey(),EKeys::NumPadTwo);
                break;
            case 4:
                if (Selection.Count[1]!=1) return Fail(TEXT("undo"));
                Both(ConfirmKey,EKeys::NumPadOne);
                break;
            case 5: Both(RandomKey,EKeys::NumPadThree); break;
            case 6:
                if (!Selection.Complete() || !DraftIssue().IsEmpty()) return Fail(TEXT("lineups"));
                Both(VirtualPad ? EKeys::H : EKeys::P,FKey());
                break;
            default:
                if (!Selection.Ready[0] || Selection.Ready[1]) return Fail(TEXT("independent confirmations"));
                Shot(TEXT("TeamSelect-Dual-Ready"));
                Run.DraftStep=0;
                Advance(EStep::Court);
                break;
            }
        }
        break;
    case EStep::Court:
        if (!DraftIssue().IsEmpty()) return Fail(TEXT("shuffle"));
        if (TeamSweep) { Advance(EStep::Edit,EKeys::NumPadFive); break; }
        Advance(EStep::Edit,VirtualPad ? EKeys::H : EKeys::P);
        break;
    case EStep::Edit:
        if (Front==EFront::CourtSelect) Advance(EStep::Return,BackKey);
        break;
    case EStep::Return:
        if (TeamSweep && Front==EFront::Draft)
        {
            Advance(EStep::Venue,EKeys::H);
            Run.Second=EKeys::NumPadFive;
            Send(Run.Second,IE_Pressed);
        }
        else if (Front==EFront::Draft) Advance(EStep::Venue,VirtualPad ? EKeys::H : EKeys::P);
        break;
    case EStep::Venue:
        if (Front!=EFront::CourtSelect) break;
        Run.Court=(Venue+1)%Arenas.Num();
        Run.MatchSeed=Seed;
        Run.Roster.Reset();
        for (int I=0;I<Size*2;++I)
            Run.Roster.Add(Heroes[Picks[I]].Row->Id);
        Advance(EStep::Load,RightKey);
        break;
    case EStep::Load:
        if (Venue!=Run.Court) return Fail(TEXT("venue"));
        Advance(EStep::Tip,ConfirmKey);
        break;
    case EStep::Tip:
        if (Front==EFront::Loading) Advance(EStep::Pause,ConfirmKey);
        break;
    case EStep::Pause:
    case EStep::Rematch:
    case EStep::Again:
        if (Front!=EFront::Game || M.Live<1.1f || M.Phase==EPlay::Final) break;
        if (M.TeamSize!=Size || CourtView.TeamSize!=Size || M.T.Regulation!=180 ||
            Layout!=Run.Layout || Auto!=Spectate || Watching()!=Spectate || ResultFaces.Num()!=2*Size)
            return Fail(TEXT("start"));
        if (Run.Step==EStep::Again)
        {
            if (!Seats.Continue || Names()==Run.Roster) return Fail(TEXT("Watch auto-advance"));
            M.Score[0]=2;
            M.Time=.01f;
            Advance(EStep::Exit);
            break;
        }
        if (Names()!=Run.Roster || Venue!=Run.Court || Seed!=Run.MatchSeed) return Fail(TEXT("travel"));
        if (TeamSweep && !PostGame)
        {
            Run.Navigation=0;
            Advance(EStep::PauseNav,EKeys::H);
            break;
        }
        if (Run.Step==EStep::Pause)
            Advance(EStep::Resume,VirtualPad ? EKeys::H : EKeys::P);
        else
        {
            M.Score[0]=2;
            M.Time=.01f;
            Advance(EStep::Exit);
        }
        break;
    case EStep::PauseNav:
    {
        struct FEdge { int Row; FKey Key; bool Guide=false, Advanced=false, More=false; };
        const FEdge Edges[]={
            {0,FKey()},{0,EKeys::K},{1,EKeys::N},{1,EKeys::L,true},{1,EKeys::J,true,true},
            {1,EKeys::M,true},{1,EKeys::K},{2,EKeys::K},{3,EKeys::K},{0,EKeys::U},
            {0,EKeys::M,false,false,true},{0,EKeys::N}
        };
        if (Run.Navigation==UE_ARRAY_COUNT(Edges))
        {
            if (Seats.Paused || M.Paused) return Fail(TEXT("resume from pause menu"));
            UE_LOG(LogTemp,Display,TEXT("TEAM SELECT SWEEP PASS dual Xbox pick, browse, Y idle, random, undo, confirm, travel"));
            Run.Step=EStep::Done;
            FPlatformMisc::RequestExit(false);
            break;
        }
        const auto& Edge=Edges[Run.Navigation];
        if (!Seats.Paused || !M.Paused || Seats.Row!=Edge.Row || Seats.Controls!=Edge.Guide ||
            PauseMore!=Edge.More || (Seats.Controls && ControlsPage.Advanced!=Edge.Advanced))
            return Fail(TEXT("pause focus or Controls page"));
        if (!Run.Navigation && !Capture.IsEmpty()) BrandStill(TEXT("Pause-3v3"),true);
        ++Run.Navigation;
        Advance(EStep::PauseNav,Edge.Key);
        break;
    }
    case EStep::Resume:
        if (!Seats.Paused || !M.Paused) return Fail(TEXT("pause"));
        Run.Live=M.Live;
        Advance(EStep::Final,ConfirmKey);
        break;
    case EStep::Final:
        if (M.Paused || M.Live<=Run.Live) return Fail(TEXT("resume"));
        if (M.Phase!=EPlay::Final)
        {
            M.Score[0]=2;
            M.Time=.01f;
            break;
        }
        if (HoldingScore() || (PostGame && !JourneyResultsDrawn)) break;
        if (Spectate) Advance(EStep::Again,ShuffleKey);
        else { ++Run.MatchSeed; Advance(EStep::Rematch,ConfirmKey); }
        break;
    case EStep::Exit:
        if (M.Phase!=EPlay::Final || HoldingScore()) break;
        if (PostGame)
        {
            if (!JourneyResultsDrawn) break;
            ReducedMotion=false; // Exercise the live Home animation even with reduced motion configured.
        }
        if (Run.Round==1) Advance(EStep::Change,EKeys::U);
        else { ++Run.Round; Advance(EStep::Home,BackKey); }
        break;
    case EStep::Change:
        if (Front!=EFront::Controllers) break;
        if (!IsTrio() || Layout!=Run.Layout) return Fail(TEXT("change teams"));
        ++Run.Round;
        Advance(EStep::Home,BackKey);
        break;
    case EStep::Done:
        break;
    }
}
#endif
