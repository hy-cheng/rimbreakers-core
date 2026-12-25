#include "Hoops.h"

#if WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// Explicit editor-only deterministic playback on the court's actual registered components.
// Runs in the short content lane. No simulation results are produced by this mode.
bool ACourtHUD::ReplaySprings()
{
    static const bool Review=FParse::Param(FCommandLine::Get(),TEXT("SpringReview"));
    static const bool Sweep=FParse::Param(FCommandLine::Get(),TEXT("SpringSweep"));
    static const int Slot=FParse::Param(FCommandLine::Get(),TEXT("SpringHood"))?1:0;
    if(!Review && !Sweep) return false;
    const int FrameIndex=SpringFrame++;
    if(FrameIndex==0)
    {
        if(Sweep)
        {
            FString File;
            if(!FParse::Value(FCommandLine::Get(),TEXT("SpringList="),File) ||
               !FFileHelper::LoadFileToStringArray(SpringTakes,*File))
                UE_LOG(LogTemp,Error,TEXT("Spring replay requires -SpringList=<absolute Moves.txt>"));
        }
        bShowHUD=false;
        Ball->SetVisibility(false);
        for(int I=0;I<4;++I)
        {
            Players[I]->SetOverridePostProcessAnimBP(nullptr);
            const bool Visible=!Review || I%2==Slot;
            Players[I]->SetVisibility(Visible);
            Players[I]->SetWorldRotation(FRotator::ZeroRotator);
            if(Hair[I]) Hair[I]->SetVisibility(Visible);
        }
    }
    if(FrameIndex==26)
        FScreenshotRequest::RequestScreenshot(Capture/TEXT("17-OpeningClock.png"),false,false);
    if(FrameIndex<30) return true;
    auto Sample=[&](int I,const FString& Take,int First,int Last,bool Legacy)
    {
        auto* Body=Players[I].Get();
        const FString Path=ClipFolder[I]/Take;
        auto& Seq=Clips.FindOrAdd(FName(*Path));
        if(!Seq) Seq=LoadObject<UAnimSequence>(nullptr,*(Path+TEXT(".")+Take));
        if(!Seq)
        {
            UE_LOG(LogTemp,Error,TEXT("Spring missing %s"),*Path);
            return;
        }
        if(First==0)
        {
            Body->SetAnimation(Seq.Get());
            Body->SetPlayRate(0);
            for(auto& Angle:SpringAngle[I]) Angle=V2::ZeroVector;
            for(auto& Velocity:SpringVelocity[I]) Velocity=V2::ZeroVector;
            Coat[I]=CoatV[I]=V2::ZeroVector;
        }
        Last=FMath::Min(Last,FMath::RoundToInt(60.f*Seq->GetPlayLength()));
        auto Root=[&](int J)
        {
            return Seq->ExtractRootTrackTransform(FAnimExtractContext(J/60.),nullptr).GetTranslation();
        };
        FVector Prev=Root(FMath::Max(0,First-1));
        double Worst=0;
        for(int J=First;J<=Last;++J)
        {
            const FVector Cur=Root(J);
            M.A[I].Face=V2(0,1);
            M.A[I].Velocity=V2(Prev.X-Cur.X,Cur.Y-Prev.Y)*.6;
            Prev=Cur;
            Body->SetPosition(J/60.f,false);
            Body->TickAnimation(0,false);
            Body->RefreshBoneTransforms();
            Worst=FMath::Max(Worst,SpringPose(I,1.f/60,Legacy));
        }
        if(!Review)
            UE_LOG(LogTemp,Display,TEXT("SPRINGQA %s %s %d %d %.5f %d %.4f %.4f"),
                *M.Data[I].Id.ToString(),*Take,int(Legacy),Last+1,Worst,int(Hair[I]!=nullptr),Coat[I].X,Coat[I].Y);
    };
    if(Sweep)
    {
        const int N=(FrameIndex-30)/2;
        if(SpringTakes.IsValidIndex(N))
            for(int I=0;I<4;++I) Sample(I,SpringTakes[N],0,MAX_int32,(FrameIndex%2)==0);
        return true;
    }
    // Worst original pivot penetrations on the seven-athlete pass. Keep every 60 Hz sample.
    int K=FrameIndex-30;
    const TCHAR* Take=TEXT("Def_Dive_Poke");
    if(K>=111) { K-=111; Take=TEXT("Ult_Six_Walls"); }
    if(FrameIndex>=30+111+65) { K-=65; Take=TEXT("Ult_Short_Circuit"); }
    if(FrameIndex>=30+111+65+49) return true;
    const FVector View=FVector(.81,.58,-.12).GetSafeNormal();
    const FVector SideAxis=FVector::CrossProduct(FVector::UpVector,View).GetSafeNormal();
    const FVector Origin(0,0,230);
    for(int I=Slot;I<4;I+=2)
    {
        Sample(I,Take,K,K,I==Slot);
        auto* Body=Players[I].Get();
        const FVector Center=Origin+SideAxis*((I-Slot-1)*68.);
        Body->AddWorldOffset(Center-Body->GetSocketLocation("spine_05"));
        if(Hair[I]) Hair[I]->SetWorldTransform(HeadBind[I].Inverse()*Body->GetSocketTransform("head"));
    }
    Cam->GetCameraComponent()->SetFieldOfView(43);
    Cam->SetActorLocationAndRotation(Origin-View*350.,View.Rotation());
    FScreenshotRequest::RequestScreenshot(Capture/FString::Printf(TEXT("%s-%03d.png"),Take,K),false,false);
    return true;
}
#endif
