#include "DunkHighlight.h"
#include "Hoops.h"
#include "DunkFlight.h"
#include "CourtCameraActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void FDunkHighlight::Load()
{
    GConfig->GetBool(TEXT("Rimbreakers"),TEXT("HighlightCamera"),Enabled,GGameUserSettingsIni);
    auto Read=[](const TCHAR* Key,float& Value,float Low,float High)
    {
        GConfig->GetFloat(TEXT("DunkHighlight"),Key,Value,GGameIni);
        Value=FMath::Clamp(Value,Low,High);
    };
    Read(TEXT("NearbyOpponentM"),NearbyOpponentM,0,6);
    Read(TEXT("PowerChance"),PowerChance,0,1);
    Read(TEXT("ShowpieceBonus"),ShowpieceBonus,0,1);
    Read(TEXT("LongBonus"),LongBonus,0,1);
    Read(TEXT("LongTakeoffM"),LongTakeoffM,2,8);
    Read(TEXT("CooldownS"),CooldownS,0,60);
    Read(TEXT("FovDeg"),FovDeg,35,50);
    Read(TEXT("ReturnS"),ReturnS,.15f,.5f);
}

double FDunkHighlight::Chance(const FMatch& M) const
{
    const FName Clip=PowerDunks::ClipName(M.DunkIndex);
    const bool Big=Clip=="Power_Split_Tomahawk" || Clip=="Power_Crowd_Hammer" || Clip=="Power_Long_Lever";
    return FMath::Min(1.f,PowerChance+(Big ? ShowpieceBonus : 0.f)+(M.Distance>=LongTakeoffM ? LongBonus : 0.f));
}

bool FDunkHighlight::Update(const FMatch& M,bool Local,bool Defender)
{
    if (M.Live<LastLive)
    {
        Stop();
        InDunk=false;
        LastStart=-1.e6;
        SeenPosters=Sequence=0;
    }
    LastLive=M.Live;
    const bool NewPoster=M.Posters>SeenPosters;
    SeenPosters=M.Posters;
    const bool Dunk=M.Phase==EPlay::Dunk && M.IsPlayer(M.Owner);
    const bool Start=Dunk && (!InDunk || Trip!=M.Id || Actor!=M.Owner);
    InDunk=Dunk;
    if (Start)
    {
        Stop();
        Actor=M.Owner;
        Trip=M.Id;
        Poster=false;
        Radius=0;
    }
    if (!Enabled || !Local || M.Ultimate || M.Sky || M.Basics || M.LegendaryFrozen())
    {
        Stop();
        return false;
    }
    if (Dunk)
    {
        if (M.TeamSize==3)
        {
            // Latch defensive pressure from the committed approach through the plant.
            // The receiver already owns an authored lob while it is still in flight.
            const auto& Scorer=M.A[Actor];
            const bool Lob=M.OopFinish || M.Alley.Valid();
            if (!Chosen && (Lob || (Scorer.Finish!=EFinish::Lay && Scorer.Finish!=EFinish::Putback)) &&
                (Start || M.Elapsed<=DunkFlight::Path(M).Takeoff+UE_KINDA_SMALL_NUMBER))
            {
                const V2 Rim=M.Rim(M.TeamOf(Actor));
                for (int J:M.Opponents(Actor))
                {
                    const V2 Mark=M.A[J].P;
                    if (V2::Distance(Mark,Scorer.P)<=NearbyOpponentM || V2::Distance(Mark,Rim)<=NearbyOpponentM)
                    {
                        Chosen=true;
                        break;
                    }
                }
            }
            // Keep the live view through a possible human block or missed catch.
            // A defended make can still show the slam and landing after the score.
            if (!M.PosterLocked && (Defender || (M.Alley.Valid() && !M.AlleyCaught))) return false;
        }
        else
        {
            if (Defender && !M.PosterLocked) { Stop(); return false; }
            if (Start && M.A[Actor].Finish==EFinish::Power && !M.OopFinish && !M.Alley.Valid())
            {
                if (Sequence++==0) Draw.Initialize(M.Audit.Seed ^ 0x41da5);
                Chosen=M.Live-LastStart>=CooldownS && Draw.FRand()<Chance(M);
            }
        }
        // Contact can upgrade an existing shot or confirm a late poster.
        if (M.PosterLocked) Poster=Chosen=true;
        if (!Chosen || (M.TeamSize!=3 && !Poster && M.Duration-M.Elapsed>1.24f)) return false;
        Weight=1;
    }
    else if (M.Phase==EPlay::Inbound && M.Resetting && M.ScoredReset && M.DunkActor==Actor && Actor>=0)
    {
        // A simulated step can include both the poster lock and the basket.
        if (NewPoster && M.PosterDunker==Actor) Poster=Chosen=true;
        if (!Chosen) return false;
        if (M.TeamSize==3)
        {
            // Basket sets Landing from the authored land marker or power-dunk
            // hang time. The inbounder owns the ball now, so track the scorer.
            if (M.A[Actor].Landing>0) Weight=1;
            else
            {
                if (TouchdownAge<0) TouchdownAge=M.ResetAge;
                float U=(M.ResetAge-TouchdownAge)/ReturnS;
                // InboundMotion starts Elapsed on pickup, not on the score.
                // Keep the full ease on delayed pickups. On a quick retrieval,
                // fit the remaining curve before the pass leaves the hand.
                if (M.Elapsed>0)
                {
                    const float PickupAt=M.ResetAge-M.Elapsed;
                    const float From=FMath::Max(TouchdownAge,PickupAt);
                    const float Initial=(From-TouchdownAge)/ReturnS;
                    const float UntilPass=PickupAt+M.PickupS-1.f/60-UE_KINDA_SMALL_NUMBER-From;
                    const float Progress=(M.ResetAge-From)/FMath::Max(.001f,UntilPass);
                    U=FMath::Max(U,FMath::Lerp(Initial,1.f,Progress));
                }
                Weight=1.-FMath::SmoothStep(0.f,1.f,U);
            }
        }
        else
        {
            const double End=FMath::Min(double(M.ResetS)-.04,.52);
            if (End<=.07) { Stop(); return false; }
            const double Blend=FMath::Min(double(ReturnS),End-.07);
            const double Begin=FMath::Clamp(1.05-(M.Live-M.ResetAge-LastStart),.07,End-Blend);
            Weight=1.-FMath::SmoothStep(Begin,Begin+Blend,double(M.ResetAge));
        }
        if (Weight<=0) { Stop(); return false; }
    }
    else
    {
        Stop();
        return false;
    }
    // Once the ball drops, leave from the last clear camera pose. Rechecking
    // that abandoned sightline against retreating bodies can abort the ease.
    // A lock and basket in one tick still needs its first collision check.
    HoldSlamPose=Visible && M.Phase==EPlay::Inbound;
    if (!Visible)
    {
        LastStart=M.Live;
        Visible=true;
    }
    return true;
}

namespace DunkLens
{
    // Scene fixtures use Camera collision. Athlete meshes and some arena
    // props have collision disabled, so also check bodies and the goal plane.
    bool Clear(UWorld* World,const FMatch& M,int Actor,FVector Eye,FVector Aim,FVector Rim)
    {
        if ((Eye.X-Rim.X)*FMath::Sign(Rim.X)>0) return false;
        FHitResult Hit;
        if (World->SweepSingleByChannel(Hit,Eye*100,Aim*100,FQuat::Identity,ECC_Camera,
            FCollisionShape::MakeSphere(14.f))) return false;
        for (int I:M.Players())
        {
            if (I==Actor || (M.PosterDunker==Actor && I==M.PosterDefender && M.PosterAge>0)) continue;
            const FVector Body(M.A[I].P,1.2+M.Height(I));
            const FVector Near=FMath::ClosestPointOnSegment(Body,Eye,Aim);
            if (FVector::Dist2D(Near,Body)<.52 && FMath::Abs(Near.Z-Body.Z)<1.1 &&
                FVector::Dist(Near,Aim)>.8) return false;
        }
        return true;
    }
}

void ACourtHUD::ApplyDunkHighlight(float Dt)
{
    auto& Shot=CourtView.Highlight;
    bool Local=!Menu && !Showcase && (LocalSide(0) || LocalSide(1));
#if WITH_EDITOR
    int Proof=0;
    if (M.Harness)
    {
        Local=FParse::Value(FCommandLine::Get(),TEXT("-DunkHighlightProof="),Proof) && Proof>=1 && Proof<=3;
        if (Local) Shot.Enabled=true;
    }
#endif
    const bool WasVisible=Shot.Visible;
    const double PreviousStart=Shot.LastStart;
#if WITH_EDITOR
    const bool WasPoster=Shot.Poster;
#endif
    if (!Shot.Update(M,Local,LocalSide(1-M.Team)))
    {
#if WITH_EDITOR
        if (Proof && WasVisible)
            UE_LOG(LogTemp,Display,TEXT("DUNK_LENS restored frame=%d live=%.3f reset=%.3f"),Regulation.Frame,M.Live,M.ResetAge);
#endif
        return;
    }
    const int I=Shot.Actor;
    const V2 Goal=M.Rim(M.TeamOf(I));
    const FVector Rim(Goal,M.T.RimHeight);
    const double Sign=FMath::Sign(Goal.X);
    const V2 Feet=M.A[I].P;
    const double Rise=FMath::Max(0.,.005*(Players[I]->GetSocketLocation("foot_l").Z+
        Players[I]->GetSocketLocation("foot_r").Z));
    const FVector Centre(Feet,Rise+1.12);
    const FVector Aim=FMath::Lerp(Centre,Rim,.44);
    const double Follow=1.-FMath::Exp(-FMath::Max(0.f,Dt)*14.);
    if (!Shot.HoldSlamPose) Shot.Focus=WasVisible ? FMath::Lerp(Shot.Focus,Aim,Follow) : Aim;
    int32 W=0,H=0;
    PlayerOwner->GetViewportSize(W,H);
    const double TanX=FMath::Tan(FMath::DegreesToRadians(Shot.FovDeg*.5));
    const double TanY=TanX/(H>0 ? double(W)/H : 16./9.);
    const double Attack=Sign>0 ? 0. : 180.;
    const double ApproachSide=M.DunkDir.Y*Sign>0 ? -1. : 1.;
    const double Angles[]={Attack+ApproachSide*54,Attack-ApproachSide*54,Attack+ApproachSide*32};
    // Fit in lens space, including the visible ball and the high hand at the apex.
    auto Distance=[&](double Yaw)
    {
        const FRotator Lens(-9,Yaw,0);
        double D=6.9;
        auto Include=[&](FVector P,double Margin)
        {
            const FVector Q=Lens.UnrotateVector(P-Shot.Focus);
            D=FMath::Max(D,FMath::Max((FMath::Abs(Q.Y)+Margin)/(.9*TanX),
                (FMath::Abs(Q.Z)+Margin)/(.78*TanY))-Q.X);
        };
        Include(Rim,.48);
        Include(FVector(Feet,Rise),.12);
        Include(Players[I]->GetSocketLocation("head")*.01,.28);
        if (M.Phase==EPlay::Dunk)
        {
            Include(VisualBall,.21);
            for (FName Hand:{FName("ball_socket_l"),FName("ball_socket_r")})
                Include(Players[I]->GetSocketLocation(Hand)*.01,.12);
        }
        if (Shot.Poster && M.IsPlayer(M.PosterDefender))
            Include(FVector(M.A[M.PosterDefender].P,1.35),.48);
        return D;
    };
    auto TryAngle=[&](double Yaw)
    {
        const double Needed=Distance(Yaw);
        const double D=WasVisible ? FMath::Max(Needed,FMath::Lerp(Shot.Radius,Needed,Follow)) : Needed;
        const FVector Eye=Shot.Focus-FRotator(-9,Yaw,0).Vector()*D;
        if (!DunkLens::Clear(GetWorld(),M,I,Eye,Shot.Focus,Rim)) return false;
        Shot.Radius=D;
        Shot.Yaw=Yaw;
        return true;
    };
    bool Found=Shot.HoldSlamPose || (WasVisible && TryAngle(Shot.Yaw));
    for (double Angle:Angles)
        if (!Found) Found=TryAngle(Angle);
    if (!Found)
    {
        // An occluded angle never shown on screen should not spend the cooldown.
        if (!WasVisible) Shot.LastStart=PreviousStart;
#if WITH_EDITOR
        if (Proof) UE_LOG(LogTemp,Display,TEXT("DUNK_LENS occluded frame=%d"),Regulation.Frame);
#endif
        Shot.Stop();
        return;
    }
    // Orbit out around the moving focus. Both endpoints stay on the same
    // side of the backboard. The ordinary camera keeps tracking underneath.
    auto* Lens=CastChecked<UCourtCameraComponent>(Cam->GetCameraComponent());
    const double T=1-Shot.Weight;
    const FVector Rail=Cam->GetActorLocation()*.01;
    const FRotator Normal=Cam->GetActorRotation();
    const FRotator Close(-9,Shot.Yaw,0);
    const FRotator Rotation=Close+(Normal-Close).GetNormalized()*T;
    FVector Pivot=Shot.Focus;
    double Radius=Shot.Radius;
    if (M.TeamSize==3 && M.Phase==EPlay::Inbound && M.A[I].LandingSpan>0)
    {
        // Keep the clear angle and lower the frame with the descent so the
        // floor stays above the score banner when the feet touch down.
        const double Down=FMath::SmoothStep(0.,1.,1.-M.A[I].Landing/M.A[I].LandingSpan);
        Pivot.Z=FMath::Lerp(Pivot.Z,Rim.Z*.5,Down);
        Radius=FMath::Lerp(Radius,FMath::Max(Radius,(Rim.Z*.5+.15)/(.66*TanY)),Down);
    }
    const FRotator End=(Pivot-Rail).Rotation();
    const FRotator Arc=Close+(End-Close).GetNormalized()*T;
    const FVector Eye=Pivot-Arc.Vector()*FMath::Lerp(Radius,FVector::Dist(Rail,Pivot),T);
    Lens->CourtNearCm=FMath::Lerp(8.,FMath::Max(8.,double(Lens->CourtNearCm)),T);
    Lens->SetFieldOfView(FMath::Lerp(double(Shot.FovDeg),double(Lens->FieldOfView),T));
    Cam->SetActorLocationAndRotation(Eye*100,Rotation);
#if WITH_EDITOR
    if (Proof && (!WasVisible || WasPoster!=Shot.Poster || Regulation.Frame%6==0))
        UE_LOG(LogTemp,Display,TEXT("DUNK_LENS frame=%d live=%.3f poster=%d clip=%s yaw=%.1f distance=%.2f fov=%.1f weight=%.3f"),
            Regulation.Frame,M.Live,int(Shot.Poster),*PowerDunks::ClipName(M.DunkIndex).ToString(),
            Shot.Yaw,Shot.Radius,Lens->FieldOfView,Shot.Weight);
#endif
}

#if WITH_EDITOR
// Three isolated editor takes. Stage the lanes and select the take, then use
// Launch and the live block/score path. Never force PosterLocked or the lens.
void ACourtHUD::DunkHighlightProof(int Case)
{
    const int N=Regulation.Frame;
    const int Mark=M.First(1);
    const V2 Dir=V2(1,0).GetRotated(Case==1 ? -14. : Case==2 ? 24. : -26.);
    auto& P=M.A[0];
    auto& D=M.A[Mark];
    if (N==0)
    {
        Auto=false;
        M.Human=Case==1 ? 1 : 0;
        M.Selected=Case==1 ? Mark : 0;
        M.LocalTeams=true;
        for (int J:M.Players())
        {
            M.Cpu[J]=false;
            M.A[J].Velocity={};
            M.A[J].Face=J<Mark ? Dir : -Dir;
            M.A[J].P=M.Rim(0)-V2(J<Mark ? 5.6 : 3.4,J%3==1 ? -5.4 : 5.4);
        }
        P.P=M.Rim(0)-Dir*6.4;
        D.P=M.Rim(0)-(Case==1 ? Dir*1.65 : V2(1.,Case==2 ? -2.2 : 2.2));
        M.Gain(0);
        P.Fuel=M.T.MaxTurbo;
        D.Fuel=M.T.MaxTurbo*.2f;
        CourtView.Facing=INDEX_NONE;
    }
    for (int J:M.Players()) M.Script[J]={};
    if (M.Phase==EPlay::Carry && M.Owner==0 && N<120)
    {
        const double Gap=V2::Distance(P.P,M.Rim(0));
        if (Gap>3.48)
        {
            M.Script[0].Move=Dir;
            M.Script[0].Turbo=true;
            return;
        }
        P.Finish=EFinish::Power;
        const int Take=Case==1 ? PowerDunks::TrackFor("Dunk_B",Gap) : Case==2 ? 0 : 2;
        M.Launch(0,false,Take);
        ActivePower=M.DunkTrack() ? -1 : M.DunkIndex;
        if (Case==1 && M.DunkTrack())
            D.P=V2(M.DunkTrack()->World(M.DunkStart,M.DunkDir,D.ForwardRig,M.DunkTrack()->Impact,true));
        UE_LOG(LogTemp,Display,TEXT("DUNK_LENS launch case=%d frame=%d distance=%.3f duration=%.3f"),Case,N,Gap,M.Duration);
    }
    if (M.Phase==EPlay::Dunk && Case==1 && M.DunkTrack() && !M.PosterLocked && !D.Air)
        M.Script[Mark].Jump=M.Elapsed>=M.DunkTrack()->Impact-(M.T.BlockStart+M.T.BlockEnd)*.5f;
}
#endif
