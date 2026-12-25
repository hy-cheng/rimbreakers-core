#include "CourtCamera.h"
#include "Hoops.h"
#include "CourtCameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"

V2 FCourtSticks::Move(V2 Raw,const FCameraBasis& View)
{
    // Anchor at the last sample before yaw started moving. Compare cumulative
    // deflection with that anchor, so a gradual change also releases the hold.
    if (!View.bHoldInputBasisThroughFlip || Raw.Size()<View.Neutral || Previous.IsNearlyZero())
        Anchor={};
    else if (Anchor.IsNearlyZero() && !FMath::IsNearlyEqual(HeldYaw,View.Yaw))
        Anchor=Previous;
    if (!Anchor.IsNearlyZero() && (Anchor|Raw.GetSafeNormal())<FMath::Cos(FMath::DegreesToRadians(double(View.ReleaseDeg)))-UE_SMALL_NUMBER)
        Anchor={};
    if (Anchor.IsNearlyZero()) HeldYaw=View.Yaw;
    Previous=Raw.Size()<View.Neutral ? V2::ZeroVector : Raw.GetSafeNormal();
    return Raw.GetRotated(HeldYaw+90);
}

void FCourtSticks::Read(FMatch& M,int I,FCommands& C,V2 Right,float Dt,bool Keyboard,const FCameraBasis& View)
{
    C.Move=Move(C.Move,View); // includes pass aim, defensive slide and lockdown
    // Winding is invariant under a fixed rotation. Decode the circle on screen
    // so camera motion cannot add arc. SpinDirection already returns world space.
    if (M.IsPlayer(I) && M.Gestures[I].First.IsNearlyZero()) FlickYaw=View.Yaw;
    M.ReadStick(I,Right,Dt,Keyboard,C);
    if (!C.Spin) C.Flick=C.Flick.GetRotated((View.bHoldInputBasisThroughFlip ? FlickYaw : View.Yaw)+90);
}

void FCourtCamera::Load(int32 PerTeam)
{
    *this={};
    TeamSize=PerTeam;
    Mode=DefaultMode(TeamSize);
    constexpr auto Section=TEXT("BehindPlay");
    auto Read=[&](const TCHAR* Key,float& Value,float Min,float Max)
    {
        GConfig->GetFloat(Section,Key,Value,GGameIni);
        Value=FMath::Clamp(Value,Min,Max);
    };
    Read(TEXT("ForegroundM"),ForegroundM,0,14);
    Read(TEXT("NearPaddingM"),NearPaddingM,1,4);
    Read(TEXT("RailMinM"),RailMinM,0,10);
    Read(TEXT("RailMaxM"),RailMaxM,RailMinM,30);
    Read(TEXT("SetbackM"),SetbackM,8,20);
    if (TeamSize==3)
    {
        Read(TEXT("Setback3M"),SetbackM,8,20);
#if WITH_EDITOR
        // QAPlan changes the command line between takes without reloading ini files.
        // Keep the baseline override local to this view and this take.
        FString Plan;
        float Baseline=0;
        if (FParse::Value(FCommandLine::Get(),TEXT("-QAPlan="),Plan) &&
            FParse::Value(FCommandLine::Get(),TEXT("-ini:Game:[BehindPlay]:Setback3M="),Baseline))
            SetbackM=FMath::Clamp(Baseline,8.f,20.f);
#endif
    }
    Read(TEXT("HeightM"),HeightM,6,12);
    Read(TEXT("PitchDeg"),PitchDeg,15,40);
    Read(TEXT("FovDeg"),FovDeg,40,80);
    Read(TEXT("TrackS"),TrackS,.01f,1);
    Read(TEXT("Lateral"),Lateral,0,1);
    if (TeamSize==3) Read(TEXT("Lateral3"),Lateral,0,1);
    Read(TEXT("ShotTrackS"),ShotTrackS,.01f,2);
    Read(TEXT("Top"),Top,.05f,.32f);
    Read(TEXT("ApexM"),ApexM,1,4);
    Read(TEXT("AirPullM"),AirPullM,0,4);
    Read(TEXT("AirLeadS"),AirLeadS,.05f,.6f);
    Read(TEXT("FlipS"),FlipS,.5f,2);
    Read(TEXT("ConfirmS"),ConfirmS,0,.6f);
    Read(TEXT("HalfCourtM"),HalfCourtM,0,6);
    Read(TEXT("WaitS"),WaitS,ConfirmS,2);
    Read(TEXT("SettleS"),SettleS,0,1);
    Read(TEXT("HoldNeutral"),Basis.Neutral,.05f,.5f);
    Read(TEXT("HoldReleaseDeg"),Basis.ReleaseDeg,5,150);
    GConfig->GetBool(Section,TEXT("bHoldInputBasisThroughFlip"),Basis.bHoldInputBasisThroughFlip,GGameIni);
    Highlight.Load();
    FString Saved;
    GConfig->GetString(TEXT("Rimbreakers"),ConfigKey(TeamSize),Saved,GGameUserSettingsIni);
    if (Saved==TEXT("BehindPlay")) Mode=ECourtCameraMode::BehindPlay;
    if (Saved==TEXT("Broadcast")) Mode=ECourtCameraMode::Broadcast;
    if (FParse::Param(FCommandLine::Get(),TEXT("BehindPlayCamera"))) Mode=ECourtCameraMode::BehindPlay;
    if (FParse::Param(FCommandLine::Get(),TEXT("BroadcastCamera"))) Mode=ECourtCameraMode::Broadcast;
}

void FCourtCamera::SetMode(ECourtCameraMode Value)
{
    Mode=Value;
    Facing=INDEX_NONE;
    Basis.Yaw=-90;
    GConfig->SetString(TEXT("Rimbreakers"),ConfigKey(TeamSize),
        IsBehindPlay() ? TEXT("BehindPlay") : TEXT("Broadcast"),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

void FCourtCamera::Advance(const FMatch& M,double Dt)
{
    if (Dt>0 && (M.LegendaryFrozen() || M.Paused)) return;
    AdvanceEnd(M.Team,M.Phase==EPlay::Inbound,M.Phase==EPlay::Loose,M.Ball.X,Dt);
}

void FCourtCamera::AdvanceEnd(int AttackEnd,bool Inbound,bool Loose,double BallX,double Dt)
{
    if (Facing==INDEX_NONE || Dt<=0)
    {
        Facing=AttackEnd;
        Progress=PitchRecovery=1;
        Pitch=TurnPitch=PitchDeg;
        Pending=Lock=Air=0;
        Basis.Yaw=Facing ? -180 : 0;
        return;
    }
    Lock=FMath::Max(0.,Lock-Dt);
    if (Progress>=1)
    {
        Pending=Facing==AttackEnd || Loose ? 0 : Pending+Dt;
        const bool Crossing=(AttackEnd ? -BallX : BallX)>=-HalfCourtM;
        if (Pending<=0 || Lock>0 || Pending<ConfirmS || (!Inbound && !Crossing && Pending<WaitS)) return;
        // Sweep from the opposite sideline so the handler gains depth at
        // mid-turn. Keep the sign even if play crosses the lane during the arc.
        TurnYaw=Basis.Yaw;
        TurnDelta=(Target.Y>0 ? 180. : -180.)*(AttackEnd ? 1. : -1.);
        // A close-up can outlast half the turn. Meet it on the same side
        // so the return never crosses the shortest-arc yaw discontinuity.
        if (TeamSize==3 && Inbound && Highlight.Visible)
            TurnDelta=FRotator::NormalizeAxis(Highlight.Yaw-TurnYaw)>0 ? 180. : -180.;
        TurnPitch=Pitch;
        PitchRecovery=0;
        Facing=AttackEnd;
        Progress=Pending=0;
#if WITH_EDITOR
        ++Flips;
#endif
    }
    Progress=FMath::Min(1.,Progress+Dt/FlipS);
    const double Blend=FMath::SmoothStep(0.,1.,Progress);
    Basis.Yaw=TurnYaw+TurnDelta*Blend;
    if (Progress>=1) Lock=SettleS;
}

void FCourtCamera::Frame(const FMatch& M,double Dt,double Aspect,TConstArrayView<FVector> Points)
{
    if (Facing!=INDEX_NONE && Dt>0 && (M.LegendaryFrozen() || M.Paused)) return;
    const bool Carry=M.Phase==EPlay::Carry || M.Phase==EPlay::Tell || M.Phase==EPlay::Dunk;
    FramePlay(M.Team,M.Phase==EPlay::Inbound,M.Phase==EPlay::Loose,
        M.Phase==EPlay::Dunk || M.Alley.Valid() || M.OopFinish,M.Phase==EPlay::Shot,
        Carry ? M.A[M.Owner].P : (Points.IsEmpty() ? M.Ball : V2(Points[0])),
        M.Rim(0).X,M.T.RimHeight,Dt,Aspect,Points);
}

void FCourtCamera::FramePlay(int AttackEnd,bool Inbound,bool Loose,bool Finish,bool Shot,V2 Ground,
    double RimX,double RimZ,double Dt,double Aspect,TConstArrayView<FVector> Points)
{
    const bool Snap=Dt<=0 || Facing==INDEX_NONE;
    // The reference trails the break past the near glass, then stops short
    // of centre on the drive. A small truck follows wide cuts without yaw.
    const double Follow=Snap ? 1 : 1-FMath::Exp(-Dt/(Shot ? ShotTrackS : TrackS));
    Target+=(Ground-Target)*Follow;
    if (Progress>=1) PitchRecovery=FMath::Min(1.,PitchRecovery+Dt/AirLeadS);
    AdvanceEnd(AttackEnd,Inbound,Loose,Ground.X,Dt);
    Air=FMath::Clamp(Air+(Finish ? 1 : -1)*(Snap ? 1 : Dt/AirLeadS),0.,1.);
    const double Lift=FMath::SmoothStep(0.,1.,Air);
    const double Direction=Facing ? -1. : 1.;
    // Both rail endpoints follow the same damped pivot. Easing their radii
    // along with yaw preserves the tracking velocity at either end of the arc.
    auto Radius=[&](double Sign)
    {
        const double Along=Sign*Target.X;
        const double Back=FMath::Clamp(FMath::Max(double(RailMinM),SetbackM-Along)
            +AirPullM*Lift,double(RailMinM),double(RailMaxM));
        return Back+Along;
    };
    const double Distance=FMath::Lerp(Radius(-Direction),Radius(Direction),FMath::SmoothStep(0.,1.,Progress));
    const V2 Axis=Basis.World({0,-1});
    Eye=FVector(V2(Target.X,Lateral*Target.Y)-Distance*Axis,HeightM);
    if (PitchRecovery<=0)
    {
        Pitch=TurnPitch;
        return;
    }
    Pitch=PitchDeg;
    if (Lift>0 || Shot)
    {
        const double Upper=FMath::Atan(FMath::Tan(FMath::DegreesToRadians(FovDeg*.5))*(1-2*Top)/Aspect);
        auto Clear=[&](FVector P)
        {
            const double Depth=V2(P-Eye)|Axis;
            if (Depth>0)
                Pitch=FMath::Min(Pitch,FMath::RadiansToDegrees(Upper+FMath::Atan2(HeightM-P.Z,Depth)));
        };
        if (Lift>0) Clear(FVector(Direction*RimX,0,RimZ+ApexM*Lift));
        for (const FVector& P:Points) Clear(P);
    }
    Pitch=FMath::Lerp(TurnPitch,Pitch,FMath::SmoothStep(0.,1.,PitchRecovery));
}

double FCourtCamera::ClipPlane(TConstArrayView<FVector> Points) const
{
    // Inbound views can look through the near tunnel and overhead end lights.
    // Bring the plane back toward the lens if anyone enters the foreground.
    const FVector Look=FRotator(-Pitch,Basis.Yaw,0).Vector();
    // Include sideline fixtures while the orbit is outside the playing area.
    const double Outside=FMath::Max(FMath::Abs(Eye.X)-SetbackM,FMath::Abs(Eye.Y)-SetbackM*.5);
    double NearM=FMath::Clamp(Outside,0.,double(ForegroundM));
    for (const FVector& P:Points) NearM=FMath::Min(NearM,((P-Eye)|Look)-NearPaddingM);
    return FMath::Max(0.,NearM);
}

FCameraBasis ACourtHUD::ActiveBasis() const
{
    FCameraBasis View=CourtView.Basis;
    // Cinematic close-ups never redirect live input or consume the held-stick latch.
    if (!CourtView.Highlight.Visible) View.Yaw=Cam->GetActorRotation().Yaw;
    return View;
}

void ACourtHUD::SetCameraMode(ECourtCameraMode Mode)
{
    CourtView.Highlight.Stop();
    CourtView.SetMode(Mode);
    Headroom.Lift=Headroom.Velocity=0;
    TrackCamera(0);
}

void ACourtHUD::TrackBehindPlay(float Dt)
{
    int32 W=0,H=0;
    PlayerOwner->GetViewportSize(W,H);
    TArray<FVector,TInlineAllocator<6>> Points;
    Points.Add(VisualBall+FVector(0,0,.14));
    // Let the weak side leave frame. A pass, shot or loose ball takes
    // over the same damped target until a player controls it again.
    if (M.Phase==EPlay::Carry || M.Phase==EPlay::Tell || M.Phase==EPlay::Dunk)
    {
        const int I=M.Owner;
        const auto* Body=Players[I].Get();
        Points.Add(FVector(M.A[I].P,0));
        Points.Add(Body->GetSocketLocation("head")*.01+FVector(0,0,.28));
        for (FName Grip:{FName("ball_socket_l"),FName("ball_socket_r")})
            Points.Add(Body->GetSocketLocation(Grip)*.01+FVector(0,0,.14));
    }
    CourtView.Frame(M,Dt,W>0 && H>0 ? double(W)/H : 16./9.,Points);
    CastChecked<UCourtCameraComponent>(Cam->GetCameraComponent())->CourtNearCm=100*CourtView.ClipPlane(Points);
    Cam->GetCameraComponent()->SetFieldOfView(CourtView.FovDeg);
    Cam->SetActorLocationAndRotation(CourtView.Eye*100,FRotator(-CourtView.Pitch,CourtView.Basis.Yaw,0));
    // The near stanchion would otherwise mask the inbounder. HiddenInGame
    // leaves the goal repair/animation system's independent visibility intact.
    for (int I=0;I<Goals.Num();++I)
        Goals[I]->SetHiddenInGame((M.Rim(I)|CourtView.Basis.World({0,-1}))<0 && CourtView.Eye.X*M.Rim(I).X>0);
    if (TraceCamera)
        UE_LOG(LogTemp,Display,TEXT("COURTVIEW live=%.3f eye=%s yaw=%.2f pitch=%.2f"),M.Live,*CourtView.Eye.ToString(),CourtView.Basis.Yaw,CourtView.Pitch);
}

#if WITH_EDITOR
void ACourtHUD::BehindPlayProof(float Dt)
{
    // Matched 3v3 QA takes. Stage only the start, then run the same transition
    // and half-court shot through normal movement, braking and shot handling.
    FString Plan;
    if (M.TeamSize==3 && FParse::Value(FCommandLine::Get(),TEXT("-QAPlan="),Plan))
    {
        const int N=Regulation.Frame;
        if (N==0)
        {
            const V2 Start[]={{-5,0},{-4.8,-4.5},{-4.6,4.5},{-3.8,1.4},{-2,-3.2},{-1.5,3.2}};
            for (int I:M.Players())
            {
                M.A[I].P=Start[I];
                M.A[I].Velocity={};
                M.A[I].Face={1,0};
            }
            M.Gain(0);
            CourtView.Facing=INDEX_NONE;
        }
        Auto=false;
        Seats.Reset(3);
        Seats.Move(1,-1);
        Seats.Move(2,1);
        Seats.Devices[1].Connected=Seats.Devices[2].Connected=true;
        Seats.Enabled=true;
        Seats.Route(M,Dt,ActiveBasis());
        const double StopX[]={2.4,4.5,5.2,4.4,6.,6.5};
        for (int I:M.Players())
        {
            M.Cpu[I]=false;
            auto& Cmd=M.Script[I];
            Cmd={};
            const double Remaining=StopX[I]-M.A[I].P.X;
            Cmd.Turbo=Remaining>2.;
            if (Remaining>.12) Cmd.Move={FMath::Min(1.,Remaining*.65),0};
        }
        M.Script[0].Shoot=N==196;
        return;
    }
    // Feed one off-ball player a held down stick toward the new basket on
    // the first live change of ends. All other commands stay with the AI.
    if (CourtView.TeamSize!=2) return;
    if (CourtView.Runner==INDEX_NONE && M.Team!=CourtView.Facing && CourtView.Progress==1 && CourtView.Lock<=0 &&
        M.Phase==EPlay::Carry && !M.A[M.Owner^1].Down)
    {
        CourtView.Runner=M.Owner^1;
        UE_LOG(LogTemp,Display,TEXT("COURTVIEW hold start frame=%d runner=%d"),Regulation.Frame,CourtView.Runner);
    }
    if (CourtView.Runner==INDEX_NONE || CourtView.HeldS<0) return;
    CourtView.HeldS+=Dt;
    const bool Done=CourtView.HeldS>CourtView.WaitS+CourtView.FlipS+.55;
    M.LocalTeams=!Done;
    for (int I:M.Players()) M.Cpu[I]=I!=CourtView.Runner || Done;
    auto& Cmd=M.Script[CourtView.Runner];
    Cmd={};
    Cmd.Move=DirectSticks.Move(Done ? V2::ZeroVector : V2(0,1),ActiveBasis());
    if (Done)
    {
        CourtView.HeldS=-1;
        UE_LOG(LogTemp,Display,TEXT("COURTVIEW hold end frame=%d"),Regulation.Frame);
    }
}

void ACourtHUD::MeasureCamera()
{
    if (M.Harness && (Regulation.Finished || !Regulation.Frame)) return;
    if (!M.Harness && (Menu || M.Paused || M.Phase==EPlay::Final)) return;
    int32 W=0,H=0;
    PlayerOwner->GetViewportSize(W,H);
    auto Visible=[&](FVector Cm)
    {
        V2 Pixel;
        return PlayerOwner->ProjectWorldLocationToScreen(Cm,Pixel) &&
            Pixel.X>=0 && Pixel.X<W && Pixel.Y>=0 && Pixel.Y<H;
    };
    const bool BallOn=Visible(VisualBall*100);
    const bool Carry=M.Phase==EPlay::Carry || M.Phase==EPlay::Tell || M.Phase==EPlay::Dunk;
    bool HandlerOn=Carry && Players.IsValidIndex(M.Owner);
    if (HandlerOn)
        for (FName Socket:{FName("foot_l"),FName("foot_r"),FName("head"),FName("ball_socket_l"),FName("ball_socket_r")})
            HandlerOn&=Visible(Players[M.Owner]->GetSocketLocation(Socket));
    const bool Tracked=HandlerOn || BallOn;
    const double X=Carry ? M.A[M.Owner].P.X : VisualBall.X;
    const bool Frontcourt=(M.Team ? -X : X)>=0 && M.Phase!=EPlay::Inbound;
    const bool RimOn=Visible(FVector(M.Rim(M.Team),M.T.RimHeight)*100) &&
        Goals.IsValidIndex(M.Team) && !Goals[M.Team]->bHiddenInGame && Goals[M.Team]->IsVisible();
    if (TraceCamera)
        UE_LOG(LogTemp,Display,TEXT("COURTVIEW sample=%d tracked=%d frontcourt=%d rim=%d runnerX=%.2f players=%d behind=%d ball=%d team=%d owner=%d pass=%d carry=%d handler=%d"),
            M.Harness ? Regulation.Frame : CourtView.Frames+1,int(Tracked),int(Frontcourt),int(RimOn),
            CourtView.HeldS>0 ? M.A[CourtView.Runner].P.X : 0.,M.PlayerCount(),int(CourtView.IsBehindPlay()),
            int(BallOn),M.Team,M.Owner,int(M.Phase==EPlay::Pass),int(Carry),int(HandlerOn));
    // Record() requests frame N before the harness advances to N+1 for DrawHUD.
    const int CaptureFrame=Regulation.Frame-1;
    if (TraceCamera && M.Harness && M.TeamSize==3 && (CaptureFrame==53 || CaptureFrame==209) &&
        FParse::Param(FCommandLine::Get(),TEXT("BehindPlayHoldProof")))
    {
        int Bodies=0,Rings=0;
        for (int I:M.Players())
        {
            const auto* Body=Players[I].Get();
            if (!Body) continue;
            if (Visible(Body->GetSocketLocation("head")) && Visible(Body->GetSocketLocation("foot_l")) &&
                Visible(Body->GetSocketLocation("foot_r"))) Bodies|=1<<I;
            const double Radius=.5*RingTheme.DiameterCm*Body->GetComponentScale().X;
            bool Inside=true;
            for (double XSign:{-1.,1.})
            for (double YSign:{-1.,1.})
                Inside&=Visible(FVector(M.A[I].P*100+V2(XSign,YSign)*Radius,RingTheme.HeightCm));
            if (Inside) Rings|=1<<I;
        }
        const auto& P=M.A[M.Owner];
        const FVector EyeM=Cam->GetActorLocation()*.01;
        const FRotator Rotation=Cam->GetActorRotation();
        UE_LOG(LogTemp,Display,TEXT("COURTBOOM frame=%d sample=%d live=%.3f time=%.3f clock=%.3f owner=%d x=%.3f vx=%.3f hold=%.3f cue=%d setback=%.2f fov=%.2f eyeX=%.3f eyeY=%.3f eyeZ=%.3f pitch=%.2f yaw=%.2f players=%d rings=%d p1=%d p2=%d ball=%d rim=%d handler=%d"),
            CaptureFrame,Regulation.Frame,M.Live,M.Time,M.Clock,M.Owner,P.P.X,P.Velocity.X,P.Hold,int(P.ShotCue()),
            CourtView.SetbackM,Cam->GetCameraComponent()->FieldOfView,EyeM.X,EyeM.Y,EyeM.Z,Rotation.Pitch,Rotation.Yaw,
            Bodies,Rings,Seats.SelectedFor(1),Seats.SelectedFor(2),int(BallOn),int(RimOn),int(HandlerOn));
    }
    ++CourtView.Frames;
    CourtView.Tracked+=Tracked;
    CourtView.Frontcourt+=Frontcourt;
    CourtView.RimVisible+=Frontcourt && RimOn;
}
#endif
