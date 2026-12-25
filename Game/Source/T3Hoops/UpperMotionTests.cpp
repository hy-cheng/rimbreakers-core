#include "UpperMotion.inl"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpperMotionTest,"T3.Stride.OpticalUpper",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUpperMotionTest::RunTest(const FString&)
{
    const FName Names[]={"camille_laurent","freya_lindqvist","tala_dizon","mina_takahashi","amara_okafor","sina_taufa"};
    FMatch M;
    M.Start(-1,119,Names,0,false,FString(),3);
    M.Gain(0);
    for (FName Clip : TArray<FName>{"OB_Pass_Chest","OB_Pass_Bounce","OB_Pass_Lob","OB_Pass_Baseball",
        "OB_Pass_Whip","OB_Catch_Set","OB_Catch_Move","OB_Catch_Shoot","OB_Three","OB_Pull_Up",
        "OB_Fadeaway","OB_Rebound","TT_Jab_L","TT_Jab_R","TT_Hold","TT_Pump","Swipe","TT_Go_L","TT_Go_R","Pass_Intercept","HandUp_Contest","Steal_Lunge"})
    {
        auto Take=UpperMotion::Select(M,0,Clip,.5f,{});
        if (!TestTrue(*Clip.ToString(),Take.Track!=nullptr)) continue;
        for (int K=0;K<=48;++K)
        {
            Take.Time=K/48.f;
            for (int J=0;J<4;++J)
                TestTrue(TEXT("Valid optical direction"),Take.Direction(J/2,J%2).IsNormalized());
        }
    }
    M.A[0].Throw.Span=.2f;
    M.A[0].Throw.Left=.1f;
    TestEqual(TEXT("Throw follows windup"),UpperMotion::Select(M,0,"OB_Pass_Chest",0,{}).Time,.25f);
    PostMotion::FTake Back;
    Back.Clip="OB_Post_Back";
    Back.Bounce=.5f;
    TestTrue(TEXT("Post follows bounce"),UpperMotion::Select(M,0,"Dribble_Run",0,Back).Track==UpperMotion::Back);
    for (int Side=0;Side<2;++Side)
    {
        FVector Pole;
        const auto Low=UpperMotion::Dribble({UpperMotion::Drive,0},Side,36,Pole);
        const auto Top=UpperMotion::Dribble({UpperMotion::Drive,.5f},Side,36,Pole);
        TestTrue(TEXT("Dribble seam"),Low.Equals(UpperMotion::Dribble({UpperMotion::Drive,1},Side,36,Pole)));
        TestTrue(TEXT("Hand drives down"),Top.Z-Low.Z>15 && FMath::Abs(Top.X)==36);
    }
    for (int Hz:{30,60,120})
    {
        const float Dt=1.f/Hz;
        UpperMotion::FCycleMix Mix;
        Mix.Advance(UpperMotion::Drive,Dt);
        for (auto Track:UpperMotion::Cycles)
        {
            FVector Pole;
            const int Side=Track==UpperMotion::LeftDrive;
            const auto Floor=UpperMotion::Dribble({Track,0},Side,36,Pole);
            TestTrue(TEXT("All bounce seams match"),Floor.Equals(UpperMotion::Dribble({Track,1},Side,36,Pole)));
            if (Mix.Target==Track) continue;
            const FVector Before=Mix.Sample(.25f,Side,36,Pole);
            const FVector After=UpperMotion::Dribble({Track,.25f},Side,36,Pole);
            for (int Frame=1;Frame<=FMath::CeilToInt(.18f*Hz);++Frame)
            {
                Mix.Advance(Track,Dt);
                const float Weight=FMath::SmoothStep(0.f,.18f,Frame*Dt);
                TestTrue(TEXT("Same-phase 180 ms fade"),Mix.Sample(.25f,Side,36,Pole).Equals(
                    FMath::Lerp(Before,After,Weight),.001));
            }
        }
    }
    UpperMotion::FDribbleStyle Style;
    Style.Step(.016f,true,false,false,3,4,false,false);
    Style.Step(.016f,false,false,false,0,4,false,true);
    TestFalse(TEXT("Ordinary shot keeps jumper"),Style.PullUp);
    Style.Step(.016f,true,true,false,3,4,false,false);
    Style.Step(.016f,true,false,false,3,4,false,false);
    for (int N=1;N<=12;++N)
    {
        Style.Step(1.f/60,false,false,false,0,4,false,true);
        UpperMotion::FTake Shot{UpperMotion::Jump,.3f,false,true};
        Style.GatherShot(Shot,N/60.f);
        TestTrue(TEXT("Two-hand gather fades in on the hold clock"),Shot.Track==UpperMotion::CrossGather &&
            FMath::IsNearlyEqual(Shot.GatherBlend,FMath::SmoothStep(0.f,.18f,N/60.f)));
    }
    M.PosterLocked=true;
    TestFalse(TEXT("Poster owns pose"),UpperMotion::Select(M,0,"OB_Three",0,{}).Track!=nullptr);
    M.PosterLocked=false;
    M.Ultimate=true;
    TestFalse(TEXT("Ultimate owns pose"),UpperMotion::Select(M,0,"TT_Hold",0,{}).Track!=nullptr);
    return true;
}
#endif
