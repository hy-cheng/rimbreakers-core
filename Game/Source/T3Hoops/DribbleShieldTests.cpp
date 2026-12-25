#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "RimStride.h"
#include "UpperMotion.inl"

bool DribbleHeightHealthy(USkeletalMeshComponent* Body,double Standing);

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDribbleShieldTest,"T3.Stride.DribbleShield",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDribbleShieldTest::RunTest(const FString&)
{
    if (!TestNotNull(TEXT("Pose world"),GWorld.GetReference())) return false;
    const FName CastNames[]={"nour_el_sayed","mina_takahashi","val_kovacs","dani_reyes","amara_okafor","sina_taufa"};
    constexpr float Dt=1.f/60;
    for (const FString& Rig:{FString(TEXT("Guard")),FString(TEXT("Forward"))})
    {
        FMatch M;
        M.Start(-1,97,CastNames,0,false,FString(),3);
        M.Gain(0);
        M.Dribbling=true;
        auto& P=M.A[0];
        P.ForwardRig=Rig==TEXT("Forward");
        P.Face={1,0};
        P.Left=false;
        M.DribbleBeat.From=M.DribbleBeat.To=false;
        const FString Folder=TEXT("/Game/Hoops/")+Rig;
        const FString Base=TEXT("SK_Base_")+Rig;
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*(Folder/Base+TEXT(".")+Base));
        auto Load=[&](FString Path,FString Name)
        {
            return LoadObject<UAnimSequence>(nullptr,*(Path/Name+TEXT(".")+Name));
        };
        auto* Idle=Load(Folder,TEXT("Dribble_Idle"));
        auto* Run=Load(Folder,TEXT("Dribble_Run"));
        auto* Cross=Load(Folder/TEXT("TimingV2"),TEXT("OB_DoubleCross_L"));
        auto* Shot=Load(Folder,TEXT("OB_Pull_Up"));
        if (!TestNotNull(TEXT("Pull up"),Shot) || !TestNotNull(*Rig,Mesh) || !TestNotNull(TEXT("Idle"),Idle) ||
            !TestNotNull(TEXT("Run"),Run) || !TestNotNull(TEXT("Double cross"),Cross)) return false;
        auto* Body=NewObject<USkeletalMeshComponent>();
        Body->SetSkeletalMesh(Mesh);
        Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        Body->RegisterComponentWithWorld(GWorld);
        double Peak=-1000,PeakElbow=-1000,Gap=0;
        TArray<UpperMotion::FTrack> Seen;
        int Samples=0,Switches=0,HeightFaults=0,ApexSamples=0;
        // This unscaled test mesh is registered at the world origin.
        const auto& Ref=Mesh->GetRefSkeleton();
        FVector Standing=FVector::ZeroVector;
        for (int J=Ref.FindBoneIndex("pelvis");J!=INDEX_NONE;J=Ref.GetParentIndex(J))
            Standing=Ref.GetRefBonePose()[J].TransformPosition(Standing);
        TestTrue(TEXT("Valid standing reference"),Standing.Z>0);
        for (float Speed:{0.f,1.2f,3.8f,7.f,-1.f})
        {
            const bool Named=Speed<0;
            if (!Named)
            {
                M.DribbleBeat={.5f,false,false};
                P.Left=false;
            }
            auto* Clip=Named ? Cross : Speed==0 ? Idle : Run;
            Body->SetAnimation(Clip);
            Body->SetPlayRate(0);
            if (Named)
            {
                M.HandleBeat.Clip=Clip->GetFName();
                M.HandleBeat.Row=HandleRhythm::Find(M.HandleBeat.Clip);
                M.HandleBeat.Lead=M.HandleBeat.Incoming=.5f;
                M.HandleBeat.StartBeat=-.5f;
                M.HandleBeat.EntryLeft=M.HandleBeat.ExitLeft=true;
                if (!TestTrue(TEXT("Double cross clock"),M.HandleBeat.DoubleCross())) break;
            }
            for (int N=0;N<(Named?64:150);++N)
            {
                M.Live+=Dt;
                if (Speed>2 && N==118) P.Face=P.Face.GetRotated(90.);
                P.Velocity=P.Face*FMath::Max(0.f,Speed);
                P.P+=P.Velocity*Dt;
                for (int D=3;D<6;++D) M.A[D].P=P.P+V2(N<90?4.:1.,.2*D);
                const bool WasLeft=P.Left;
                if (Named)
                {
                    M.HandleBeat.At=-.5f+N/32.f;
                    P.Left=M.HandleBeat.Left();
                }
                else M.DribbleBeat.Advance(Dt,Speed,N>=30 && N<100,P.Left);
                Switches+=WasLeft!=P.Left;
                Body->SetPosition(Named ? M.HandleBeat.Seconds() : FMath::Fmod(N*Dt,Clip->GetPlayLength()),false);
                URimStride::Drive(Body,M,0,Dt,Folder,{});
                Body->TickAnimation(0,false);
                Body->RefreshBoneTransforms();
                if (!Named)
                {
                    HeightFaults+=!DribbleHeightHealthy(Body,Standing.Z);
                    if (auto Track=URimStride::SelectedOnMesh(Body,P.Left)) Seen.Add(Track);
                    if (FMath::Abs(M.DribbleBeat.Phase-.5f)<.12f)
                    {
                        ++ApexSamples;
                        const FVector R=Body->GetSocketLocation("ball_socket_r"), L=Body->GetSocketLocation("ball_socket_l");
                        const FVector Ball=M.DribbleBeat.Center(R,L);
                        Gap=FMath::Max(Gap,FMath::Abs(FVector::Dist(Ball,P.Left?L:R)-CarryBounce::RadiusCm));
                    }
                }
                const auto Shoulder=Body->GetSocketLocation(P.Left?"upperarm_r":"upperarm_l");
                const auto Wrist=Body->GetSocketLocation(P.Left?"hand_r":"hand_l");
                const auto Elbow=Body->GetSocketLocation(P.Left?"lowerarm_r":"lowerarm_l");
                Peak=FMath::Max(Peak,Wrist.Z-Shoulder.Z);
                PeakElbow=FMath::Max(PeakElbow,Elbow.Z-Shoulder.Z);
                ++Samples;
            }
        }
        TestTrue(TEXT("Idle 86_14"),Seen.Contains(UpperMotion::SetBounce));
        TestTrue(TEXT("Native left 06_04"),Seen.Contains(UpperMotion::LeftDrive));
        TestTrue(TEXT("Rig jog 06_03 or 06_05"),Seen.Contains(P.ForwardRig?UpperMotion::ForwardJog:UpperMotion::GuardJog));
        TestTrue(TEXT("Sprint 06_05"),Seen.Contains(UpperMotion::SprintDrive));
        TestTrue(TEXT("Pressure 06_13"),Seen.Contains(UpperMotion::LowPound));
        TestTrue(TEXT("Quarter turn 06_10"),Seen.Contains(UpperMotion::Corner));
        TestEqual(TEXT("No collapsed gait frames"),HeightFaults,0);
        TestTrue(TEXT("Apex remains at the palm"),ApexSamples>0 && Gap<=3.);
        M.HandleBeat={};
        M.Dribbling=false;
        Body->SetAnimation(Shot);
        for (int N=1;N<=15;++N)
        {
            P.Hold=N*Dt;
            M.Live+=Dt;
            Body->SetPosition(P.Hold,false);
            URimStride::Drive(Body,M,0,Dt,Folder,{});
            Body->TickAnimation(0,false);
            Body->RefreshBoneTransforms();
        }
        TestTrue(TEXT("Cross into pull-up 06_14"),URimStride::SelectedOnMesh(Body,0)==UpperMotion::CrossGather);
        Body->UnregisterComponent();
        UE_LOG(LogTemp,Display,TEXT("DRIBBLE_SHIELD rig=%s samples=%d switches=%d maxWristCm=%.2f maxElbowCm=%.2f gapCm=%.3f contacts=%d heightFaults=%d"),
            *Rig,Samples,Switches,Peak,PeakElbow,Gap,ApexSamples,HeightFaults);
        TestTrue(TEXT("Both hands exercised"),Switches>=6);
        TestTrue(TEXT("Free wrist below shoulder"),Peak<0);
        TestTrue(TEXT("Free elbow below shoulder"),PeakElbow<0);
    }
    return true;
}
#endif
