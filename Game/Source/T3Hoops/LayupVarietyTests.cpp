#include "OffenseView.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLayupVarietyTest,"T3.Stride.LayupVariety",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLayupVarietyTest::RunTest(const FString&)
{
    // Each row starts a new match. Consecutive attempts change shooter,
    // team and attack direction while keeping the same rim-relative drive.
    struct FCase
    {
        FName Profile;
        double Angle, Range;
        float Speed;
        FName First, Second;
    };
    const FCase Cases[]={
        {"OB_Finger_Roll",0,2,4,"Layup_R","OB_Finger_Roll"},
        {"OB_Finger_Roll",53,2,4,"OB_Finger_Roll","Layup_L"},
        {"OB_Finger_Roll",-53,2,4.56f,"OB_Rim_D07","OB_Finger_Roll"},
        {"OB_Finger_Roll",27,2,5.5f,"OB_Power_Lay","OB_Finger_Roll"},
        {"OB_Euro_Step",-27,2,4,"OB_Rim_D03","OB_Euro_Step"},
        {"OB_Floater",12,2.7,4,"OB_Rim_D04","OB_Floater"},
        {"OB_Reverse",-80,2,4,"OB_Reverse","OB_Reverse"},
        {"OB_Euro_Step",0,2,4,"OB_Euro_Step","OB_Euro_Step"},
        {"OB_Euro_Step",0,2,.3f,"Layup_R","Layup_R"},
        {"OB_Finger_Roll",27,2,2.9f,"Layup_L","Layup_L"},
        {"OB_Finger_Roll",0,1,0,"OB_Rim_D06","OB_Rim_D06"}
    };
    FMatch M;
    for (const auto& Row:Cases)
    {
        M.Start(0,404,nullptr,180,false,FString(),3);
        M.ConfigureQuickMatch();
        TestTrue(TEXT("No history across matches"),M.LastLayTake.IsNone());
        for (int Attempt=0;Attempt<3;++Attempt)
        {
            const int I=Attempt==1 ? 3 : Attempt;
            M.Gain(I);
            auto& P=M.A[I];
            const V2 Dir=V2(M.TeamOf(I) ? -1 : 1,0).GetRotated(Row.Angle);
            P.P=M.Rim(M.TeamOf(I))-Dir*Row.Range;
            P.Face=Dir;
            P.RunIn=Dir*Row.Speed;
            P.Finish=EFinish::Lay;
            M.StartLay(I,Row.Profile,false);
            TestTrue(*FString::Printf(TEXT("%s %.1f attempt %d"),*Row.Profile.ToString(),Row.Angle,Attempt),P.LayTake==Row.First || P.LayTake==Row.Second);
            TestEqual(TEXT("Physical profile unchanged"),P.MoveClip,Row.Profile);
            TestEqual(TEXT("Original hand"),P.LayLeft,Row.Angle>.01);
            TestEqual(TEXT("Release clock from profile"),P.LaySpan,M.LayTiming.Span(M.MoveTiming(Row.Profile).LayTime));
            TestEqual(TEXT("History stores actual take"),M.LastLayTake,P.LayTake);
            P.Cancel();
        }
    }
    return true;
}
#endif
