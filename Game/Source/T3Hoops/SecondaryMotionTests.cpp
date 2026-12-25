#include "SecondaryMotion.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "RimStride.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSecondaryMotionTest,"T3.Animation.Secondary",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSecondaryMotionTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    auto Check=[&](int I,FName Base,FName Expected,bool Gathering=false)
    {
        const auto Cue=SecondaryMotion::Select(M,I,Base,Gathering);
        TestEqual(*Base.ToString(),Cue.Clip,Expected);
        if (Expected.IsNone()) return;
        TestTrue(TEXT("Partial pose blend"),Cue.Weight>0 && Cue.Weight<=1);
        for (const auto* Bind:{TEXT("Guard"),TEXT("Forward")})
        {
            const FString Path=FString(TEXT("/Game/Hoops/"))+Bind+TEXT("/TimingV2/")+Expected.ToString();
            const auto* Asset=LoadObject<UAnimSequence>(nullptr,*(Path+TEXT(".")+Expected.ToString()));
            if (TestNotNull(*Path,Asset))
                TestTrue(*Path,Cue.Frame>=0 && Cue.Frame<=Asset->GetPlayLength()*30+.01f);
        }
    };
    M.Phase=EPlay::Pass;
    M.PassReceiver=1;
    M.Origin={0,0};
    M.Goal={4,0};
    M.Elapsed=.15f;
    M.Duration=.34f;
    auto& Shooter=M.A[0];
    Shooter.Pose="Pass_Chest";
    Shooter.PoseTime=M.T.Recovery-M.Elapsed;
    M.A[1].Velocity={2,1};
    Check(0,"OB_Pass_Chest","A12_PassReset");
    Check(1,"Run","A12_HopCatch");
    M.Elapsed=.31f;
    Check(1,"OB_Catch_Move",NAME_None);
    M.BounceFlight=true;
    Check(0,"OB_Pass_Chest",NAME_None);
    M.BounceFlight=false;
    M.Phase=EPlay::Shot;
    M.Duration=.82f;
    M.Elapsed=.05f;
    Check(0,"OB_Three",NAME_None);
    M.Elapsed=.36f;
    Check(0,"OB_Three","A12_WristHold");
    M.Contested=true;
    M.Elapsed=.60f;
    Check(0,"OB_Pull_Up","A12_RimSway");
    M.Made=!M.Made;
    Check(0,"OB_Pull_Up","A12_RimSway");
    auto& Defender=M.A[3];
    Defender.NormalJump=true;
    Defender.Air=M.AirTime(Defender)*.6f;
    Defender.P={.7,.1};
    M.BlockClose[3]=.30f;
    Check(3,"Block","A12_FlyBy");
    M.PendingBlock.Player=3;
    Check(3,"Block",NAME_None);
    M.PendingBlock={};
    Defender.Response.Clip="A21_ChaseContest";
    Check(3,"Block",NAME_None);
    M.Phase=EPlay::Loose;
    M.RimHit=true;
    M.Elapsed=.21f;
    M.Duration=.68f;
    M.Z=3;
    Shooter.Pose="Frustrated_Miss";
    Shooter.PoseTime=.7f;
    Shooter.Velocity={};
    Check(0,Shooter.Pose,"A12_MissStep");
    M.Reserved=-1;
    M.Elapsed=.59f;
    M.Z=.81f;
    M.Ball={0,0};
    for (int I:M.Players()) M.A[I].P={4,0};
    M.A[1].P={1,0};
    Check(1,"Run","A12_ReturnPickup");
    M.A[5].P={0,1};
    Check(1,"Run",NAME_None);
    M.Phase=EPlay::Carry;
    M.Owner=1;
    M.A[1].Pose="Rebound_Catch";
    M.A[1].PoseTime=.3f;
    M.A[1].Caught=.2f;
    Check(1,"OB_Rebound",NAME_None);
    Check(1,"OB_Rebound","A12_ReturnPickup",true);
    M.Put=true;
    Check(1,"OB_Rebound",NAME_None,true);
    return true;
}

// Normal matches may never generate a clean low return or an unanswered
// late jump. Compare evaluated wrists at the same input pose and clock.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSecondaryPlaybackTest,"T3.Animation.SecondaryPlayback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSecondaryPlaybackTest::RunTest(const FString&)
{
    if (!TestNotNull(TEXT("Animation world"),GWorld.GetReference())) return false;
    for (const FString& Bind:{FString(TEXT("Guard")),FString(TEXT("Forward"))})
    {
        const FString Folder=TEXT("/Game/Hoops/")+Bind;
        const FString Base=TEXT("SK_Base_")+Bind;
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*(Folder/Base+TEXT(".")+Base));
        if (!TestNotNull(*Base,Mesh)) return false;
        for (bool FlyBy:{false,true})
        {
            const FString Take=FlyBy ? TEXT("Block") : TEXT("Run");
            auto* Seq=LoadObject<UAnimSequence>(nullptr,*(Folder/Take+TEXT(".")+Take));
            if (!TestNotNull(*Take,Seq)) return false;
            FMatch M;
            M.Start(-1,119,nullptr,180,false,FString(),3);
            M.Gain(0);
            M.Origin=M.Ball={0,0};
            for (int I:M.Players()) M.A[I].P={4,0};
            auto& P=M.A[3];
            P.P={.8,.1};
            P.ForwardRig=Bind==TEXT("Forward");
            M.Phase=FlyBy ? EPlay::Shot : EPlay::Loose;
            M.RimHit=!FlyBy;
            M.Z=.94f;
            M.Duration=FlyBy ? .82f : .68f;
            M.Elapsed=FlyBy ? .25f : .61f;
            P.NormalJump=FlyBy;
            P.Air=FlyBy ? M.AirTime(P)*.4f : 0;
            FVector Hands[2][2];
            for (int Active=0; Active<2; ++Active)
            {
                if (FlyBy) M.BlockClose[3]=Active ? .20f : .30f;
                else M.Reserved=Active ? -1 : 2;
                auto* Body=NewObject<USkeletalMeshComponent>();
                Body->SetSkeletalMesh(Mesh);
                Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
                Body->RegisterComponentWithWorld(GWorld);
                Body->SetAnimation(Seq);
                Body->SetPlayRate(0);
                Body->SetPosition(.25f,false);
                URimStride::Drive(Body,M,3,1.f/60,Folder,{});
                Body->TickAnimation(0,false);
                Body->RefreshBoneTransforms();
                Hands[Active][0]=Body->GetSocketLocation("hand_l");
                Hands[Active][1]=Body->GetSocketLocation("hand_r");
                Body->UnregisterComponent();
            }
            const double Cm=FMath::Max(FVector::Dist(Hands[0][0],Hands[1][0]),FVector::Dist(Hands[0][1],Hands[1][1]));
            AddInfo(FString::Printf(TEXT("%s %s wrist delta %.2f cm"),*Bind,*Take,Cm));
            TestTrue(TEXT("Layer reached the rendered pose"),Cm>1.);
        }
    }
    return true;
}
#endif
