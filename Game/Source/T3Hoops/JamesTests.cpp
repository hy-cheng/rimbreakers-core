#include "Match.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "CardState.h"
#include "DraftProfile.h"
#include "DunkFlight.h"
#include "RulesBake.h"
#include "TeamSelect.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJamesTest,"T3.Trio.James",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FJamesTest::RunTest(const FString&)
{
    // Exercise the private source before the approved art/table import.
    FString Json;
    if (!TestTrue(TEXT("Roster source"),FFileHelper::LoadFileToString(Json,
        *(FPaths::ProjectDir()/TEXT("../design/ABILITIES_V2.json"))))) return false;
    auto* Roster=NewObject<UDataTable>();
    const auto Errors=BakeRoster(*Roster,Json);
    for (const auto& E:Errors) AddError(E);
    if (!TestEqual(TEXT("Full roster"),Roster->GetRowMap().Num(),26)) return false;
    const auto* D=Roster->FindRow<FAthleteRow>("james",TEXT("Test"));
    if (!TestNotNull(TEXT("James"),D)) return false;
    TestTrue(TEXT("Identity"),D->DisplayName=="JAMES" && D->JerseyNumber=="23" &&
        D->StarArchetype=="Highflyer" && IsForwardHero(D->Id));
    TestTrue(TEXT("Ratings"),D->Power==95 && D->Pace==95 && D->Finish==95 &&
        D->Range==75 && D->Steal==75 && D->Block==75 && D->Handle==75 && FTeamSelect::CardHandle(*D)==75);
    struct FEntry { const FAthleteRow* Row=nullptr; };
    FEntry Cards[26]{};
    int Slot=0;
    for (FName Key:Roster->GetRowNames())
        if (Key!="james") Cards[Slot++].Row=Roster->FindRow<FAthleteRow>(Key,TEXT("Cast"));
    Cards[25].Row=D;
    FTrioFront::FPicks Picks{};
    FTeamSelect Draft;
    const auto Cast=FTeamSelect::CinematicPool(Cards);
    TestTrue(TEXT("Standard cinematic cast only"),D->bIsBoss && Cast.Num()==25 && !Cast.Contains(25));
    int32 Rarity=0;
    FString Portrait;
    GConfig->GetInt(TEXT("Athlete.james"),TEXT("Rarity"),Rarity,GGameIni);
    GConfig->GetString(TEXT("Athlete.james"),TEXT("Portrait"),Portrait,GGameIni);
    TestTrue(TEXT("Legendary portrait"),Rarity==5 && Portrait=="/Game/Hoops/Results/james.james");
    Draft.Focus[1]=25;
    TestFalse(TEXT("CPU cannot select James"),Draft.Pick(Picks,Cards,1,false));
    Draft.BrowseCPU(Picks,Cards,1.f);
    TestTrue(TEXT("CPU skips James"),Draft.Focus[1]!=25);
    for (int J=0;J<3;++J)
        TestTrue(TEXT("CPU shuffle"),Draft.Pick(Picks,Cards,1,true) && Picks[3+J]!=25);
    Draft.Focus[0]=25;
    TestFalse(TEXT("Home cannot select James"),Draft.Pick(Picks,Cards,0,false));
    TestEqual(TEXT("Wrap forward past James"),FTeamSelect::NextVisible(Cards,24,1),0);
    TestEqual(TEXT("Wrap backward past James"),FTeamSelect::NextVisible(Cards,0,-1),24);
    Swap(Cards[7],Cards[25]);
    TestEqual(TEXT("Skip an interior boss"),FTeamSelect::NextVisible(Cards,6,1),8);
    TestEqual(TEXT("Keep public last slot"),FTeamSelect::NextVisible(Cards,0,-1),25);
    Swap(Cards[7],Cards[25]);
    FAthleteRow OtherBoss=*Cards[0].Row;
    OtherBoss.bIsBoss=true;
    FEntry Restricted[2]{{&OtherBoss},{D}};
    TestFalse(TEXT("Any flagged hero is hidden"),FTeamSelect::Visible(&OtherBoss));
    TestFalse(TEXT("Random cannot pick bosses"),Draft.Pick(Picks,Restricted,0,true));
    const FDraftProfile Bio(*D,TEXT("Forward"),3,FCourtGlyphs{ECourtFamily::Xbox});
    TestTrue(TEXT("Single-line profile"),Bio.PlaystyleOnly && Bio.Playstyle=="Playstyle: The GOAT." &&
        Bio.Heading.IsEmpty() && Bio.Moves.IsEmpty() && D->UltimateName.IsEmpty() && D->UltimatePrimary.IsEmpty());
    FTrioFront::FPicks RandomTeams{};
    for (int Round=0;Round<32;++Round)
    {
        TestTrue(TEXT("Quick Play shuffle"),FTrioFront::Shuffle(RandomTeams,Cards));
        for (int Pick:RandomTeams) TestTrue(TEXT("No boss on random teams"),Pick!=25);
    }
    FMatch M;
    const FName Lineup[]={"james","mina_takahashi","camille_laurent","amara_okafor","ishani_menon","sina_taufa"};
    M.Start(-1,119,Lineup,180,true,FString(),3);
    TestTrue(TEXT("Live boss spawn"),M.DunkOnly(0) && M.Data[0].Handle==75 && M.A[0].ForwardRig && !M.A[0].Meter);
    for (const TCHAR* Asset:{TEXT("/Game/Cast6/Mesh/James/SK_James.SK_James"),
        TEXT("/Game/Cast6/Materials/James/T_James_Kit_Home.T_James_Kit_Home"),
        TEXT("/Game/Cast6/Materials/James/T_James_Kit_Away.T_James_Kit_Away"),
        TEXT("/Game/Hoops/Results/james.james")})
        TestNotNull(Asset,LoadObject<UObject>(nullptr,Asset));
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live=10;
    M.A[0].Meter=0;
    M.Award(0,FMatch::Make,100);
    M.Earn(0,FMatch::PlayCredit);
    TestEqual(TEXT("No charge"),int(M.A[0].Meter),0);
    M.A[0].Meter=100;
    const FCardState Card(M,0);
    TestTrue(TEXT("No Ultimate even with stale charge"),!Card.CanFire && !Card.Full && Card.Blocker.IsEmpty() &&
        !M.CanAfford(0,true) && !M.AutoUltimate(0) && !M.Commit(0,{}));
    for (bool Traffic:{false,true})
    for (double Range:{.6,2.5,4.7,5.85})
    {
        auto Play=M;
        auto& P=Play.A[0];
        P.P=Play.Ball=Play.Rim(0)-V2(Range,0);
        P.Fuel=Traffic ? 0 : Play.T.MaxTurbo;
        P.Velocity=V2(6,0);
        for (int J:Play.Opponents(0)) Play.A[J].P=Traffic ? P.P+V2(.4,.12*(J-4)) : Play.Rim(1);
        FCommands C;
        C.Move=V2(1,0);
        C.Shoot=true;
        C.Turbo=Range>4.75;
        Play.HandleShot(0,C,1.f/60,Traffic);
        TestTrue(TEXT("Power even through contact"),Play.Phase==EPlay::Dunk && !P.Lay &&
            P.Finish==EFinish::Power && !Play.Scoop && DunkFlight::Path(Play).Top()<=DunkFlight::DunkCeilingM);
    }
    {
        auto Play=M;
        Play.LocalTeams=true;
        Play.Cpu[0]=false;
        Play.PassReceiver=0;
        Play.Passer=1;
        Play.Script[0].ShootHeld=true;
        Play.A[0].P=Play.Rim(0)-V2(2,0);
        TestTrue(TEXT("Queued hit-ahead"),Play.StartCatchFinish(0,nullptr,1.f/60) &&
            Play.Phase==EPlay::Dunk && Play.A[0].Finish==EFinish::Power && !Play.A[0].Lay);
    }
    {
        auto Play=M;
        Play.A[0].P=Play.Rim(0)-V2(2,0);
        Play.StartLay(0,"OB_Euro_Step",true);
        TestTrue(TEXT("Euro link"),Play.Phase==EPlay::Dunk && !Play.A[0].Lay);
    }
    for (bool Forward:{false,true})
    for (bool Traffic:{false,true})
    for (int Finish:{64,65})
    {
        auto Play=M;
        Play.Data[0]=Play.Data[1];
        Play.Data[0].Finish=Finish;
        auto& H=Play.A[0];
        H.ForwardRig=Forward;
        H.P=Play.Rim(0)-V2(.6,0);
        H.Velocity=V2(5,0);
        for (int J:Play.Opponents(0)) Play.A[J].P=Traffic ? Play.Rim(0) : Play.Rim(1);
        FCommands Press;
        Press.Shoot=Press.Turbo=true;
        Press.Move=V2(1,0);
        const bool Allowed=Finish>=65 || (Forward && !Traffic);
        TestEqual(TEXT("Finish gate"),Play.MayDunk(0),Allowed);
        TestEqual(TEXT("Poster gate"),Play.MayDunk(0,true),Finish>=65);
        Play.HandleShot(0,Press,1.f/60,true);
        if (!Allowed) TestTrue(TEXT("Layup only"),H.Lay>0 && Play.Phase!=EPlay::Dunk);
        else if (!Traffic) TestTrue(TEXT("Open dunk"),Play.Phase==EPlay::Dunk);
    }
    M.A[0].P=M.Rim(0)-V2(M.ThreeLine()+.1,0);
    FCommands Drive;
    Drive.Shoot=Drive.Turbo=true;
    Drive.Move=V2(1,0);
    M.A[0].Velocity=V2(6,0);
    M.HandleShot(0,Drive,1.f/60,true);
    TestTrue(TEXT("Outside arc"),M.Phase!=EPlay::Dunk && !M.A[0].Lay);
    return true;
}
#endif
