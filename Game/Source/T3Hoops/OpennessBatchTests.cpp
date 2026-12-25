#include "Match.h"
#include "ShotOpenness.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// Acceptance batch for "Shot openness: graded contest and earned space" (BASKETBALL_FIRST.md):
// make % by openness band from free-running CPU 3v3 games at even ratings. Every athlete gets the
// same Range, Finish, Handle and Guard, so the bands differ only by openness. Twelve 180 s games
// (~20 s). Balance is informational: the test checks only that releases were graded, and every
// units log carries the OPENNESS BAND table.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpennessBatch,"T3.Openness.EvenRatingsBatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOpennessBatch::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    constexpr int Even=70;
    enum { Contested, Earned, OpenIsh, WideOpen, Bands };
    const TCHAR* Names[Bands]={TEXT("contested"),TEXT("earned space"),TEXT("open-ish"),TEXT("wide open")};
    enum { Green, Good, Red, Grades };
    const TCHAR* GradeNames[Grades]={TEXT("green"),TEXT("good"),TEXT("red")};
    int Shots[Bands]={}, Makes[Bands]={}, Greens[Bands]={};
    int GradeShots[Bands][Grades]={}, GradeMakes[Bands][Grades]={};
    double Chance[Bands]={}, Team[Bands]={};
    // Contested shots by defenders contesting at 0.5 or more: single, double, triple.
    int MenShots[3]={}, MenMakes[3]={};
    double MenChance[3]={};
    int Games=0, Total=0;
    for (int Seed:{119,13,404,73,97,1097,7,21,55,211,333,777})
    {
        FMatch M;
        M.Start(-1,Seed,nullptr,180,false,FString(),3);
        M.ConfigureQuickMatch();
        if (!TestEqual(TEXT("Six athletes"),M.PlayerCount(),6)) continue;
        for (int I:M.Players())
        {
            auto& D=M.Data[I];
            D.Range=D.Finish=D.Handle=D.Steal=D.Block=Even;
        }
        int Pending=-1, PendingGrade=Red, PendingMen=-1;
        const auto Bound=ShotOpenness::OnRelease.AddLambda([&](const FMatch& Game,int,const FShotGrade& Grade,
            const ShotOpenness::FRead& Open)
        {
            if (&Game!=&M) return;
            const int B=Open.Band==ShotOpenness::EBand::Contested ? Contested : Open.Earned ? Earned :
                Open.Band==ShotOpenness::EBand::WideOpen ? WideOpen : OpenIsh;
            ++Shots[B];
            Team[B]+=Open.Team;
            Greens[B]+=Grade.Band==FShotGrade::EBand::Perfect;
            PendingGrade=Grade.Band==FShotGrade::EBand::Perfect ? Green : Grade.Band==FShotGrade::EBand::Good ? Good : Red;
            Pending=B;
            PendingMen=Open.Band==ShotOpenness::EBand::Contested ? FMath::Clamp(Open.Contesters,1,3)-1 : -1;
        });
        int Frames=0;
        while (M.Phase!=EPlay::Final && Frames<60*300)
        {
            M.Step(Dt,{});
            ++Frames;
            if (Pending>=0)
            {
                // Shoot rolls Made and ChancePct right after the release event.
                Makes[Pending]+=M.Made;
                ++GradeShots[Pending][PendingGrade];
                GradeMakes[Pending][PendingGrade]+=M.Made;
                Chance[Pending]+=M.ChancePct;
                if (PendingMen>=0)
                {
                    ++MenShots[PendingMen];
                    MenMakes[PendingMen]+=M.Made;
                    MenChance[PendingMen]+=M.ChancePct;
                }
                ++Total;
                Pending=-1;
            }
        }
        ShotOpenness::OnRelease.Remove(Bound);
        ++Games;
    }
    TestTrue(TEXT("Games played"),Games>0);
    TestTrue(TEXT("Graded releases recorded"),Total>0);
    AddInfo(FString::Printf(TEXT("OPENNESS BATCH games=%d shots=%d ratings=%d"),Games,Total,Even));
    for (int B=0;B<Bands;++B)
    {
        const int N=FMath::Max(1,Shots[B]);
        const FString Line=FString::Printf(TEXT("OPENNESS BAND %s shots=%d make=%.1f%% expected=%.1f%% green=%.1f%% c=%.2f"),
            Names[B],Shots[B],100.*Makes[B]/N,Chance[B]/N,100.*Greens[B]/N,Team[B]/N);
        AddInfo(Line);
        UE_LOG(LogTemp,Display,TEXT("%s"),*Line);
        // Grade x openness: make % for green, good and red releases in this band.
        for (int G=0;G<Grades;++G)
        {
            const FString Cell=FString::Printf(TEXT("OPENNESS GRADE %s %s shots=%d make=%.1f%%"),Names[B],GradeNames[G],
                GradeShots[B][G],100.*GradeMakes[B][G]/FMath::Max(1,GradeShots[B][G]));
            AddInfo(Cell);
            UE_LOG(LogTemp,Display,TEXT("%s"),*Cell);
        }
    }
    const TCHAR* Men[3]={TEXT("single"),TEXT("double"),TEXT("triple")};
    for (int K=0;K<3;++K)
    {
        const int N=FMath::Max(1,MenShots[K]);
        const FString Line=FString::Printf(TEXT("OPENNESS CONTEST %s shots=%d make=%.1f%% expected=%.1f%%"),
            Men[K],MenShots[K],100.*MenMakes[K]/N,MenChance[K]/N);
        AddInfo(Line);
        UE_LOG(LogTemp,Display,TEXT("%s"),*Line);
    }
    return true;
}
#endif
