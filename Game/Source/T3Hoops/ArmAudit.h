#pragma once
#include "CoreMinimal.h"
#include "CourtReport.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Match.h"
#include "RimStride.h"
#include "ArmRate.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

// Sample the refreshed mesh, including post-process, blends and hand IK.
// Separate the bind-angle test from the visually similar wide straight stance.
struct FArmAudit
{
    float BindSeconds=0, WideSeconds=0;
    ArmRate::FProbe Rate[2];
    V2 RatePosition{};
    int Frames=0;
    TSet<FName> Seen;
    TSet<int> Situations;
    EPlay Previous=EPlay::Final;
    int LastTeam=-1, LastMark=-1, LastSelected=-1;
    bool WasUltimate=false, WasSkill=false;

    struct FPlaybackLog
    {
        // One audit per athlete. A continuous sequence sampled by multiple layers
        // counts once. Loop wraps and time seeks do not re-enter a state.
        TArray<UAnimSequence*> LastSources, Sources;
        TArray<int32> LastMontages, Montages;
        TMap<FString,int32> Entries;
        FName LastRequest;
        int LastCourtFrame=INDEX_NONE;
        FName LastFinish;
        int LastStage=0;
        int PreviousDunk=INDEX_NONE;
        bool LastPlayed=false, LastPoster=false, LastCaught=false;

        void Playback(USkeletalMeshComponent* Body,const FMatch& M,int I,FName Id,FName Clip,int Frames,int CourtFrame)
        {
            auto Project=[&](float& Height)
            {
                int32 Visible=-1;
                const auto* PC=Body->GetWorld()->GetFirstPlayerController();
                if (PC && PC->PlayerCameraManager)
                {
                    const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
                    const FVector Local=View.Rotation.UnrotateVector(Body->GetComponentLocation()+FVector(0,0,95)-View.Location);
                    const double Width=2*Local.X*FMath::Tan(FMath::DegreesToRadians(View.FOV*.5));
                    if (Width>1)
                    {
                        Height=190.f*1920/Width;
                        Visible=FMath::Abs(Local.Y)<Width*.5 && FMath::Abs(Local.Z)<Width*9/32;
                    }
                    else Visible=0;
                }
                return Visible;
            };
            auto Enter=[&](const TCHAR* Kind,FName Name,const FString& Bank)
            {
                const FString Key=FString(Kind)+TEXT("/")+Bank+TEXT("/")+Name.ToString();
                const int32 Count=++Entries.FindOrAdd(Key);
                float Height=0;
                const int32 Visible=Project(Height);
                COURT_REPORT(TEXT("ANIM_ENTRY seed=%d slot=%d id=%s frame=%d key=%s count=%d px=%.2f visible=%d selected=%d live=%.3f trip=%d"),
                    int32(M.Audit.Seed),I,*Id.ToString(),Frames+1,*Key,Count,Height,Visible,int32(I==M.Selected),M.Live,M.Id);
            };
            if (Clip!=LastRequest && !Clip.IsNone()) Enter(TEXT("state"),Clip,TEXT("request"));
            LastRequest=Clip;
            URimStride::PlaybackSources(Body,Sources);
            // Record the requested take only if the graph evaluated it. Keep
            // the release transition so the report can join contest outcomes
            // without counting the follow-through or a borrowed layer twice.
            const auto& P=M.A[I];
            const int Stage=I!=M.Owner || M.Ultimate || !P.FinishClip.IsNone() ? 0 :
                M.Phase==EPlay::Dunk ? 2 : M.Phase==EPlay::Shot && (M.Scoop || M.Floater) ? 3 :
                M.Phase==EPlay::Carry && (P.Lay>0 || P.Post.Hook || P.FloatShot || (P.Hook && P.Wind)) ? 1 : 0;
            const bool NewFrame=CourtFrame>=0 && CourtFrame!=LastCourtFrame;
            // FullMatchProof advances the mesh sample counter while the
            // regulation capture clock stays at zero. Keep clip proofs on
            // the capture clock when present and ignore the unsynced sample.
            if ((NewFrame || CourtFrame==0) && M.Owner==I && M.ThreatState.Holding())
            {
                float Height=0;
                const int32 Visible=Project(Height);
                const bool Played=Clip.ToString().StartsWith(TEXT("TT_")) &&
                    Sources.ContainsByPredicate([Clip](UAnimSequence* S){return S && S->GetFName()==Clip;});
                COURT_REPORT(TEXT("TT VIEW seed=%d live=%.3f actor=%d id=%d frame=%d move=%s clip=%s played=%d visible=%d px=%.2f"),
                    int32(M.Audit.Seed),M.Live,I,M.Id,CourtFrame>0 ? CourtFrame : Frames+1,TripleThreat::Label(M.ThreatState.Move),
                    *Clip.ToString(),int(Played),Visible,Height);
            }
            if (NewFrame)
            {
                if (LastCourtFrame<0 || CourtFrame%600==0)
                    COURT_REPORT(TEXT("FINISH_CAST seed=%d frame=%d slot=%d id=%s ai=%d"),
                        int32(M.Audit.Seed),CourtFrame,I,*Id.ToString(),
                        int((M.Basics || M.LocalTeams) ? M.Cpu[I] : I!=M.Selected));
                LastCourtFrame=CourtFrame;
                const bool Poster=Stage==2 && M.PosterLocked;
                const bool Caught=Stage==2 && M.Alley.Valid() && M.AlleyCaught;
                auto* Take=Stage ? Sources.FindByPredicate([&](UAnimSequence* S){return S && S->GetFName()==Clip;}) : nullptr;
                if (Stage && (Stage!=LastStage || Clip!=LastFinish || (!LastPlayed && Take) ||
                              Poster!=LastPoster || Caught!=LastCaught))
                {
                    const V2 Delta=M.Rim(M.Team)-(Stage==2 ? M.Origin : P.P);
                    const V2 Axis=(Stage==1 && P.Lay && !P.Lean.IsNearlyZero() ? P.Lean : Delta)*(M.Team?-1.:1.);
                    const double Angle=FMath::RadiansToDegrees(FMath::Atan2(Axis.Y,Axis.X));
                    const TCHAR* Bank=Take && (*Take)->GetPathName().Contains(TEXT("/TimingV2/")) ? TEXT("V") : TEXT("B");
                    COURT_REPORT(TEXT("FINISH_ENTRY seed=%d frame=%d slot=%d id=%s trip=%d stage=%d clip=%s played=%d bank=%s profile=%s angle=%.2f range=%.5f speed=%.3f contested=%d lob=%d poster=%d sky=%d put=%d live=%.3f start=%d caught=%d sig=%d track=%d scoop=%d sigId=%s prior=%d"),
                        int32(M.Audit.Seed),CourtFrame,I,*Id.ToString(),M.Id,Stage,*Clip.ToString(),int(Take!=nullptr),
                        Bank,*P.MoveClip.ToString(),Angle,Delta.Size(),Stage==1 ? P.RunIn.Size() : P.Velocity.Size(),
                        int(Stage==3 && M.Contested),int(M.Alley.Valid() || (Stage==2 && M.OopFinish)),
                        int(Poster),int(Stage==2 && M.Sky),int(P.Finish==EFinish::Putback),M.Live,
                        int(Stage!=LastStage),int(Caught),int(P.SigMove==SigMoves::EMove::Dunk),M.DunkIndex,
                        int(Stage==3 && M.Scoop),*P.SigId.ToString(),PreviousDunk);
                }
                PreviousDunk=M.LastDunk[I];
                LastPlayed=Take!=nullptr;
                LastPoster=Poster;
                LastCaught=Caught;
                LastStage=Stage;
                LastFinish=Clip;
            }
            for (auto* Seq:Sources) if (!LastSources.Contains(Seq))
            {
                const FString Path=Seq->GetPathName();
                Enter(TEXT("sequence"),Seq->GetFName(),Path.Contains(TEXT("/TimingV2/")) ? TEXT("V") :
                    Path.Contains(TEXT("/Stride/")) ? TEXT("S") : TEXT("B"));
                if (NewFrame && !M.Ultimate && P.FinishClip.IsNone() && I==M.Owner && Seq->GetFName()!=Clip)
                {
                    const FString Name=Seq->GetName();
                    if (Name.StartsWith(TEXT("OB_Rim_")) || Name.StartsWith(TEXT("AlleyOop_Catch_")) ||
                        (Stage==1 && (Name==TEXT("Dunk_H") || Name==TEXT("Dunk_I"))))
                    {
                        const V2 Axis=(M.Rim(M.Team)-(Stage==2 ? M.Origin : P.P))*(M.Team?-1.:1.);
                        COURT_REPORT(TEXT("FINISH_LAYER seed=%d frame=%d slot=%d id=%s trip=%d clip=%s angle=%.2f base=%s"),
                            int32(M.Audit.Seed),CourtFrame,I,*Id.ToString(),M.Id,*Name,
                            FMath::RadiansToDegrees(FMath::Atan2(Axis.Y,Axis.X)),*Clip.ToString());
                    }
                }
            }
            Swap(Sources,LastSources);
            Montages.Reset();
            if (auto* Anim=Body->GetAnimInstance())
                for (auto* Instance:Anim->MontageInstances)
                    if (Instance && Instance->Montage && Instance->IsActive())
                    {
                        const int32 Serial=Instance->GetInstanceID();
                        Montages.Add(Serial);
                        if (!LastMontages.Contains(Serial)) Enter(TEXT("montage"),Instance->Montage->GetFName(),TEXT("M"));
                    }
            Swap(Montages,LastMontages);
        }

    };
    TSharedPtr<FPlaybackLog> Log;

    static bool Crossed(float& Seconds,bool Held,float Dt)
    {
        const float Before=Seconds;
        Seconds=Held ? Seconds+Dt : 0;
        return Before<=.15001f && Seconds>.15001f;
    }

    void Sample(USkeletalMeshComponent* Body,const FMatch& M,int I,float Dt,FName Clip,FName Overlay,int CourtFrame=INDEX_NONE)
    {
        if (Dt<=0) return;
        const auto& Ref=Body->GetSkinnedAsset()->GetRefSkeleton();
        const auto& CS=Body->GetComponentSpaceTransforms();
        const int Spine=Ref.FindBoneIndex("spine_05");
        const FName Id=M.Data[I].Id;
        if (!Log || Frames==0) Log=MakeShared<FPlaybackLog>();
        Log->Playback(Body,M,I,Id,Clip,Frames,CourtFrame);
        double Bind=0, Spread=0, Elbow=0;
        const bool ResetRate=!Frames || (M.A[I].P-RatePosition).Size()>1.;
        RatePosition=M.A[I].P;
        static const bool Detail=FParse::Param(FCommandLine::Get(),TEXT("ArmRateAudit"));
        FVector Shoulder{}, Direction[2];
        for (int Side=0;Side<2;++Side)
        {
            const int A=Ref.FindBoneIndex(Side?"upperarm_l":"upperarm_r");
            const int B=Ref.FindBoneIndex(Side?"lowerarm_l":"lowerarm_r");
            const int C=Ref.FindBoneIndex(Side?"hand_l":"hand_r");
            if (!CS.IsValidIndex(Spine) || !CS.IsValidIndex(A) || !CS.IsValidIndex(B) || !CS.IsValidIndex(C))
            {
                if (!Frames++) COURT_REPORT(TEXT("ARM_INVALID id=%s"),*Id.ToString());
                return;
            }
            if (M.TeamSize==3)
            {
                // Independently reconstruct from the post-refresh mesh.
                const int ShoulderBase=Ref.GetParentIndex(A);
                const int Torso=CS.IsValidIndex(ShoulderBase) ? Ref.GetParentIndex(ShoulderBase) : INDEX_NONE;
                if (!CS.IsValidIndex(Torso))
                {
                    COURT_REPORT(TEXT("ARM_INVALID id=%s"),*Id.ToString());
                    return;
                }
                ArmRate::FChain Actual;
                const int Chain[]={ShoulderBase,A,B,C};
                int Parent=Torso;
                for (int J=0;J<4;++J)
                {
                    Actual.Joint[J]=CS[Chain[J]].GetRelativeTransform(CS[Parent]);
                    Parent=Chain[J];
                }
                ArmRate::FChange Motion;
                const int Fault=Rate[Side].Observe(Actual,ResetRate ? 0 : Dt,Motion);
                if (Detail || Fault)
                    COURT_REPORT(TEXT("ARM_RATE slot=%d frame=%d side=%d clip=%s dt=%.6f shoulder=%.2f elbow=%.2f hand=%.2f deg=%.2f ratio=%.4f fault=%d"),
                        I,CourtFrame,Side,*Clip.ToString(),Dt,Motion.V[0].Size(),Motion.V[1].Size(),Motion.V[2].Size(),
                        Motion.PeakDegrees,Motion.Ratio,Fault);
            }
            auto Axis=[&](FVector Delta){return CS[Spine].GetRotation().UnrotateVector(Delta.GetSafeNormal());};
            auto Rest=[&](int Bone){
                FTransform T=Ref.GetRefBonePose()[Bone];
                for (int J=Ref.GetParentIndex(Bone);J>=0;J=Ref.GetParentIndex(J)) T*=Ref.GetRefBonePose()[J];
                return T;
            };
            const FVector Upper=Axis(CS[B].GetLocation()-CS[A].GetLocation());
            const FVector Lower=Axis(CS[C].GetLocation()-CS[B].GetLocation());
            const FVector Neutral=Rest(Spine).GetRotation().UnrotateVector((Rest(B).GetLocation()-Rest(A).GetLocation()).GetSafeNormal());
            auto Angle=[](double Dot){return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot,-1.,1.)));};
            Bind=FMath::Max(Bind,Angle(Neutral|Upper));
            Elbow=FMath::Max(Elbow,Angle(Upper|Lower));
            Shoulder+=CS[A].GetLocation()*(Side?1.:-1.);
            Direction[Side]=(CS[B].GetLocation()-CS[A].GetLocation()).GetSafeNormal();
        }
        Shoulder.Normalize();
        Spread=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FMath::Min(
            Shoulder|Direction[1],-(Shoulder|Direction[0])),-1.,1.)));
        const bool NearBind=Crossed(BindSeconds,Bind<=5.,Dt);
        // The wider silhouette heuristic is for free arms. A carried ball
        // or dunk can force a reach. The strict reference gate always runs.
        const bool Attached=M.Owner==I && (M.Phase==EPlay::Dunk || M.Phase==EPlay::Carry);
        const bool Wide=Crossed(WideSeconds,!Attached && Spread<=40. && Elbow<=32.,Dt);
        ++Frames;
        const FName State=Overlay.IsNone()?Clip:Overlay;
        const int Context=int(M.A[I].Route)*32+int(M.Phase)*4+2*int(M.TeamOf(I)==M.Team)+int(M.Owner==I);
        const bool Skill=Clip.ToString().StartsWith(TEXT("Skill_"));
        const bool Reassigned=LastMark>=0 && M.A[I].Mark>=0 && LastMark!=M.A[I].Mark;
        const bool AfterPass=Previous==EPlay::Pass && M.Phase!=Previous;
        const bool NewSituation=!Situations.Contains(Context);
        const bool Switched=LastSelected>=0 && M.Selected!=LastSelected && (I==M.Selected || I==LastSelected);
        if (NewSituation || Switched || Reassigned || AfterPass || (WasUltimate && !M.Ultimate) || (WasSkill && !Skill))
        {
            Situations.Add(Context);
            COURT_REPORT(TEXT("ARM_STATE id=%s frame=%d phase=%d route=%d offense=%d swap=%d afterPass=%d turnover=%d afterUlt=%d afterSkill=%d clip=%s switched=%d loosePass=%d"),
                *Id.ToString(),Frames,int(M.Phase),int(M.A[I].Route),int(M.TeamOf(I)==M.Team),int(Reassigned),
                int(AfterPass),int(AfterPass && LastTeam!=M.Team),int(WasUltimate && !M.Ultimate),int(WasSkill && !Skill),*Clip.ToString(),
                int(Switched),int(AfterPass && M.Phase==EPlay::Loose));
        }
        Previous=M.Phase;
        LastTeam=M.Team;
        LastMark=M.A[I].Mark;
        LastSelected=M.Selected;
        WasUltimate=M.Ultimate;
        WasSkill=Skill;
        if (NearBind || Wide || Frames%600==0 || !Seen.Contains(State))
        {
            Seen.Add(State);
            COURT_REPORT(TEXT("ARM_%s id=%s slot=%d frame=%d phase=%d route=%d team=%d own=%d clip=%s overlay=%s bind=%.2f spread=%.2f bend=%.2f %s"),
                NearBind?TEXT("BIND"):Wide?TEXT("WIDE"):TEXT("SAMPLE"),*Id.ToString(),I,Frames,int(M.Phase),
                int(M.A[I].Route),int(M.TeamOf(I)==M.Team),int(M.Owner==I),*Clip.ToString(),*Overlay.ToString(),Bind,Spread,Elbow,*URimStride::ArmSources(Body));
        }
    }
};
