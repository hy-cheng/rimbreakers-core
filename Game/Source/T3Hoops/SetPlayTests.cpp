#include "SetPlay.h"
#include "SetBook.h"
#include "AIAdvantage.h"
#include "TrioPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSetEntryTest, "T3.Policy.Three.EarlyEntry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSetEntryTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Players[] = {"val_kovacs","mina_takahashi","dani_reyes",
                             "camille_laurent","amara_okafor","soraia_vance"};
    for (int Side : {0,1})
    for (int Entry : {0,1})
    {
        FMatch M;
        FName Lineup[6];
        for (int J=0; J<6; ++J) Lineup[J]=Players[(J+3*Side)%6];
        M.Start(-1,75,Lineup,300,true,FString(),3);
        M.ConfigureQuickMatch();
        const int Lead=M.First(Side), Wing=Lead+1, D=M.First(1-Side);
        M.Phase=EPlay::Loose;
        M.Gain(Lead);
        M.Live=88.45f;
        M.Clock=9.4f;
        M.Passer=-1;
        const auto In=Unit(M.Rim(Side));
        const auto Place=[&](int J,double X,double Y,int Mark) {
            auto &P=M.A[J];
            P.Cancel();
            P.P=P.Prev=In*X+Across(In)*Y;
            P.Velocity={};
            P.Face=M.TeamOf(J)==Side ? In : -In;
            P.Meter=0;
            P.Mark=Mark;
            P.Route=ERoute::Space;
            M.Plans[J]={};
        };
        // An available wing well beyond shooting range. Her marker is
        // protecting the rim and recovers while the pass is in the air.
        Place(Lead,2.52,1.01,D);
        Place(Wing,4.1,5.5,D+2);
        Place(Lead+2,4.4,-5.2,D+1);
        Place(D,3.4,.7,Lead);
        Place(D+1,5.7,-3.2,Lead+2);
        Place(D+2,9.51,.13,Wing);
        M.Ball=M.A[Lead].P;
        M.A[Lead].Caught=2;
        auto &S=M.Audit.Set;
        S={};
        S.Trip=M.Id;
        S.Index=Book::AwayIndex;
        S.Slots[Book::Lead]=Lead;
        S.Slots[Book::Wing]=Wing;
        S.Slots[Book::Post]=Lead+2;
        S.Phase=Entry;
        S.Since=M.Live-.08f;
        TestTrue(TEXT("Throw immediately to the planned wing"),
            RunSet(M,FPlanRead(M,Lead)) && M.Plans[Lead].Edge.Pass && M.Plans[Lead].Edge.PassTarget==Wing);
        TestTrue(TEXT("Wait for the catch before starting the screen"),S.Phase==1 && !S.Screens);
        M.Phase=EPlay::Pass;
        UpdateSet(M,M);
        TestEqual(TEXT("Flight cannot count as a catch"),S.Phase,1);
        M.Live+=.4f;
        M.Phase=EPlay::Carry;
        M.Owner=Wing;
        M.Passer=Lead;
        M.Ball=M.A[Wing].P;
        M.A[Wing].Caught=.05f;
        Place(D+2,5.05,4.9,Wing);
        TestTrue(TEXT("Pass still has its normal kick tracking"),IsKickCatch(M,Wing));
        UpdateSet(M,M);
        TestEqual(TEXT("Recognize the actual receiver"),S.Phase,2);
        UpdateSet(M,M);
        TestTrue(TEXT("A routine catch keeps the next cut"),S.Phase==2 && S.Exit==FSetCall::None);
        M.Audit.Help.Id=M.Id;
        M.Audit.Help.Handler=Wing;
        M.Audit.Help.Screen=-1;
        M.Audit.Help.Vacated=Lead;
        M.Audit.Help.Until=M.Live+.3f;
        UpdateSet(M,M);
        TestTrue(TEXT("Leave the play when help abandons a teammate"),S.Exit==FSetCall::Advantage);
    }
    return true;
}
#endif
