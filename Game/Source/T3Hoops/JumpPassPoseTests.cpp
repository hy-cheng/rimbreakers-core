#include "JumpPassView.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "RimStride.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJumpPassPoseTest,"T3.Stride.JumpPass",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FJumpPassPoseTest::RunTest(const FString&)
{
    if (!TestNotNull(TEXT("Pose world"),GWorld.GetReference())) return false;
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    auto& P=M.A[0];
    P.Face={1,0};
    const float Release=M.JumpPassReleaseS();
    for (const FString& Bind:{FString(TEXT("Guard")),FString(TEXT("Forward"))})
    {
        P.ForwardRig=Bind==TEXT("Forward");
        const FString Folder=TEXT("/Game/Hoops/")+Bind;
        const FString Base=TEXT("SK_Base_")+Bind;
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*(Folder/Base+TEXT(".")+Base));
        auto* Take=LoadObject<UAnimSequence>(nullptr,*(Folder/TEXT("TimingV2/A12_PassReset.A12_PassReset")));
        auto* Legs=LoadObject<UAnimSequence>(nullptr,*(Folder/TEXT("OB_Rim_Running.OB_Rim_Running")));
        if (!TestNotNull(*Base,Mesh) || !TestNotNull(TEXT("K029"),Take) || !TestNotNull(TEXT("K173"),Legs))
            return false;
        TestTrue(TEXT("Both source windows on this skeleton"),Take->GetSkeleton()==Mesh->GetSkeleton() &&
            Legs->GetSkeleton()==Mesh->GetSkeleton() && Take->GetPlayLength()>=.799f && Legs->GetPlayLength()>=1.499f);
        for (bool Left:{false,true})
        {
            P.JumpPassLeft=Left;
            P.JumpPassLandS=.5f;
            FVector Palms[2];
            for (int Side=0; Side<2; ++Side)
            {
                P.JumpPassDir=P.Face.GetRotated(Side ? 45. : -45.);
                P.JumpPassAge=Release;
                const auto At=JumpPassView::Sample(P,Release,M.PassFacing.ChestDeg);
                TestTrue(TEXT("Frame nine release"),FMath::IsNearlyEqual(At.PassS*30,9.f) && At.AirWeight==1);
                TestEqual(TEXT("Delivering palm"),At.Socket(),Left ? FName("ball_socket_l") : FName("ball_socket_r"));
                TestTrue(TEXT("Turn to residual angle"),Side ? At.Look>0 : At.Look<0);
                auto* Body=NewObject<USkeletalMeshComponent>();
                Body->SetSkeletalMesh(Mesh);
                Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
                Body->RegisterComponentWithWorld(GWorld);
                Body->SetAnimation(Take);
                Body->SetPlayRate(0);
                Body->SetPosition(At.PassS,false);
                URimStride::Drive(Body,M,0,1.f/60,Folder,{});
                Body->TickAnimation(0,false);
                Body->RefreshBoneTransforms();
                TestTrue(TEXT("Receiver-facing palm socket"),Body->DoesSocketExist(At.Socket()));
                Palms[Side]=Body->GetSocketLocation(At.Socket());
                Body->UnregisterComponent();
            }
            TestTrue(TEXT("Direction affects evaluated palm"),FVector::Dist(Palms[0],Palms[1])>1.);
            for (float Land:{.08f,.25f,.50f})
            {
                P.JumpPassLandS=Land;
                P.JumpPassAge=Land;
                TestEqual(TEXT("Leg layer ends on touchdown"),JumpPassView::Sample(P,Release,M.PassFacing.ChestDeg).AirWeight,0.f);
            }
            P.JumpPassAge=JumpPassView::EndS;
            const auto End=JumpPassView::Sample(P,Release,M.PassFacing.ChestDeg);
            TestTrue(TEXT("Return to stance"),End.Look==0 && FMath::IsNearlyEqual(End.PassS*30,24.f));
        }
    }
    return true;
}
#endif
