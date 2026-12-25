#pragma once

#if WITH_EDITOR
#include "Components/SkeletalMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
// Terminal frame of a QA take only. Use the same Animate path and socket reads
// as live play. Each case starts with an independent match and the same cast.
namespace HeightAudit
{
// Compare facing surfaces of the same pose at imported and runtime scales.
// Sample the upper body along X in 3 cm lateral and vertical bins. Negative
// clearance indicates envelope overlap, not a triangle intersection test.
inline FVector2D Clearance(USkeletalMeshComponent* A, USkeletalMeshComponent* B, bool IsBump=false)
{
    TMap<FIntPoint,double> Edge[2];
    FVector2D Result(999,999);
    const double Sign=A->GetComponentLocation().X<B->GetComponentLocation().X ? 1. : -1.;
    for (auto* Body : {A,B})
    {
        TArray<FVector3f> Vertices;
        TArray<FMatrix44f> RefToLocal;
        Body->GetCurrentRefToLocalMatrices(RefToLocal,0);
        USkinnedMeshComponent::ComputeSkinnedPositions(Body,Vertices,RefToLocal,
            Body->GetSkeletalMeshRenderData()->LODRenderData[0],*Body->GetSkinWeightBuffer(0));
        auto Transform=Body->GetComponentTransform();
        for (int Mode=0;Mode<2;++Mode)
        {
            if (Mode)
            {
                if (IsBump)
                    // Original roots were 21.5 cm either side of the pair midpoint.
                    Transform.SetTranslation(FVector(Body==A ? -21.5 : 21.5,0,Transform.GetTranslation().Z));
                Transform.SetScale3D(FVector::OneVector);
            }
            for (const auto& Vertex:Vertices)
            {
                const FVector W=Transform.TransformPosition(FVector(Vertex));
                if (W.Z<95 || W.Z>170) continue;
                const FIntPoint Cell(FMath::RoundToInt(W.Y/3),FMath::RoundToInt(W.Z/3));
                if (Body==A)
                {
                    double& X=Edge[Mode].FindOrAdd(Cell,-1.e6);
                    X=FMath::Max(X,Sign*W.X);
                }
                else if (auto* X=Edge[Mode].Find(Cell))
                    Result[Mode]=FMath::Min(Result[Mode],Sign*W.X-*X);
            }
        }
    }
    return Result;
}

template<class TPlayers, class TAnimate>
void Check(FMatch& Match, FPlayHighlights& Beats, FVector& Orb, TPlayers& Bodies,
           const FName* Playing, TAnimate Animate)
{
    FName Cast[FMatch::MaxPlayers];
    for (int I:Match.Players()) Cast[I]=Match.Data[I].Id;
    auto Saved=MakeUnique<FMatch>(Match);
    const auto OriginalBeats=Beats;
    const auto OriginalBall=Orb;
    Match.Start(-1,119,Cast,180,false,FString(),3);
    Match.Live=2;
    auto Initial=MakeUnique<FMatch>(Match);
    UE_LOG(LogTemp,Display,TEXT("HEIGHT CONTACTS"));
    for (int I:Match.Players())
    {
        const int Mate=Match.Teammates(I)[0], Rival=Match.First(1-Match.TeamOf(I));
        const auto Id=Cast[I].ToString();
        auto Reset=[&](int Owner)
        {
            Match=*Initial;
            Match.Gain(Owner);
            Beats={};
            Orb=FVector(Match.Ball,Match.Z);
        };
        auto& P=Match.A[I];
        auto* Body=Bodies[I].Get();
        Reset(I);
        Match.Dribbling=true;
        Match.DribbleBeat.Phase=.5f;
        Animate(I);
        const double Dribble=FMath::Abs(FVector::Dist(Orb*100,Body->GetSocketLocation("ball_socket_r"))-CarryBounce::RadiusCm);
        const auto CarryClip=Playing[I].ToString();
        Reset(I);
        Match.Passer=Mate;
        P.Caught=0;
        Animate(I);
        const double CatchGap=FVector::Dist(Orb*100,Body->GetSocketLocation("ik_hand_gun"));
        const auto CatchClip=Playing[I].ToString();
        Reset(I);
        const V2 Hoop=Match.Rim(Match.Team);
        const FVector Rim=FVector(Hoop,Match.T.RimHeight)*100;
        P.Face=Hoop.GetSafeNormal();
        P.P=Hoop-P.Face*1.15;
        P.Finish=EFinish::Lay;
        P.MoveClip="OB_Finger_Roll";
        P.Lay=Match.MoveTiming(P.MoveClip).LayTime;
        Animate(I);
        const auto LayClip=Playing[I].ToString();
        const FVector Release=Body->GetSocketLocation("ik_hand_gun");
        const double LayGap=FVector::Dist(Orb*100,Release);
        Reset(I);
        Match.Phase=EPlay::Dunk;
        Match.Elapsed=Match.Duration=1;
        P.P=Hoop;
        P.Face=Hoop.GetSafeNormal();
        Animate(I);
        const double DunkGap=FVector::Dist(Rim,Body->GetSocketLocation("ball_socket_r"));
        const auto DunkClip=Playing[I].ToString();
        Reset(Mate);
        P.P=V2(Match.T.Gap,0);
        P.Face=V2(0,1);
        Match.A[Rival].P=V2(0,0);
        Match.A[Rival].Face=V2(-1,0);
        Match.ResolveScreen(I,Rival);
        Animate(I);
        Animate(Rival);
        const auto Screen=P.Bowl.ImpactClip.ToString();
        auto ChestGap=[&](int Other)
        {
            return FVector::Dist(Body->GetSocketLocation("spine_05"),Bodies[Other]->GetSocketLocation("spine_05"));
        };
        const double ScreenCm=ChestGap(Rival);
        const auto Pick=Clearance(Body,Bodies[Rival].Get());
        Reset(I);
        Match.Phase=EPlay::Inbound;
        Match.Resetting=true;
        Match.Elapsed=0;
        P.P=V2(-.4,0);
        Match.A[Mate].P=V2(.4,0);
        // The 43-frame take is mapped onto a 1.16 s celebration clock.
        constexpr float Accent=1.16f*11/43;
        Beats.Beats[I]={"Cel_Chest_Beat",Accent,true,V2(1,0),true,Mate};
        Beats.Beats[Mate]={"Cel_Chest_Beat",Accent,true,V2(-1,0),true,I};
        Animate(I);
        Animate(Mate);
        const auto Bump=Clearance(Body,Bodies[Mate].Get(),true);
        UE_LOG(LogTemp,Display,TEXT("HEIGHT HERO %s carry=%s dribble=%.4f catch=%s gap=%.4f lay=%s grip=%.4f rim=%.3f dunk=%s contact=%.4f screen=%s chest=%.3f cel=%s bump=%.3f pickNew=%.3f pickOld=%.3f bumpNew=%.3f bumpOld=%.3f"),
            *Id,*CarryClip,Dribble,*CatchClip,CatchGap,*LayClip,LayGap,FVector::Dist(Release,Rim),
            *DunkClip,DunkGap,*Screen,ScreenCm,*Playing[I].ToString(),ChestGap(Mate),Pick.X,Pick.Y,Bump.X,Bump.Y);
    }
    Match=*Saved;
    Beats=OriginalBeats;
    Orb=OriginalBall;
}
}
#endif
