#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCurtainCallTrioClockTest,"T3.Rules.CurtainCallTrioClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCurtainCallTrioClockTest::RunTest(const FString&)
{
    const FName Six[]={"ji_yeon_park","mina_takahashi","camille_laurent",
        "amara_okafor","ishani_menon","sina_taufa"};
    FCommands B,X;
    B.Pick=true;
    X.Shoot=true;
    for (int Case=0; Case<3; ++Case)
    {
        FMatch M;
        M.Start(0,119,Six,180,false,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=5;
        M.Passives=true;
        for (int J=1; J<6; ++J) M.A[J].P=V2(-6+J,4);
        auto& P=M.A[0];
        P.P=M.Rim(0)-V2(2.7,0);
        P.Face={1,0};
        const auto& Euro=M.MoveTiming("OB_Euro_Step");
        if (Case==0)
        {
            // Drive into the real cancel window. B arrives 9 ms before
            // the final plant and the next tick straddles it by 7 ms.
            P.Finish=EFinish::Lay;
            P.Velocity={4,0};
            M.StartLay(0,"OB_Euro_Step",false);
            if (!TestTrue(TEXT("Drive enters Euro"),P.MoveClip=="OB_Euro_Step")) return false;
            const float End=Euro.ChainCancelEndS/P.GroundRate;
            if (!TestTrue(TEXT("Accelerated window"),P.GroundRate>1 && End>.009f)) return false;
            M.Act(0,{},End-.009f);
            if (!TestTrue(TEXT("Euro accepts B"),M.CanChain(0))) return false;
            M.Act(0,B,.004f);
            TestTrue(TEXT("B buffered on Euro"),P.Link.Queued && P.Lay>0);
            M.Act(0,{},.012f);
            if (!TestTrue(TEXT("B started planted Quick"),P.Link.Clip=="OB_Link_Euro_Step_To_Quick_L")) return false;
            TestTrue(TEXT("Only remaining wall time enters link"),FMath::IsNearlyEqual(P.Link.Age,.007f,.00001f));
            M.Act(0,{},.01f);
            TestTrue(TEXT("Link advances once"),FMath::IsNearlyEqual(P.Link.Age,.017f,.00001f));
            continue;
        }

        // Start a neutral B from each hand. Seek the single-clock source
        // near its plant, then press X against help to enter the Euro.
        P.Left=Case==2;
        M.Act(0,B,1.f/60);
        if (!TestTrue(TEXT("Quick started"),P.CrossAge>0 && (P.MoveClip=="OB_Quick_L" || P.MoveClip=="OB_Quick_R"))) return false;
        P.CrossAge=M.MoveTiming(P.MoveClip).ChainCancelEndS-.01f;
        P.Velocity={4,0};
        M.A[3].P=P.P+V2(.65,1.25);
        M.Act(0,X,.016f);
        const auto* Branch=M.T.HandleBranches.Find(P.Link.Clip);
        if (!TestTrue(TEXT("X entered Euro link"),Branch && Branch->Destination=="OB_Euro_Step" && P.Lay>0)) return false;
        TestTrue(TEXT("Incoming remainder"),FMath::IsNearlyEqual(P.Link.Age,.006f,.00001f));
        const float Resume=Branch->ResumeS;
        const float Rate=P.GroundRate;
        M.Act(0,{},Branch->DurationS-P.Link.Age+.003f);
        TestTrue(TEXT("Euro resumes with fractional remainder"),P.Link.Clip.IsNone() &&
            FMath::IsNearlyEqual(P.Lay,Resume+.003f*Rate,.0001f) &&
            FMath::IsNearlyEqual(P.LayElapsed,Resume/Rate+.003f,.0001f));
        const float Before=P.Lay;
        M.Act(0,{},.01f);
        TestTrue(TEXT("First full tick advances without a pause"),FMath::IsNearlyEqual(P.Lay-Before,.01f*Rate,.0001f));
    }
    return true;
}
#endif
