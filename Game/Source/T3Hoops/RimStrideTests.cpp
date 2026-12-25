#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "OffBallStride.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOffBallFootwork,"T3.Stride.OffBall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOffBallFootwork::RunTest(const FString&)
{
    TestEqual(TEXT("shortest arc across wrap"),OffBall::TurnToward(179,-170,4),-177.f);
    TestEqual(TEXT("tracking cap"),OffBall::TurnToward(50,-60,5),45.f);
    for (int Hz : {30,60,120})
    {
        const float Dt=1.f/Hz;
        float Offset=OffBall::TrackChest(0,0,179,Dt,true);
        TestEqual(TEXT("Rear seam does not flip the shoulders"),
            OffBall::TrackChest(Offset,0,-179,Dt,false),53.f);
        for (int Frame=0;Frame<Hz/2;++Frame)
        {
            const float Next=OffBall::TrackChest(Offset,0,-150,Dt,false);
            TestTrue(TEXT("Shoulders turn through center at the tracking rate"),
                Next<=Offset && Offset-Next<=385.f*Dt+.001f);
            Offset=Next;
        }
        TestEqual(TEXT("Can still track the other side"),Offset,-53.f);
        TestEqual(TEXT("Fresh facing ignores prior role"),
            OffBall::TrackChest(Offset,179,-171,Dt,true),10.f);
    }
    for (int I=0; I<=120; ++I)
    {
        const float Speed=I*.1f;
        const auto Side=OffBall::Gait(Speed,true,false,0);
        const auto Back=OffBall::Gait(Speed,false,true,0);
        const auto Run=OffBall::Gait(Speed,false,false,0);
        const auto Chop=OffBall::Gait(Speed,false,false,1);
        TestTrue(TEXT("inside foot stays outboard"),Side.Width-.5f*Side.Cycle*Side.Contact>=9.99f);
        TestTrue(TEXT("backpedal reach"),Back.Cycle*Back.Contact<=42.01f);
        TestTrue(TEXT("chop increases cadence"),Chop.Cycle<Run.Cycle);
        TestTrue(TEXT("sprint support span"),Run.Cycle*Run.Contact<=60.01f);
        TestTrue(TEXT("support sampled at 60Hz"),Run.Cycle*Run.Contact>100*Speed/60);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrideCadenceTest,"T3.Stride.Cadence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStrideCadenceTest::RunTest(const FString&)
{
    struct FBand { float Speed, Low, High, Short, Long; };
    const FBand Bands[]={{1.5f,1.6f,2.2f,136,188},{4,2.8f,3.4f,235,286},{7,3.5f,4.1f,341,400}};
    for (const auto& Band:Bands)
        for (float Style:{-2.f,0.f,2.f})
            for (int Direction=0;Direction<3;++Direction)
                for (float Chop:{0.f,1.f})
                {
                    const auto Step=OffBall::Gait(Band.Speed,Direction==1,Direction==2,Chop,1.f,Style);
                    const float Cadence=120*OffBall::Advance(0,Band.Speed/60,Step.Cycle,1.f/60);
                    TestTrue(TEXT("reference steps/s"),Cadence>=Band.Low-.001f && Cadence<=Band.High+.001f);
                    TestTrue(TEXT("full stride cm"),Step.Cycle>=Band.Short && Step.Cycle<=Band.Long);
                }
    // Seed 119, live f366. The left foot is a tenth of a stride from
    // the next low. Waiting for the right would miss the first contact.
    float Launch=.279f;
    const float Offset=OffBall::NearestPlant(Launch,.888f);
    TestEqual(TEXT("acquire nearer foot"),Offset,.5f);
    int PlantFrame=0;
    for (int Frame=367;Frame<=380;++Frame)
    {
        const float Old=Launch;
        const float Beat=FMath::Frac(.8665f+(Frame-366)*.0236f);
        Launch=OffBall::Synchronize(Old,Old+.024f,FMath::Frac(Beat+Offset),1.f/60);
        if (Old<.5f && Launch>=.5f) PlantFrame=Frame;
    }
    TestTrue(TEXT("first floor within 67 ms"),FMath::Abs(PlantFrame-372)<=4);
    float Phase=.45f;
    for (int Frame=1;Frame<=180;++Frame)
    {
        const float Beat=FMath::Frac(Frame*1.875f/60);
        const float Next=OffBall::Synchronize(Phase,FMath::Frac(Phase+1.875f/60),Beat,1.f/60);
        const float Steps=120*FMath::Frac(1.f+Next-Phase);
        TestTrue(TEXT("no reverse or rushed catch-up"),Steps>0 && Steps<=4.101f);
        Phase=Next;
    }
    TestTrue(TEXT("floor at right plant"),FMath::Abs(Phase-.625f)<.001f);
    TestEqual(TEXT("no idle cycling"),OffBall::Advance(.3f,0,100,.016f),.3f);
    TestTrue(TEXT("warp cannot race the clip"),OffBall::Advance(0,.9f,72,1.f/60)<=2.051f/60);
    TestTrue(TEXT("drive over toes"),OffBall::Pitch(4,25)>=25);
    TestTrue(TEXT("rise on braking"),OffBall::Pitch(4,-25)<=12);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrideSupportTest,"T3.Stride.Support",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStrideSupportTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,73);
    M.Gain(0);
    M.A[1]=FHooper{};
    for (FName Name : TArray<FName>{"Run","Sprint_Turbo","Idle_Ready","OB_Cut_L","OB_Cut_R",
                                  "CallForBall","OB_Box_Out","OB_Screen"})
    {
        const OffBall::FSupport Action(Name);
        TestTrue(TEXT("grounded support"),Action.Active(M,1));
        TestFalse(TEXT("handler stays on its own timeline"),Action.Active(M,0));
        TestFalse(TEXT("other team excluded"),Action.Active(M,2));
    }
    for (FName Name : TArray<FName>{"OB_Pass_Chest","OB_Catch_Move","OB_Catch_Set","OB_Pull_Up",
                                  "Dunk_Tomahawk","Block","Dribble_Run","Power_Crowd_Hammer"})
        TestFalse(TEXT("socket and action takes excluded"),OffBall::FSupport(Name).Active(M,1));
    const OffBall::FSupport Run("Run");
    for (ERoute Route : {ERoute::Backdoor,ERoute::Flash,ERoute::Roll,ERoute::Crash})
        TestTrue(TEXT("attack route opens the hips"),Run.Drives(Route));
    TestFalse(TEXT("relocate stays square at low speed"),Run.Drives(ERoute::Pop));
    M.A[1].Air=.1f;
    TestFalse(TEXT("air"),Run.Active(M,1));
    M.A[1].Air=0;
    M.PosterLocked=true;
    TestFalse(TEXT("paired finish"),Run.Active(M,1));
    M.PosterLocked=false;
    M.Ultimate=true;
    TestFalse(TEXT("ultimate"),Run.Active(M,1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrideResponse,"T3.Stride.Response",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStrideResponse::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (bool Candidate : {false,true})
    {
        FMatch M;
        M.Start(-1,119);
        M.Gain(0);
        M.Live=5;
        auto& S=M.T.SharedReference;
        S.MovementDampingPerS=Candidate?32.f:18.f;
        S.MovementSmallDeltaMps=.12f;
        auto Settle=[&](double From, double To)
        {
            V2 V(From,0);
            double Distance=0;
            for (int32 N=1; N<=60; ++N)
            {
                S.MovementAccelMps2=!Candidate?90.f : To==0 || V.X*To<0 ? 120.f :
                    FMath::Abs(To)<FMath::Abs(V.X) ? 105.f : 110.f;
                V=M.Motor(0,V,V2(To,0),Dt);
                Distance+=V.X*Dt;
                if (FMath::Abs(V.X-To)<1.e-6)
                {
                    UE_LOG(LogTemp,Display,TEXT("STRIDE_MOTOR candidate=%d %.3f to %.3f ticks=%d distance=%.3f"),
                        int32(Candidate),From,To,N,Distance);
                    return N;
                }
            }
            return 0;
        };
        for (double Run : {6.34,6.70})
        {
            const double Turbo=Run*1.30;
            TestTrue(TEXT("run settles"),Settle(0,Run)>0);
            TestTrue(TEXT("turbo settles"),Settle(0,Turbo)>0);
            TestTrue(TEXT("downshift settles"),Settle(Turbo,Run)>0);
            TestTrue(TEXT("stop settles"),Settle(Run,0)>0);
            TestTrue(TEXT("turbo stop settles"),Settle(Turbo,0)>0);
            TestTrue(TEXT("reversal settles"),Settle(Run,-Run)>0);
        }
        M.T.Jump=Candidate?.50f:.65f;
        M.T.JumpSpeed=Candidate?2.50f:3.f;
        M.A[1]=FHooper{};
        FCommands C;
        C.Move=V2(1,0);
        C.Jump=true;
        M.Act(1,C,Dt);
        TestTrue(TEXT("ordinary takeoff"),M.A[1].Air>0);
        C.Jump=false;
        C.Move=V2(-1,0);
        int32 Ticks=1, High=0;
        while (M.A[1].Air>0 && Ticks<60)
        {
            const float U=M.A[1].Air/M.T.Jump;
            // Preview the proposed curve on the live Act clock, independent of Height.
            const float Z=Candidate?4*U*(1-U):FMath::Sin(PI*U);
            High+=int32(Z>=.95f);
            M.Act(1,C,Dt);
            ++Ticks;
        }
        UE_LOG(LogTemp,Display,TEXT("STRIDE_AIR candidate=%d ticks=%d high=%d travel=%.3f"),
            int32(Candidate),Ticks,High,M.A[1].P.X);
        TestEqual(TEXT("flight ticks"),Ticks,Candidate?30:39);
        TestTrue(TEXT("opposing input does not redirect a jump"),M.A[1].P.X>0);
    }
    return true;
}
#endif
