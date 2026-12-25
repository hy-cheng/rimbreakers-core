#include "CourtFeedback.h"
#include "Match.h"

#if WITH_EDITOR
// Seed 83 naturally fails Tala's first handle roll. Other fixtures put
// Vanishing Act on either team with a defender in reach of the tell.
void CourtFeedback::StageProof(FMatch& M,int Frame)
{
    const bool Handle=M.Data[0].Id=="tala_dizon";
    const int I=Handle || M.Data[0].Id=="ji_yeon_park" ? 0 : 2;
    if (Frame==0)
    {
        M.LocalTeams=true;
        M.Gain(I);
        const V2 Forward=I ? V2(-1,0) : V2(1,0);
        const V2 At=Handle ? V2(-1,0) : M.Rim(I/2)-Forward*2.8;
        M.A[I].P=M.Ball=At;
        M.A[I^1].P=At+V2(0,3.8);
        M.A[I^2].P=At+Forward*.92+V2(0,-.38);
        M.A[I^3].P=At+Forward*1.4+V2(0,1.6);
        for (int J=0;J<4;++J)
        {
            M.Cpu[J]=false;
            M.A[J].Face=J/2==I/2 ? Forward : (At-M.A[J].P).GetSafeNormal();
        }
        M.A[I].Meter=M.Data[I].UltimateCost;
    }
    // Follow the spill with ordinary movement. Recovery is decided by Travel.
    if (Handle)
        M.Script[2].Move=M.Phase==EPlay::Loose ? (M.Ball-M.A[2].P).GetSafeNormal() : V2::ZeroVector;
    if (Frame==24)
    {
        if (Handle) M.StartCross(I,V2(0,1),false);
        else M.Script[I].Ultimate=true;
    }
    else M.Script[I].Ultimate=false;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtFeedbackTest,"T3.HUD.CourtFeedback",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCourtFeedbackTest::RunTest(const FString&)
{
    using namespace CourtFeedback;
    // Include the entire 256px tile at peak pop, not just the 210px ring.
    constexpr float Radius=128*1.4f*ClockScale/1.2f;
    TestTrue(TEXT("No overlap at full pop"),ClockX+Radius<WarningX-Width/2);
    TestTrue(TEXT("Full pop below the scoreboard"),ClockY-Radius>102);
    TestTrue(TEXT("Warning inside card gap"),WarningX+Width/2<1152 && WarningY-Height/2>102);
    TestTrue(TEXT("Tag clear of card"),ClockX-114*ClockScale/1.2f>448);
    FFumble Loss[4];
    Loss[0].Update(1,0);
    Loss[0].Update(1,.15f);
    TestTrue(TEXT("Rooftop recovery does not move the marker"),Loss[0].Remaining>1.2f && !Loss[3].Remaining);
    Loss[0].Update(1,1.06f);
    TestTrue(TEXT("Readable past 1.2 seconds"),Loss[0].Remaining>0);
    Loss[0].Update(1,.2f);
    TestEqual(TEXT("Recovery cannot retrigger"),Loss[0].Remaining,0.f);
    Loss[0].Update(2,.01f);
    TestEqual(TEXT("New loss restarts hold"),Loss[0].Remaining,FFumble::Hold);
    Loss[0].Update(0,.01f);
    TestEqual(TEXT("Reset clears loss"),Loss[0].Remaining,0.f);
    return true;
}
#endif
