#include "PostMotion.h"
#include "CarryBounce.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPostMotionTest,"T3.Stride.PostMotion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPostMotionTest::RunTest(const FString&)
{
    using namespace PostMotion;
    for (const TCHAR* Rig:{TEXT("Guard"),TEXT("Forward")})
        for (const TCHAR* Key:PostMotion::Assets)
        {
            const FString Path=FString::Printf(TEXT("/Game/Hoops/%s/%s.%s"),Rig,Key,Key);
            const auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
            if (TestNotNull(*Path,Seq))
                TestTrue(TEXT("Locked donor"),Seq->bForceRootLock && Seq->GetPlayLength()>.5);
        }
    const FName Names[]={"camille_laurent","freya_lindqvist","tala_dizon","mina_takahashi","amara_okafor","sina_taufa"};
    for (bool Left:{false,true})
    {
        FMatch M;
        M.Start(-1,119,Names,0,false,FString(),3);
        M.Gain(0);
        M.Live=2;
        auto& P=M.A[0];
        P.P=M.Rim(0)-V2(1.5,0);
        P.Left=Left;
        P.Post.Active=true;
        FCommands C;
        C.Post=C.Shoot=true;
        C.ContextFamily=SigMoves::EFamily::ShoulderBump;
        M.PostUp(0,C,1.f/60);
        TestTrue(TEXT("Keep ordinary shot"),P.Post.Hook && !P.Hook && P.Finish==EFinish::Lay);
        P.Post.Age=M.PostRules.HookS;
        const auto Hit=PostMotion::Select(M,0,"TT_K17_B09");
        TestTrue(TEXT("Bump release"),Hit.Clip=="OB_Post_Bump" && Hit.Frame==34 && Hit.Weight==1 && Hit.Mirror==Left);
        TestTrue(TEXT("Yield to reaction"),PostMotion::Select(M,0,"Frustrated_Miss").Clip.IsNone());
        M.PostUp(0,{},1.f/60);
        const auto End=PostMotion::Select(M,0,"Hook_Left");
        TestTrue(TEXT("Release join"),M.Phase==EPlay::Shot && End.Clip==Hit.Clip && End.Frame==Hit.Frame);
        M.BlockedAttempt=true;
        TestTrue(TEXT("Block wins"),PostMotion::Select(M,0,"Hook_Left").Clip.IsNone());
        P.Cancel();
        TestTrue(TEXT("No stale choice"),P.Post.Style==EStyle::Base);
    }
    {
        FMatch M;
        M.Start(-1,119,Names,0,false,FString(),3);
        M.Gain(0);
        auto& P=M.A[0];
        P.P=M.Rim(0)-V2(1.5,0);
        FCommands C;
        C.Post=C.Shoot=true;
        C.ContextFamily=SigMoves::EFamily::PowerDribble;
        M.PostUp(0,C,1.f/60);
        P.Post.Age=.25f*M.PostRules.HookS;
        const auto Floor=PostMotion::Select(M,0,"TT_K17_B09");
        // F8 wraps phase one to zero. Check the rendered ball center at the floor.
        CarryBounce::FBeat Beat;
        Beat.Phase=FMath::Frac(Floor.Bounce);
        const FVector Palm(0,0,110);
        TestTrue(TEXT("Power floor before pickup"),Floor.Clip=="OB_Post_Pound" && Floor.Frame==8 && Floor.Bounce>=0 &&
            Floor.PowerBlend==0 && FMath::IsNearlyEqual(Beat.Center(Palm,Palm).Z,CarryBounce::RadiusCm,.001));
        P.Post.Age=.4f*M.PostRules.HookS;
        const auto Catch=PostMotion::Select(M,0,"Hook_Left");
        TestTrue(TEXT("Pound regather"),FMath::IsNearlyEqual(Catch.Frame,14.f,.001f) && Catch.Bounce<0);
        P.Post.Age=M.PostRules.HookS;
        const auto Release=PostMotion::Select(M,0,"Hook_Left");
        TestTrue(TEXT("Power lay release"),Release.PowerBlend==1 && Release.PowerFrame==23 && Release.Bounce<0);
    }
    {
        FMatch M;
        M.Start(-1,119,Names,0,false,FString(),3);
        M.Gain(0);
        auto& P=M.A[0];
        P.P=M.Rim(0)-V2(1.5,0);
        M.StartLay(0,"OB_Finger_Roll",false);
        P.Post.Style=EStyle::Under;
        P.LayContest=ContestedLayup::ETake::Base;
        P.Lay=UE_SMALL_NUMBER;
        const auto Start=PostMotion::Select(M,0,P.LayTake);
        TestTrue(TEXT("Continue the same take at the sell apex"),Start.Clip=="OB_Post_Under" &&
            FMath::IsNearlyEqual(Start.Frame,27.f,.001f));
        P.Lay=M.MoveTiming(P.MoveClip).LaneOpenS;
        const auto Lift=PostMotion::Select(M,0,P.LayTake);
        TestTrue(TEXT("Step under at lift"),Lift.Clip=="OB_Post_Under" && Lift.Frame==48);
        P.Lay=M.MoveTiming(P.MoveClip).LayTime;
        TestTrue(TEXT("Under release"),PostMotion::Select(M,0,P.LayTake).Frame==57);
        P.LayContest=ContestedLayup::ETake::Hang;
        TestTrue(TEXT("Graded response in flight"),PostMotion::Select(M,0,P.LayTake).Weight==0);
        M.StartLay(0,"OB_Finger_Roll",true);
        TestTrue(TEXT("Next lay clears under"),P.Post.Style==EStyle::Base);
    }
    for (int Sign:{-1,1})
    {
        FMatch M;
        M.Start(-1,119,Names,0,false,FString(),3);
        M.Gain(0);
        M.Live=2;
        auto& P=M.A[0];
        const V2 In=V2(1,.5).GetSafeNormal();
        P.P=M.Rim(0)-In*2.;
        P.Face=-In;
        P.Post.Active=P.Post.Armed=true;
        FCommands C;
        C.Post=true;
        C.Move=In.GetRotated(Sign*90.);
        M.PostUp(0,C,1.f/60);
        TestTrue(TEXT("Spin active"),P.CrossAge>0);
        P.CrossAge=.5f*M.MoveTiming(P.MoveClip).BreakResolveS;
        const auto Cut=PostMotion::Select(M,0,P.MoveClip);
        TestTrue(TEXT("Traced gather at break midpoint"),FMath::IsNearlyEqual(Cut.Frame,Sign<0 ? 42.f : 23.f,.001f));
        TestEqual(TEXT("Court-side spin"),Cut.Clip,FName(Sign<0 ? "OB_Post_Baseline" : "OB_Post_Middle"));
    }
    {
        FMatch M;
        M.Start(-1,119,Names,0,false,FString(),3);
        M.Gain(0);
        auto& P=M.A[0];
        P.P=M.Rim(0)-V2(2.,0);
        P.Post.Active=true;
        P.Post.Age=.4f;
        const auto Back=PostMotion::Select(M,0,"Dribble_Idle");
        TestTrue(TEXT("Backdown floor"),Back.Clip=="OB_Post_Back" && Back.Bounce==0);
        P.Post={};
        M.PumpFake(0,false);
        P.PoseTime*=.5f;
        const auto Sell=PostMotion::Select(M,0,"OB_Pump_Fake");
        TestTrue(TEXT("Post sell"),Sell.Clip=="OB_Post_Under" && FMath::IsNearlyEqual(Sell.Frame,21.f));
        P.Cancel();
        P.P=V2::ZeroVector;
        M.PumpFake(0,false);
        TestTrue(TEXT("Keep perimeter pump"),PostMotion::Select(M,0,"OB_Pump_Fake").Clip.IsNone());
    }
    for (int Sign:{-1,1})
    {
        FMatch M;
        M.Start(-1,119,Names,0,false,FString(),3);
        M.Gain(0);
        auto& P=M.A[0];
        P.P=M.Rim(0)-V2(2.,0);
        P.Face=V2(-1,0);
        P.Post.Active=P.Post.Armed=true;
        FCommands C;
        C.Post=true;
        C.Move=V2(1,.1*Sign);
        M.PostUp(0,C,1.f/60);
        P.Post.Age=M.PostRules.DropS*.5f;
        const auto Drop=PostMotion::Select(M,0,"TT_K17_B08");
        TestEqual(TEXT("Independent drop"),Drop.Clip,FName(Sign<0 ? "OB_Post_DropL" : "OB_Post_DropR"));
        TestTrue(TEXT("No mirror alias"),!Drop.Mirror && Drop.Weight==1);
    }
    return true;
}
#endif
