#include "RimStride.h"
#include "ArmRate.h"
#include "UpperMotion.inl"
#include "CourtReport.h"
#include "Match.h"
#include "GuardFootwork.inl"
#include "Animation/BlendSpace.h"
#include "OffBallStride.h"
#include "WalkTrace.inl"
#include "OpticalStride.inl"
#include "PostTrace.inl"
#include "PostMotion.h"
#include "LightsOut.h"
#include "CarryBounce.h"
#include "ShotGather20.h"
#include "OffenseView.h"
#include "JumpPassView.h"
#include "ContestedLayupView.h"
#include "SecondaryMotion.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/PackageName.h"
#include "CourtPlayback.inl"

namespace ShotGather20
{
struct FSample { FVector Grip, RightPole, LeftPole; };
#include "ShotGather20.inl"
}

namespace
{
// Filter only the clip mix. Court displacement and the dribble beat still
// advance the shared phase, including when a pressure modifier changes.
struct FTravelMix
{
    float Speed=0;
    bool Fast=false;
    void Update(float Raw,float Dt,float Boundary,bool Reset)
    {
        Speed=Reset ? Raw : FMath::Lerp(Speed,Raw,1.f-FMath::Exp(-Dt/.065f));
        const float Margin=Reset ? 0.f : (Fast ? -.10f : .10f);
        Fast=Speed>Boundary+Margin;
    }
};

struct FStepLock
{
    FVector Anchor = FVector::ZeroVector;
    FVector LastGoal = FVector::ZeroVector;
    FQuat Sole = FQuat::Identity;
    FVector Release = FVector::ZeroVector;
    float Swing=0;
    // Count the descending part already spent in contact against the
    // support window. Keep that offset through lift so U never goes back.
    float Early=0;
    float Duty(float Contact) const { return Contact-FMath::Min(Early,.4f*Contact); }
    // The descending sole can touch down one tick before gait phase wraps.
    // Acquire at that world position so the next tick cannot move the plant.
    bool TouchDown(FVector& Goal,double FloorZ,float Progress,const FQuat& Rotation,double ToeDrop=0)
    {
        if (Progress<=.5f || Goal.Z>FMath::Max(13.,7.+ToeDrop) || Swing>0) return false;
        Goal.Z=FloorZ;
        Goal=PlantGoal(Goal,Rotation,true,FVector::ZeroVector);
        return true;
    }
    // The sole can still be loaded after the ankle starts rising.
    // Keep its horizontal position through toe-off and acquire at first
    // contact on descent, including clips with a pitched forefoot.
    bool DriveContact(FVector& Goal,double FloorZ,double ToeDrop,float Progress,const FQuat& Rotation)
    {
        if (Progress<=.5f && Goal.Z<=FMath::Max(13.,7.+ToeDrop))
        {
            Goal.X=Release.X;
            Goal.Y=Release.Y;
        }
        return TouchDown(Goal,FloorZ,Progress,Rotation,ToeDrop);
    }
    FVector PlantGoal(const FVector& Foot,const FQuat& Rotation,bool Contact,const FVector& Lead)
    {
        if (Contact && (!Valid || !Held))
        {
            Anchor=Foot+Lead;
            Sole=Rotation;
        }
        Held=Contact;
        return Held ? Anchor : Foot;
    }
    // Early heel contact can put the anchor over 40 cm behind the hips
    // on the very tick of toe-off. A timed stance adjustment there would
    // race ahead of the gait, then rewind to mid-swing after 100 ms.
    void LiftOff(bool MovingStride,bool Replant)
    {
        Release=LastGoal;
        Swing=!MovingStride && Replant ? .10f : 0.f;
        Held=false;
    }
    // A shuffle and a forward stride have different track widths and
    // fore-aft reach. Catch up in flight instead of teleporting across
    // tracks. Allow twice court speed for the returning foot, with room
    // for a lateral swing at jog pace. Never filter a planted anchor or
    // delay the sole's vertical contact clock.
    FVector SwingTarget(FVector Target,float Speed,float Dt) const
    {
        if (!Valid || Held || Dt<=0) return Target;
        const float Budget=FMath::Max(900.f,200.f*Speed)*Dt;
        const FVector Delta=Target-LastGoal;
        const FVector Planar=FVector(Delta.X,Delta.Y,0).GetClampedToMaxSize(Budget);
        return FVector(LastGoal.X+Planar.X,LastGoal.Y+Planar.Y,Target.Z);
    }
    void ResumeTravel()
    {
        // The route mask belongs to the outgoing clip. A held ankle can
        // stay anchored if gait agrees, otherwise lift off from here.
        Release=LastGoal;
        Swing=Early=0;
    }
    void SettleAtRest(const FVector& Landing)
    {
        // A low free foot can still be far from the stance after a cut.
        // Bridge that gap before anchoring, just as for a raised foot.
        if (Valid && !Held && Swing<=0 &&
            (LastGoal.Z>Landing.Z+1 || FVector::Dist2D(LastGoal,Landing)>5.))
        {
            Release=LastGoal;
            Swing=.10f;
        }
    }
    bool Valid = false;
    bool Held = false;
};

namespace CourtHeight
{
    // Keep the donor's vertical excursion relative to the destination bind.
    // CMU 16_21 and 16_36 average about 76 cm above the support ankle.
    inline double Travel(double BindZ,double DonorZ,double RigScale)
    {
        return .96*BindZ+(DonorZ-76.)*RigScale;
    }

    inline double Minimum(double BindZ,bool Stance)
    {
        return BindZ*(Stance?.86:.90);
    }

    inline FVector Limit(FVector Shift,double CurrentZ,double BindZ,bool Stance)
    {
        Shift.Z=FMath::Max(Shift.Z,Minimum(BindZ,Stance)-CurrentZ);
        const FVector Horizontal(Shift.X,Shift.Y,0);
        return Horizontal.GetClampedToMaxSize(7.)+FVector(0,0,Shift.Z);
    }

    inline bool Healthy(double BindZ,double HipZ,double LeftZ,double RightZ)
    {
        return BindZ>0 && HipZ>=.82*BindZ && LeftZ>=.24*BindZ && RightZ>=.24*BindZ;
    }
}

struct FStrideProxy final : FAnimInstanceProxy
{
    FStrideProxy() = default;
    explicit FStrideProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}
    struct FSample
    {
        UAnimSequence* Sequence = nullptr;
        double Time = 0;
    };
    bool AuditPlayback=false;
    TArray<UAnimSequence*> Evaluated;
    FSample Base, Fast, Arm, Gesture, SwitchHost;
    FSample Borrowed;
    FSample Secondary;
    float SecondaryWeight=0;
    FName PriorAction;
    float CutAge=0, CutWeight=0;
    int32 CutId=0;
    bool CutMirror=false;
    bool WasJabLeft=false;
    float PostFake=-1, JabExit=-1, StopSell=-1, ChaseExit=-1;
    bool ChaseLeft=false;

    FSample TrioTake;
    bool TrioUpper=false;
    static bool TravelOverlay(FName Clip,float Pace,bool Previous)
    {
        // The route's plant mask belongs to its own timeline. Even one
        // blended frame can otherwise latch an airborne sprint ankle.
        const auto& Bands=TravelBands::Get();
        return Pace>=(Previous ? Bands.JogStart : Bands.JogEnd) &&
            (Clip=="Trio_RelocateJog" || Clip=="Trio_RotateSlide" || Clip=="Trio_Closeout" ||
             Clip=="Trio_Backdoor" || Clip=="Trio_VCut" || Clip=="Trio_HelpStunt");
    }
    FTrioMotion::FPose TrioPose;
    float TrioTime=0;
    uint16 MirrorSerial=0;
    TArray<FCompactPoseBoneIndex> MirrorBones;
    TCustomBoneIndexArray<FQuat,FCompactPoseBoneIndex> MirrorRef;

    void MirrorTrio(FCompactPose& Pose)
    {
        const auto& Bones=Pose.GetBoneContainer();
        if (MirrorBones.Num()!=Pose.GetNumBones() || MirrorSerial!=Bones.GetSerialNumber())
        {
            MirrorSerial=Bones.GetSerialNumber();
            MirrorBones.SetNum(Pose.GetNumBones());
            MirrorRef.SetNum(Pose.GetNumBones());
            for (auto J:Pose.ForEachBoneIndex())
            {
                const auto Parent=Bones.GetParentBoneIndex(J);
                const auto& Local=Bones.GetRefPoseTransform(J).GetRotation();
                MirrorRef[J]=Parent.IsValid() ? MirrorRef[Parent]*Local : Local;
                FString Name=Bones.GetReferenceSkeleton().GetBoneName(Bones.MakeMeshPoseIndex(J).GetInt()).ToString();
                auto Other=J;
                if (Name.EndsWith(TEXT("_l")) || Name.EndsWith(TEXT("_r")))
                {
                    Name[Name.Len()-1]=Name.EndsWith(TEXT("_l")) ? 'r' : 'l';
                    const int Mate=Bones.GetPoseBoneIndexForBoneName(FName(*Name));
                    if (Mate!=INDEX_NONE) Other=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mate));
                }
                MirrorBones[J.GetInt()]=Other;
            }
        }
        FAnimationRuntime::MirrorPose(Pose,EAxis::X,MirrorBones,MirrorRef);
    }
    float SpeedBlend=0, GestureBlend=0, Phase=0, Speed=0, Bank=0, Twist=0, Scale=1;
    float Pitch=0, Guarded=0, ShoulderTurn=0, HipSwing=0, MotorSpeed=0;
    CourtPlayback::FPlayer Playback;
    bool HeightGuard=false;
    bool Locomotion=false, ReadyFeet=false, Syncing=false;
    float PlantOffset=0;
    double HeadHeight=0, PriorHeight=0;
    float AirOffset=0, Clock=0, Age=0, Distance=0, Heading=0, Yaw=0, Cooldown=0;
    float OpticalWeight=0, OpticalWalk=0;
    float WalkWeight=0, Contact=.3f, Transition=0, StrideCm=0, Width=0;
    int32 Hand=0, Player=0;
    CarryBounce::FBeat Beat;
    FBlockPose Swat;
    bool ResolveSwat=false;
    FSample TouchTake;
    bool CosmeticHands=false;
    FVector TouchPoint{};
    float TouchWeight=0, TouchSpread=0, JoltLean=0;
    bool HipCheck=false, TouchLeft=false, TouchJolt=false, LateReach=false;
    bool Pump=false, MirrorHandle=false, PostLeft=false, AirSwitch=false;
    int32 PostSerial=-1;
    float PostTime=-1;
    float SquareWeight=0, SquareFrame=0;
    bool SquareGuard=false;
    int32 HandleFreeSide=INDEX_NONE;
    double MarkX=0, MarkY=0, Spread=0, ShieldWeight=0;
    bool Ground=false, Initialized=false, Airborne=false, Audit=false, Legacy=false;
    FName Event, Previous;
    FVector2D Point{}, Velocity{};
    FTransform World;
    TArray<FTransform> Last, Source;
    ArmRate::FHistory Arms[2];
    bool ArmEvaluated=false;
    UpperMotion::FTake OpticalArms;
    UpperMotion::FDribbleStyle DribbleStyle;
    FName ArmClip;
    float ArmDt=0;
    bool ArmCut=false, LimitArms=false, BlockContact=false;
    FTravelMix TravelMix;
    FStepLock Feet[2], PriorFeet[2];
    bool ReturnCross=false, LayGround=false, MirrorLay=false;
    bool DriveSteps=false, LiftBlend=false;

    void AdvanceDriveSteps(float Metres,float Dt,float Mps,float Style)
    {
        // The traced entry is shorter than the run-in. Advance the same
        // court-space support cycle as the approach through the last step.
        const auto Gait=OffBall::Gait(Mps,false,false,0,Scale,Style);
        Width=Gait.Width;
        Contact=Gait.Contact;
        StrideCm=Gait.Cycle;
        ReadyFeet=Lateral=Retreating=false;
        if (Mps>=.25f) Phase=OffBall::Advance(Phase,Metres,StrideCm,Dt);
    }
    bool GuardPose=false, GuardPlant[2]{}, GuardAudit=false;
    float ShuffleRate=0;
    FVector GuardLead{};
    float PivotLeft=0, StepTime=0, BlendDuration=0, BrakeSeconds=0;
    bool PreviousCuts=false;
    bool Support=false, Tracking=false, Running=false, Lateral=false, Retreating=false;
    float Chest=0, ChestOffset=0, UpperWeight=0, Chop=0, CrossStep=0;
    FSample UpperPose, LobArms, ReadyArms, FastArm;
    FSample PassLegs;
    float PassAirWeight=0;
    FSample D06Reach, D06Settle, D06Arms;
    OffenseView::FD06Tail Tail;
    FSample Extension;
    float ExtensionWeight=0;
    bool ExtensionMirror=false;
    FSample RimLayer;
    bool RimMirror=false;
    float RimWeight=0, RimLegWeight=0, DunkFrame=0, LayGrip=0;
    FSample ContestArm, BracePose;
    float Contain=0, BodyUp=0, WallUp=0;
    PostMotion::FTake PostTake;
    FPaintPair::FCue PairCue;
    FSample PowerJoin;
    bool MirrorJoin=false;
    float RecoveryAge=-1;
    FName RecoveryDrop;
    bool DefensiveArms=false;
    float LobWeight=0, ThrowLook=0, ThrowHips=0;
    int32 LobMask=0;

    void Plan(const FMatch& M, int32 I, float Dt, FSample Original,
              const TMap<FName,TObjectPtr<UAnimSequence>>& Library,bool CatchTarget=false)
    {
        const auto& P=M.A[I];
        const bool Throwing=P.PoseTime>0 && (P.Pose=="Pass_Chest" || P.Pose=="Pass_Bounce" || P.Pose=="Pass_Lob");
        const float Follow=Throwing ? FMath::Clamp(P.PoseTime/M.T.Recovery,0.f,1.f) : 0.f;
        ThrowLook=P.Throw.Look*Follow;
        ThrowHips=P.Throw.Hips*Follow;
        LobWeight=0;
        LobArms={};
        if (M.Alley.Valid() && M.Owner==I && M.DunkTrack())
        {
            float Seconds;
            const auto& Layer=M.Alley.Layer(M.Elapsed,M.AlleyRules.LayerRate,Seconds,LobWeight);
            LobMask=Layer.Mask;
            if (const auto* Asset=Library.Find(FName(Layer.Clip)))
                LobArms={Asset->Get(),Seconds};
        }
        const FName Name=Original.Sequence->GetFName();
        const bool LayVisual=Name==OffenseView::DriveHost(P) && !P.LayTake.IsNone() && OffenseView::Lay(P.MoveClip) &&
            (P.Lay || P.PoseTime>0);
        MirrorLay=LayVisual && P.LayLeft && !OffenseView::NativeLay(Name);
        const bool AirPass=Name=="A12_PassReset" && P.JumpPassAge>=0;
        const bool WasLayGround=LayGround;
        LayGround=LayVisual && P.Lay>0 && P.Lay<=M.MoveTiming(P.MoveClip).LaneOpenS+.0001f;
        PassLegs={};
        PassAirWeight=0;
        if (AirPass)
        {
            const auto Exchange=JumpPassView::Sample(P,M.JumpPassReleaseS(),M.PassFacing.ChestDeg);
            MirrorLay=Exchange.Left;
            ThrowLook=Exchange.Look;
            ThrowHips=0;
            LayGround=P.JumpPassAge>=P.JumpPassLandS;
            if (auto* FlightTake=Library.FindRef("OB_Rim_Running").Get())
            {
                PassLegs={FlightTake,Exchange.LegsS};
                PassAirWeight=Exchange.AirWeight;
            }
        }
        D06Reach=D06Settle=D06Arms={};
        Tail={};
        if (LayVisual && Name=="OB_Rim_D06" && !P.Lay && P.LayFollowSpan>0 && !P.Air &&
            (P.Pose=="Layup_L" || P.Pose=="Layup_R"))
        {
            const FName HandTake=P.LayLeft ? FName("Layup_L") : FName("Layup_R");
            auto* ReachTake=Library.FindRef(HandTake).Get();
            auto* LandTake=Library.FindRef("Absorb").Get();
            if (ReachTake && LandTake)
            {
                Tail=OffenseView::D06Tail(P.LayFollowSpan,P.PoseTime);
                const double From=OffenseView::LayReleaseFrame(HandTake)/30.;
                D06Reach={ReachTake,FMath::Lerp(From,double(ReachTake->GetPlayLength()),double(Tail.Reach))};
                D06Settle={LandTake,Tail.Settle*LandTake->GetPlayLength()};
                if (auto* RestTake=Library.FindRef("Ready").Get())
                    D06Arms={RestTake,FMath::Min(double(P.LayFollowSpan-P.PoseTime),double(RestTake->GetPlayLength()))};
                LayGround=Tail.Ground;
            }
        }
        // Short transitions keep the host take's contact and gameplay clocks.
        // Only D10 contributes legs, during the ordinary dunk's planted entry.
        RimLayer={};
        RimWeight=RimLegWeight=0;
        RimMirror=false;
        auto Rim=[&](FName Key,float Alpha,bool Left,bool Legs=false)
        {
            if (Alpha<0 || Alpha>=1 || M.Ultimate || M.PosterLocked || P.Down || P.Stun ||
                !P.FinishClip.IsNone() || Legacy) return;
            if (auto* Take=Library.FindRef(Key).Get())
            {
                RimLayer={Take,Alpha*Take->GetPlayLength()};
                RimMirror=Left;
                RimWeight=FMath::SmoothStep(0.f,.18f,Alpha)*(1-FMath::SmoothStep(.72f,1.f,Alpha));
                if (Legs)
                {
                    // The host opens in the air. Keep the traced pelvis and legs
                    // through both supports, then return to the host in flight.
                    RimLegWeight=1.f-FMath::SmoothStep(11.f,13.f,Alpha*13.f);
                    RimWeight=M.DunkRunRate>1 ? FMath::SmoothStep(4.f,6.f,Alpha*13.f)*RimLegWeight : 0.f;
                }
                const float Weight=FMath::Max(RimWeight,RimLegWeight);
                if (Audit && Weight>0)
                    UE_LOG(LogTemp,Display,TEXT("RIM_LAYER %d %s %.3f %.3f"),I,*Key.ToString(),Alpha,Weight);
            }
        };
        if (LayGround && OffenseView::NativeLay(Name) && P.RunIn.Size()>4.)
            Rim("OB_Rim_D01",P.Lay/M.MoveTiming(P.MoveClip).LaneOpenS,P.LayLeft);
        else if (LayGround && Name=="OB_Power_Lay" && FMath::Abs(P.Lean.Y)>.65)
            Rim("OB_Rim_D08",P.Lay/M.MoveTiming(P.MoveClip).LaneOpenS,P.LayLeft);
        else if (Name=="Dunk_Tomahawk" && I==M.Owner && M.Phase==EPlay::Dunk &&
                 !M.DunkTrack() && !M.Ultimate && !M.PosterLocked)
        {
            LayGround=Original.Time<OffenseView::TomahawkLaunchS;
            DunkFrame=OffenseView::TomahawkFrame(float(Original.Time));
            Rim("OB_Rim_D10",DunkFrame/13.f,false,true);
        }
        else if (Name=="Dunk_Tomahawk" && P.Landing>0 && P.LandingSpan>0)
            Rim("OB_Rim_D22",1-P.Landing/P.LandingSpan,false);
        else if (M.Phase==EPlay::Loose && I==M.Owner && M.BlockedAttempt &&
                 P.Pose=="Frustrated_Miss" && P.PoseTime>0 && (M.Rim(M.TeamOf(I))-P.P).Size()<3.)
            Rim("OB_Rim_D09",M.Elapsed/.47f,P.Left);
        Extension={};
        ExtensionWeight=0;
        LayGrip=0;
        if (LayVisual && P.LayContest!=ContestedLayup::ETake::Base &&
            !M.Ultimate && !M.PosterLocked && !P.Down && !P.Stun && P.FinishClip.IsNone() && !Legacy &&
            ((M.Phase==EPlay::Carry && M.Owner==I && P.Lay>0) ||
             (M.Phase==EPlay::Shot && !P.Lay && !M.BlockedAttempt)))
        {
            for (const auto& W:ContestedLayup::Windows)
            {
                if (W.Picked!=P.LayContest) continue;
                auto* Take=Library.FindRef(FName(W.Name)).Get();
                if (!Take) break;
                const auto& Timing=M.MoveTiming(P.MoveClip);
                const auto Layer=ContestedLayup::Sample(W,P.Lay,Timing.LaneOpenS,Timing.LayTime,M.Elapsed);
                RimLayer={Take,FMath::Min(Layer.Time,double(Take->GetPlayLength()))};
                RimMirror=P.LayLeft!=W.Left;
                RimLegWeight=0;
                LayGrip=RimWeight=Layer.Weight;
                if (OffenseView::DriveTrace(Name) && P.Lay>0)
                {
                    // Carry the measured extension into the graded finish.
                    // The host keeps the planted legs and the released ball clock.
                    if (auto* ExtensionTake=Library.FindRef("OB_Rim_Extension").Get())
                    {
                        const float EntryPhase=FMath::Clamp(P.Lay/FMath::Max(.001f,Timing.LaneOpenS),0.f,1.f);
                        Extension={ExtensionTake,EntryPhase*ExtensionTake->GetPlayLength()};
                        ExtensionMirror=P.LayLeft;
                        ExtensionWeight=1.f-FMath::SmoothStep(.6f,1.f,EntryPhase);
                    }
                }
                if ((Audit || AuditPlayback) && RimWeight>0)
                    COURT_REPORT(TEXT("LAY_CONTEST seed=%d slot=%d live=%.4f profile=%s host=%s clip=%s bind=%s left=%d mirror=%d frame=%.2f weight=%.3f follow=%d"),
                        int32(M.Audit.Seed),I,M.Live,*P.MoveClip.ToString(),*Name.ToString(),W.Name,
                        P.ForwardRig ? TEXT("Forward") : TEXT("Guard"),int(P.LayLeft),int(RimMirror),
                        RimLayer.Time*30,RimWeight,int(!P.Lay));
                break;
            }
        }
        PowerJoin={};
        MirrorJoin=false;
        PostTake={};
        if (!Legacy)
        {
            const auto Pick=PostMotion::Select(M,I,Name);
            if (Pick.Weight>0)
                if (auto* Take=Library.FindRef(Pick.Clip).Get())
                {
                    if (Pick.PowerBlend>0)
                        if (auto* Power=Library.FindRef("OB_Power_Lay").Get())
                            PowerJoin={Power,FMath::Min(double(Pick.PowerFrame)/30.,double(Power->GetPlayLength()))};
                    PostTake=Pick;
                    if (Pick.Clip=="OB_Post_Under" && LayGrip>0)
                    {
                        // Blend out over the graded layer without replacing its release.
                        PowerJoin=RimLayer;
                        MirrorJoin=RimMirror!=Pick.Mirror;
                        PostTake.PowerBlend=1-Pick.Weight;
                        PostTake.Weight=1;
                    }
                    RimLayer={Take,FMath::Min(double(Pick.Frame)/30.,double(Take->GetPlayLength()))};
                    RimMirror=Pick.Mirror;
                    RimWeight=PostTake.Weight;
                    RimLegWeight=0;
                    if (Audit || AuditPlayback)
                        COURT_REPORT(TEXT("POST_TAKE slot=%d live=%.4f host=%s take=%s frame=%.2f mirror=%d weight=%.3f"),
                            I,M.Live,*Name.ToString(),*Pick.Clip.ToString(),Pick.Frame,int(Pick.Mirror),Pick.Weight);
                }
        }
        if (!Legacy && P.Post.Active && (P.Post.Drop || P.Post.Hook) &&
            P.Post.Style!=FPostState::EStyle::Base && M.Owner==I && M.Phase==EPlay::Carry &&
            (Name=="TT_K17_B09" || Name=="TT_K17_B08" || Name=="Hook_Left" || Name=="Power_Drop_Step"))
            LayGround=true;
        // The post overlay owns the upper body only. Lock the spin host's
        // grounded soles through rotation using the same solver as a gather.
        if (PostTake.Clip=="OB_Post_Baseline" || PostTake.Clip=="OB_Post_Middle")
            LayGround=true;
        // The step-through support can stay low beyond the launch marker.
        // Let the sole solver release on clearance before handing off to flight.
        if (PostTake.Clip=="OB_Post_Under" && LayVisual && P.Lay>0 && WasLayGround &&
            (Feet[0].Held || Feet[1].Held))
            LayGround=true;
        const bool EuroBite=P.Bite.Clip==Name && (Name=="DefBite_Euro_L" || Name=="DefBite_Euro_R");
        if (EuroBite) LayGround=true;
        const bool WasDriveSteps=DriveSteps;
        const bool DirectC=Name=="Dunk_C" && M.DunkEntrySpeed>0 && I==M.Owner &&
            M.Phase==EPlay::Dunk && M.DunkTrack() && M.Elapsed<=M.DunkTrack()->Takeoff;
        DriveSteps=!Legacy && (DirectC || (LayVisual && LayGround && OffenseView::DriveTrace(Name)));
        if (DriveSteps) LayGround=true;
        // Do not discard the last Dribble_Run anchor at the button edge.
        if (!DriveSteps && (LayGround!=WasLayGround || WasDriveSteps))
        {
            // D10 starts on the same left support as the incoming drive.
            if (!(LayGround && RimLegWeight>0 && (Locomotion || WasDriveSteps) && Feet[1].Held))
                Feet[1]=FStepLock{};
            Feet[0]=FStepLock{};
        }
        const bool WasGuard=GuardPose;
        GuardPose=false;
        for (const auto& Row:GuardFootwork::Contacts)
        {
            if (Name!=Row.Name) continue;
            GuardPose=true;
            const int Frame=FMath::Clamp(FMath::RoundToInt(Original.Time*GuardFootwork::Hz),0,Row.End);
            for (int J=0;J<2;++J) GuardPlant[J]=(Row.Feet[J] & (1u<<Frame))!=0;
            break;
        }
        ReturnCross=M.Owner==I && (M.HandleBeat.DoubleCross() || M.HandleBeat.Studied()) && Name==M.HandleBeat.Clip;
        if (ReturnCross)
        {
            // The solo trace braces on the push side and recovers on
            // the opposite foot. Keep the free ankle on its baked path.
            const double Frame=Original.Time*30.;
            GuardPlant[M.HandleBeat.EntryLeft]=Frame>=9 && Frame<=16;
            GuardPlant[!M.HandleBeat.EntryLeft]=Frame>=37 && Frame<=45;
            if (M.HandleBeat.Studied())
            {
                const bool Left=M.HandleBeat.ExitLeft!=CarryStudy::OppositeSupport(M.HandleBeat.Study);
                GuardPlant[Left]=Frame>=14 && Frame<=22;
                GuardPlant[!Left]=false;
            }
        }
        AirSwitch=Name=="UL_Tala_AirSwitch";
        SwitchHost={};
        if (AirSwitch)
            if (const auto* K=PowerDunks::Timing(M.LastDunk[I]))
                if (auto* Host=Library.FindRef(FName(K->Clip)).Get())
                    SwitchHost={Host,FMath::Max(0.,K->Contact-(M.Duration-M.Elapsed))};
        MirrorHandle=M.Owner==I && M.Phase==EPlay::Carry && M.HandleBeat.Valid() &&
            Name==M.HandleBeat.Clip && HandleRhythm::Takes[M.HandleBeat.Row].Single && !M.HandleBeat.ExitLeft;
        const bool Carry=Name=="Dribble_Run" || Name=="Dribble_Idle";
        const auto& G=P.GuardState;
        const bool Defending=!Legacy && M.TeamOf(I)!=M.Team && M.Phase==EPlay::Carry &&
            !M.Ultimate && !M.PosterLocked && !P.Air && !P.Down && !P.Slide;
        const bool Chasing=Defending && G.RunTarget==M.Owner;
        const bool Beaten=Defending && (Chasing || G.ChaseAge>=0);
        const bool Seal=Defending && G.SealLeft>0;
        const bool Swing=Defending && !Beaten && G.SwingLeft>0;
        const bool Press=Defending && !Beaten && (M.IsLockedDown(I) || G.Assisting || Seal);
        // After the first pivot the runner must cover actual ground, even
        // when the source retreat still has a planted trailing foot.
        const bool Pursuit=Chasing || (Beaten && G.ChaseAge>=GuardFootwork::TurnS && GuardPose);
        if (Pursuit) GuardPose=false;
        const bool Shuffle=GuardPose && (Name==M.DefenseRules.Def_Shuffle_L || Name==M.DefenseRules.Def_Shuffle_R ||
            Name==M.DefenseRules.Def_Stance_Idle);
        if (Shuffle && !Legacy) GuardPose=false;
        const bool Guard=Shuffle || (Pursuit && !Chasing) || Name=="Defensive_Stance_Idle" || Name=="Deny_Stance" ||
                         Name=="Defensive_Slide_R" || Name=="Defensive_Slide_L";
        const bool WasTracking=Tracking;
        const OffBall::FSupport Action(Name);
        Support=!Legacy && Action.Active(M,I);
        Tracking=Support || (!Legacy && M.TeamOf(I)!=M.Team && !M.Ultimate && !M.PosterLocked && !P.Slide &&
            (Guard || Action.Travel || Name=="HandUp_Contest" || Name=="BoxOut_Contest"));
        const bool Cutting=Support && Action.Drives(P.Route);
        const bool Present=Support && CatchTarget;
        const bool ShowHands=Support && (Present || !Action.Travel);
        const bool Move=Tracking || Guard || Carry || Name=="Run" || Name=="Idle_Ready" ||
                        Name=="Sprint_Turbo" || Name=="Cut_Plant";
        const bool Jump=Name=="Block" && P.Air>0;
        const V2 Delta=P.P-Point;
        const bool Reset=!Initialized || Delta.Size()>1.0;
        LimitArms=M.TeamSize==3;
#if WITH_EDITOR
        static const bool Baseline=FParse::Param(FCommandLine::Get(),TEXT("ArmRateBaseline"));
        if (M.Harness && Baseline) LimitArms=false;
#endif
        // Forced refreshes may evaluate a plan twice. Reuse the first
        // output so the next step starts at the pose the audit sampled.
        ArmEvaluated=false;
        ArmDt=Dt;
        BlockContact=Swat.Weight>=1.f && M.Swat.Player==I && M.Swat.Active(M);
        OpticalArms=Legacy ? UpperMotion::FTake{} : UpperMotion::Select(M,I,Name,
            float(Original.Time)/FMath::Max(.001f,Original.Sequence->GetPlayLength()),PostTake);
        ArmCut=Name!=ArmClip;
        ArmClip=Name;
        for (int Side=0;Side<2;++Side)
        {
            if (Reset || !LimitArms) Arms[Side].Valid=false;
        }
        const float Travel=Reset?0.f:float(Delta.Size());
        // Keep the visual turn continuous when the planted target takes possession.
        const bool PlantedOutlet=CatchTarget && M.Phase==EPlay::Inbound && Name==OffBall::CatchTake;
        const V2 MeshFace=PlantedOutlet ? M.A[M.Owner].P-P.P : P.Face;
        const float HeadingNow=FMath::RadiansToDegrees(FMath::Atan2(MeshFace.Y,MeshFace.X));
        const float Turn=Reset?0.f:FMath::FindDeltaAngleDegrees(Heading,HeadingNow);
        const float Step=Dt*(M.Freeze?M.T.Dilation:1.f);
        const V2 V=Step>.0001f && !Reset ? Delta/Step : P.Velocity;
        const float S=FMath::Min(12.f,float(V.Size()));
        const float Curve=FMath::Clamp(float(Velocity.GetSafeNormal() ^ V.GetSafeNormal()),-1.f,1.f);
        const float Direction=FMath::RadiansToDegrees(FMath::Atan2(V.Y,V.X));
        const float Cut=FMath::FindDeltaAngleDegrees(Yaw, Direction);
        // Choose shuffle/backpedal relative to the passer, without changing
        // P.Face (used by live pass and contact rules) or the travel vector.
        const V2 FocusPoint=Present ? M.A[M.Owner].P : M.Ball;
        const V2 ToBall=(FocusPoint-P.P).GetSafeNormal();
        const float Square=Present && !ToBall.IsNearlyZero()
            ? float(FMath::RadiansToDegrees(FMath::Atan2(ToBall.Y,ToBall.X))) : HeadingNow;
        const float Angle=FMath::FindDeltaAngleDegrees(Square, Direction);
        const bool Fresh=Reset || !WasTracking;
        // Losing possession can change the upper-body role while the same
        // leg is supporting the run. Carry the anchor through the handoff.
        // A true relocation still clears both feet in the Reset block below.
        if (Tracking!=WasTracking && !(Locomotion && Move) && !GuardPose && !WasGuard && !TrioTake.Sequence)
            Feet[0]=Feet[1]=FStepLock{};
        const bool Closing=Tracking && !Support && (P.Route==ERoute::Closeout || P.Palm>0);
        const bool HasMark=M.IsPlayer(P.Mark);
        const float Gap=HasMark ? float(V2::Distance(P.P,M.A[P.Mark].P)) : float(V2::Distance(P.P,M.Ball));
        Chop=Tracking ? FMath::FInterpConstantTo(Fresh?0.f:Chop,
            Closing && Gap<2.6f && S<5.f ? 1.f:0.f,Step,9.f) : 0.f;
        Running=Tracking && !Present && S>(Cutting || Pursuit ? 1.4f : !Fresh && Running ? 3.45f : 4.35f);
        const bool Back=Tracking ? !Running && S>.10f && FMath::Abs(Angle)>(!Fresh && Retreating?120:137)
                                 : FMath::Abs(Angle)>127 && S>.25f && S<5;
        const bool Side=Tracking ? !Running && !Back && S>.10f && FMath::Abs(Angle)>(Press?23:!Fresh && Lateral?36:54)
                                 : FMath::Abs(Angle)>48 && S>.25f && S<5 && !Back;
        CrossStep=Tracking && Running && !Fresh && Lateral ? .18f : FMath::Max(0.f,CrossStep-Step);
        if (!Pursuit || !Tracking || Reset) RecoveryAge=-1;
        else if (RecoveryAge<0)
        {
            // A long approach is a closeout. Only pivot when a nearby
            // handler gets past the hip or the defender exits a bite.
            const V2 ToHandler=M.A[M.Owner].P-P.P;
            const bool Turned=Contain>0 || G.ChaseAge>=0 ||
                (ToHandler.Size()<=M.DefenseRules.EngageM && (P.Face|ToHandler)<0);
            RecoveryAge=Turned ? 0.f : 1.f;
            RecoveryDrop=(P.Face^ToHandler)<0 ? "Def_DropStep_L" : "Def_DropStep_R";
        }
        else RecoveryAge+=Step;
        if (RecoveryAge>=0 && RecoveryAge<.18f) CrossStep=.18f-RecoveryAge;
        Lateral=Side;
        Retreating=Back;
        const float Wanted=Side ? Angle-FMath::Sign(Angle)*90 : Back ? FMath::UnwindDegrees(Angle+180) : Angle;
        StepTime=Step;
        PivotLeft=Reset || !Move ? 0.f : FMath::Max(0.f,PivotLeft-Step);
        const bool Pivot=!PreviousCuts && Ground && !Reset && Move && Speed>1 && S>1 &&
                         FMath::Abs(Cut)>90 && PivotLeft<=0;
        if (Pivot) PivotLeft=.16f;
        const float Facing=FMath::UnwindDegrees(Twist-Turn);
        const float Aim=Present ? FMath::FindDeltaAngleDegrees(HeadingNow,Square) :
            S>(Tracking?.10f:.25f)?Wanted:0.f;
        const float Limit=Step*(PivotLeft>0 ? 420.f : 720.f);
        Twist=Reset && Present ? Aim : Reset || !Move ? 0 : PreviousCuts ? FMath::FInterpConstantTo(Facing,Aim,Step,720.f) :
            FMath::UnwindDegrees(Facing+FMath::Clamp(FMath::FindDeltaAngleDegrees(Facing,Aim),-Limit,Limit));
        if (Tracking)
        {
            const V2 Mark=HasMark ? (M.A[P.Mark].P-P.P).GetSafeNormal() : ToBall;
            const double Attention=Support?0.:P.Route==ERoute::Deny?.78:P.Route==ERoute::Help?.15:.34;
            const V2 Look=Support && Action.Brace ? P.Face : FMath::Lerp(ToBall,Mark,Attention);
            const float Target=Look.IsNearlyZero()?HeadingNow:float(FMath::RadiansToDegrees(FMath::Atan2(Look.Y,Look.X)));
            Chest=OffBall::TurnToward(Fresh?Square:Chest,Target,Step*385.f);
            ChestOffset=OffBall::TrackChest(ChestOffset,HeadingNow+Twist,Chest,Step,Fresh);
        }
        Bank=FMath::FInterpTo(Bank,Move?FMath::Clamp(Curve*S*12.f,-19.f,19.f):0.f,Step,14.f);
        Clock+=Step;
        if (Audit && Move && Ground && !Reset && Speed>1 && S>1 && FMath::Abs(Cut)>90)
            UE_LOG(LogTemp,Display,TEXT("STRIDE_CUT %d %.5f %.2f"),I,Clock,Cut);
        const bool Backdown=!Library.FindRef("OB_Post_Back").Get() && Carry && P.Post.Active && P.SigMove==SigMoves::EMove::Post &&
            M.Owner==I && M.Phase==EPlay::Carry && !P.Post.Drop && !P.Post.Hook;
        PostTime=Backdown ? (PostSerial==P.SigSerial && PostTime>=0 ? PostTime+Step : 0.f) : -1.f;
        PostSerial=P.SigSerial;
        PostLeft=P.Left;
        Age+=Step;
        Distance+=Travel;
        Cooldown-=Step;
        Player=I;
        Base=Original;
        if (D06Reach.Sequence) Base.Time=Tail.HostS;
        Arm=Fast=Gesture=FastArm={};
        SpeedBlend=GestureBlend=0;
        Hand=0;
        Pump=Carry && !Legacy && (M.Dribbling || M.HandleBeat.Valid()) && M.Owner==I && M.Phase==EPlay::Carry;
        // A named crossover owns the carrying arm. Its transfer marker,
        // not lateral velocity, decides when the other hand becomes free.
        HandleFreeSide=LimitArms && !Legacy && !M.Ultimate && !M.PosterLocked &&
            M.Owner==I && M.Phase==EPlay::Carry && M.HandleBeat.Playing() &&
            Name==M.HandleBeat.Clip ? (M.HandleBeat.Left()?0:1) : INDEX_NONE;
        float DefenderRange=UE_BIG_NUMBER;
        if (Pump || HandleFreeSide!=INDEX_NONE)
        {
            Beat=M.DribbleBeat;
            if (HandleFreeSide!=INDEX_NONE) Beat.Phase=M.HandleBeat.Phase();
            const V2 Mark=M.A[M.NearestOpponent(I)].P-P.P;
            const V2 Dir=Mark.GetSafeNormal();
            DefenderRange=float(Mark.Size());
            ShieldWeight=1-FMath::SmoothStep(1.35,2.65,Mark.Size());
            MarkX=-(P.Face^Dir);
            MarkY=P.Face|Dir;
            Spread=FMath::Lerp(41.,32.,FMath::Clamp(M.Data[I].Handle*.01,0.,1.));
        }
        if (Reset || !LimitArms) DribbleStyle=UpperMotion::FDribbleStyle{};
        if (LimitArms)
        {
            const bool Sharp=S>1.2f && Velocity.Size()>1.2 && FMath::Abs(Curve)>.78f;
            const bool Shooting=OpticalArms.Track==UpperMotion::Jump && (Name=="OB_Pull_Up" || Name=="OB_Three" || Name=="Jumper");
            DribbleStyle.Step(Step,Pump || HandleFreeSide!=INDEX_NONE,
                HandleFreeSide!=INDEX_NONE ? M.HandleBeat.Left() : P.Left,P.ForwardRig,S,DefenderRange,Sharp,Shooting);
            DribbleStyle.GatherShot(OpticalArms,P.Hold);
        }
        auto FindTake=[&](FName Key) -> UAnimSequence*
        {
            auto* Take=Library.FindRef(Key).Get();
            return ensureMsgf(::IsValid(Take) && Take->GetPlayLength()>0,
                TEXT("Missing stride take %s actor=%d"),*Key.ToString(),I) ? Take : nullptr;
        };
        auto Sample=[&](FName Key, float Fraction)
        {
            auto* Take=FindTake(Key);
            if (!Take) return Original;
            return FSample{Take,FMath::Clamp(Fraction,0.f,1.f)*Take->GetPlayLength()};
        };
        auto Start=[&](FName Key)
        {
            Event=Key;
            BrakeSeconds=(Speed>6.5f?5.f:4.f)/60.f;
            Age=Distance=0;
            Cooldown=.21f;
        };
        FName Group=Name;
        if (Reset || (!Move && !GuardPose && !ReturnCross && !LayGround && !TrioTake.Sequence))
        {
            Event=NAME_None;
            Feet[0]=Feet[1]=FStepLock{};
        }
        // A forced refresh and the normal evaluate can sample this plan twice.
        for (int32 J=0; J<2; ++J) PriorFeet[J]=Feet[J];
        if (Reset)
        {
            Last.Reset();
            Source.Reset();
            Transition=0;
        }
        UpperPose=ReadyArms={};
        ContestArm=BracePose={};
        const bool FreeHands=Defending && (GuardPose || Tracking) && !Swat.Weight && !TrioTake.Sequence;
        Contain=FreeHands ? FMath::FInterpConstantTo(Contain,Press && !Running ? 1.f:0.f,Step,8.f) : 0.f;
        BodyUp=FreeHands ? FMath::FInterpConstantTo(BodyUp,Seal ? 1.f:0.f,Step,1.f/.15f) : 0.f;
        WallUp=FreeHands ? FMath::FInterpConstantTo(WallUp,P.Palm>0 ? 1.f:0.f,Step,9.f) : 0.f;
        if (BodyUp>0 && Library.Contains("BodyBlock_Brace"))
            BracePose=Sample("BodyBlock_Brace",.32f+.18f*BodyUp);
        if (Contain>0 && Library.Contains("HandUp_Contest"))
            ContestArm=Sample("HandUp_Contest",.43f+.04f*FMath::Sin(Clock*5.f+I));
        if (WallUp>0 && Library.Contains("Def_Two_Hand_Wall"))
            ContestArm=Sample("Def_Two_Hand_Wall",.46f);
        if (Audit && (Press || Beaten || Swing))
            UE_LOG(LogTemp,Display,TEXT("GUARDPOSE %.4f %d %s %s %.3f %.3f %.3f"),M.Live,I,
                Chasing && RecoveryAge>=.24f ? TEXT("run") : Beaten ? TEXT("turned") : Seal ? TEXT("seal") : Swing ? TEXT("swing") :
                Side ? TEXT("slide") : TEXT("ready"),*Name.ToString(),S,BodyUp,Contain);
        DefensiveArms=M.TeamOf(I)!=M.Team;
        // Guard and shuffle clips supply the footwork. Their exported arms
        // are almost straight. Keep a moving ready pose for the arm branches.
        // A special take can itself return to the spread stance at its tail.
        // Test the evaluated arms through those exits too. Preserve attached
        // ball sockets and leave the final block target to the swat solver.
        const bool Attached=M.Owner==I && (M.Phase==EPlay::Dunk || M.Phase==EPlay::Carry);
        // The throw follow-through can outlive the catch. Protect the
        // passing hand only until AthleteView releases its socket blend.
        const bool PassingGrip=Throwing && (P.Throw.Left>0 ||
            (M.Owner==I && M.Phase==EPlay::Pass && M.Elapsed<FMath::Min(.08f,M.Duration*.33f)));
        if (!Legacy && !Carry && !PassingGrip && !LobWeight && !Attached && !PlantedOutlet)
            ReadyArms=Sample("Ready",FMath::Frac(Clock*.5f+.13f*I));
        UpperWeight=Tracking ? FMath::FInterpConstantTo(Fresh?0.f:UpperWeight,
            (Support ? ShowHands || S<1.4f : Closing || !Running) ? 1.f : 0.f,Step,8.f) : 0.f;
        if (Tracking)
        {
            UpperPose=Sample(Support?"Ready":"Stance",FMath::Frac(Clock*.5f));
            // Hold the receiving frame of the traced two-foot catch. Only
            // the chest layer is sampled, leaving the moving feet on stride.
            if (Present)
            {
                if (Library.Contains(OffBall::CatchTake)) UpperPose=Sample(OffBall::CatchTake,OffBall::CatchPhase);
            }
            else if (ShowHands || Name=="HandUp_Contest" || Name=="BoxOut_Contest" || Name=="Deny_Stance")
                UpperPose=Original;
            else if (!Support && P.Route==ERoute::Help && !Closing)
                UpperPose=Sample((P.Face^ (M.Ball-P.P))>0?"ShuffleR":"ShuffleL",Phase);
            else if (Closing && Library.Contains("HandUp_Contest"))
                UpperPose=Sample("HandUp_Contest",.42f);
        }
        if (Move)
        {
            const bool Still=S<(Tracking?.10f:.25f);
            if (Airborne) Start("Absorb");
            else if (Cutting && Ground && !Fresh && Speed>1 && S>1 && FMath::Abs(Cut)>42 && Cooldown<=0)
                Start(Cut>0?"Cut90R":"Cut90L");
            else if (Pivot)
                Start(FMath::Abs(Cut)>140 ? (Cut>0?"Pivot180R":"Pivot180L") : (Cut>0?"Cut90R":"Cut90L"));
            else if (Ground && !Reset && Cooldown<=0)
            {
                if (Speed<.3f && S>=.3f) Start("Launch");
                else if ((Speed>1.2f && S<.6f) || (Speed>3 && Speed-S>.65f)) Start("Brake");
                else if (Speed>1 && S>1 && FMath::Abs(Cut)>65)
                    Start(FMath::Abs(Cut)>140 ? (Cut>0?"Pivot180R":"Pivot180L") : (Cut>0?"Cut90R":"Cut90L"));
                else if (Still && FMath::Abs(Turn)>28) Start(Turn>0?"TurnR":"TurnL");
            }
            const auto& Bands=TravelBands::Get();
            TravelMix.Update(S,Step,Bands.RunStart,Reset || !Locomotion || Still);
            const int Defender=Carry ? M.NearestOpponent(I) : -1;
            const V2 Opponent=M.IsPlayer(Defender) ? M.A[Defender].P-P.P : V2::ZeroVector;
            const float Pressure=M.IsPlayer(Defender) ? 1-FMath::SmoothStep(1.f,2.f,float(Opponent.Size())) : 0.f;
            Guarded=FMath::FInterpTo(Guarded,FMath::Max(.72f*Contain,Pressure*(1-FMath::SmoothStep(.1f,1.5f,S))),Step,10.f);
            const float Style=FMath::Clamp((M.Data[I].Power-70)*.06f,-2.f,2.f);
            const bool Approach=Support && Action.Travel && !Cutting && P.RouteTime>0 &&
                (P.Route==ERoute::Approach || P.Route==ERoute::Space || P.Route==ERoute::Pop);
            const float Shorten=Approach ? 1-FMath::SmoothStep(.15f,1.15f,float(V2::Distance(P.P,P.Destination))) : Chop;
            const auto Gait=OffBall::Gait(S,Side,Back,Shorten,Scale,Style);
            // A cut can finish with the last loaded foot across the body.
            // Settle one foot at a time on its own side of the new facing.
            ReadyFeet=Carry && Still;
            Width=ReadyFeet ? .9f+.1f*Guarded+.0125f*Style : Gait.Width;
            if (Contain>0) Width=FMath::Lerp(Width,(32.f+Style)*Scale,Contain);
            // The same lower-body track sits under free arms and both carry
            // hands. Keep lateral, defensive and action-specific takes intact.
            const bool CourtTravel=!Legacy && (!TrioTake.Sequence || TrioUpper) && !GuardPose &&
                !Guard && !Back && !Side && !Cutting && (Carry || (M.TeamOf(I)==M.Team && Action.Travel));
            OpticalWalk=OpticalStride::WalkAmount(TravelMix.Speed);
            OpticalWeight=CourtTravel && !Still ? OpticalStride::Weight(TravelMix.Speed) : 0.f;
            WalkWeight=CourtTravel ? Bands.Walk(S) : 0.f;
            Contact=FMath::Lerp(Gait.Contact,.285f,OpticalWeight);
            StrideCm=Gait.Cycle;
            if (WalkWeight>0)
            {
                const float WalkCycle=Pump ? FMath::Min(74.f*Scale/WalkTrace::Duty,
                    100.f*S/CarryBounce::TravelRate(S)) : WalkTrace::Distance(S,Scale,Style);
                StrideCm=FMath::Lerp(StrideCm,WalkCycle,WalkWeight);
                Contact=FMath::Lerp(Contact,WalkTrace::Duty,WalkWeight);
                if (Audit && WalkWeight>.5f)
                    UE_LOG(LogTemp,Display,TEXT("WALKTRACE %d carry=%d speed=%.3f weight=%.3f"),I,int(Carry),S,WalkWeight);
            }
            // Either loaded foot can mark the low point. Choose once on entry
            // and keep that foot through the drive, including a hand switch.
            const bool SyncPlant=Pump && !Still && (P.Velocity.Size()>=Bands.JogStart ||
                (!M.HandleBeat.Valid() && !Back && !Side && S>=.6f));
            if (SyncPlant && (!Syncing || Reset))
                PlantOffset=OffBall::NearestPlant(Phase,Beat.Phase);
            Syncing=SyncPlant;
            if (!Still)
            {
                const float Next=OffBall::Advance(Phase,Travel,StrideCm,Step);
                Phase=SyncPlant ? OffBall::Synchronize(Phase,Next,FMath::Frac(Beat.Phase+PlantOffset),Step) : Next;
            }

            if (Audit && SyncPlant && WalkWeight>.5f)
                UE_LOG(LogTemp,Display,TEXT("WALKSYNC %d %.5f phase=%.5f beat=%.5f offset=%.1f"),
                    I,Clock,Phase,Beat.Phase,PlantOffset);
            // The motor velocity excludes separation pushes and visual warps.
            const float Accel=Step>.0001f && !Reset ? (float(P.Velocity.Size())-MotorSpeed)/Step : 0.f;
            Pitch=FMath::FInterpTo(Pitch,OffBall::Pitch(S,Accel),Step,Accel<0?24.f:20.f);
            HipSwing=5.f*FMath::Cos(2*PI*Phase)*FMath::SmoothStep(.1f,3.f,S);
            if (Pump)
            {
                const float Load=(1-2*Beat.LeftWeight())*(1-FMath::SmoothStep(.25f,2.3f,S));
                HipSwing+=Load*(2.f+4.f*FMath::Sin(2*PI*Beat.Phase));
            }
            const float MarkYaw=FMath::RadiansToDegrees(FMath::Atan2(Opponent.Y,Opponent.X));
            const float Look=FMath::Lerp(Still?0.f:FMath::FindDeltaAngleDegrees(Twist,Angle),
                FMath::FindDeltaAngleDegrees(HeadingNow+Twist,MarkYaw),Pressure);
            const float TurnLimit=ReadyFeet ? 10.f : 32.f;
            ShoulderTurn=FMath::FInterpTo(ShoulderTurn,Tracking?0.f:FMath::Clamp(Look,-TurnLimit,TurnLimit),Step,12.f);
            if (Audit && Carry)
                UE_LOG(LogTemp,Display,TEXT("GAIT %d %.5f %.3f %.3f %.3f %.3f %.3f"),I,Clock,S,Accel,Pitch,Phase,Guarded);
            Group=Still ? (Guard || (Tracking && !Support)?"Stance":"Ready") : Back?"Retreat":Side?(Angle>0?"ShuffleR":"ShuffleL"):"Forward";
            if (Support && Action.Brace && Still)
            {
                Group=Name;
                Base=Original;
            }
            else if (Still) Base=Sample(Group,FMath::Frac(Clock*.5f));
            else if (Back || Side) Base=Sample(Group,Tracking && Side && Angle<0?FMath::Frac(Phase+.5f):Phase);
            else
            {
                const bool Run=TravelMix.Fast;
                Base=Sample(Run?"RunFree":"JogFree",Phase);
                Fast=Sample(Run?"TurboFree":"RunFree",Phase);
                SpeedBlend=Run ? Bands.Sprint(TravelMix.Speed) : Bands.Run(TravelMix.Speed);
            }
            auto* Motion=Event.IsNone() ? nullptr : FindTake(Event);
            if (!Motion) Event=NAME_None;
            else
            {
                const bool Stop=Event=="Brake", Go=Event=="Launch";
                float U=Age/Motion->GetPlayLength();
                if ((Go || Stop) && M.T.SharedReference.MovementDampingPerS>=31.f)
                {
                    // Reach the load pose at braking completion, then allow recovery.
                    const float End=Go ? (S>6.5f?11.f:10.f)/60.f : BrakeSeconds;
                    const float Elapsed=Age+Step;
                    U=Go ? Elapsed/End : Elapsed<=End ? .2f*Elapsed/End : .2f+(Elapsed-End)*3.f;
                }
                else if (Go || Stop) U=FMath::Max(U,FMath::Min(.8f,Distance/(Go?.95f:.65f)));
                Gesture={Motion,FMath::Clamp(U,0.f,1.f)*Motion->GetPlayLength()};
                GestureBlend=FMath::SmoothStep(0.f,.16f,U)*(1-FMath::SmoothStep(.43f,1.f,U));
                if (U>=1) Event=NAME_None;
            }
            if (RecoveryAge>=0 && RecoveryAge<.24f && Library.Contains(RecoveryDrop))
            {
                const float U=RecoveryAge/.24f;
                Gesture=Sample(RecoveryDrop,.34f+.62f*U);
                GestureBlend=FMath::SmoothStep(0.f,.22f,U)*(1-FMath::SmoothStep(.48f,1.f,U));
            }
            if (Carry)
            {
                const bool Left=Pump && M.HandleBeat.Valid() ? M.HandleBeat.Left() : P.Left;
                Hand=Left?-1:1;
                const float Bounce=Pump ? FMath::Frac(Beat.Phase+.5f) : FMath::Frac(float(M.Live*10/PI+.5));
                const bool Run=TravelMix.Fast;
                const FString Level=Still?TEXT("Bounce"):Run?TEXT("RunBall"):TEXT("JogBall");
                if (SpeedBlend>0)
                {
                    const FString Upper=Run ? TEXT("TurboBall") : TEXT("RunBall");
                    FastArm=Sample(FName(*(Upper+(Left?TEXT("L"):TEXT("")))),Bounce);
                }
                Arm=Sample(FName(*(Level+(Left?TEXT("L"):TEXT("")))),Still?Bounce*.25f:Bounce);
            }
        }
        AirOffset=0;
        const bool Quick=!M.Ultimate && FMath::IsNearlyEqual(M.T.Jump,.50f);
        if (Jump)
        {
            const float U=M.BlockPhase(P);
            const float Arc=FMath::Clamp((U-.10f)/.90f,0.f,1.f);
            // Two anticipation frames, then a brisk parabolic takeoff. Leave the
            // authoritative sensor, jump clock and all cinematic travel untouched.
            AirOffset=100.f*M.T.JumpLift*(4*Arc*(1-Arc)-FMath::Sin(PI*U));
            if (Quick) AirOffset=0;
            Base=Sample("Rise",Quick ? (U<.5f ? 3+14*U : 1+18*U)/19.f : U);
        }
        else if (Quick && Name=="OB_Rebound" && P.Air>0)
        {
            const float U=FMath::Clamp(P.Air/M.T.Jump,0.f,1.f);
            Base.Time=(U<.5f ? 8+18*U : 4+26*U)/30.f;
        }
        if (Legacy)
        {
            Base=Original;
            Arm=Gesture=Fast=FastArm={};
        }
        if (GuardPose)
        {
            Bank=Twist=0;
            Width=GuardFootwork::WidthCm*.5f;
            // GuardPlant is keyed to the take. Preserve travel phase across
            // one-frame guard interruptions so the next step stays continuous.
            if (Name==M.DefenseRules.Def_Shuffle_L || Name==M.DefenseRules.Def_Shuffle_R)
                Group=M.DefenseRules.Def_Stance_Idle;
        }
        if (DriveSteps)
            AdvanceDriveSteps(Travel,Step,S,FMath::Clamp((M.Data[I].Power-70)*.06f,-2.f,2.f));
        if (Previous!=Group) LiftBlend=false;
        if (WasDriveSteps && !DriveSteps && !LayGround && Previous==Group && Last.Num() && !Reset)
        {
            // Fade the last solved legs into the source flight without
            // retiming the shot, its grip or the upper-body contest layer.
            Source=Last;
            LiftBlend=true;
            Transition=BlendDuration=4.f/60;
        }
        if (Previous!=Group && Last.Num())
        {
            Source=Last;
            const bool Power=Group.ToString().StartsWith(TEXT("Power_"));
            const bool ExitPower=Move && Previous.ToString().StartsWith(TEXT("Power_"));
            BlendDuration=Power && Ground ? 4.f/60 : ExitPower ? 6.f/60 : Move?.085f:Jump?.038f:0.f;
            if (M.Owner==I && M.HandleBeat.Playing() && Name==M.HandleBeat.Clip)
                BlendDuration=.05f;
            if (GuardPose)
            {
                const FString TakeName=Name.ToString();
                BlendDuration=Name==M.DefenseRules.Def_Closeout ? GuardFootwork::Closeout :
                    TakeName.StartsWith(TEXT("Def_AngleShow")) ? GuardFootwork::AngleShow :
                    TakeName.StartsWith(TEXT("Def_DropStep")) ? GuardFootwork::DropStep :
                    TakeName.StartsWith(TEXT("Def_Retreat")) ? GuardFootwork::Retreat :
                    Previous.ToString().StartsWith(TEXT("DefBite_")) ? GuardFootwork::FromReaction : GuardFootwork::Enter;
            }
            else if (WasGuard && Move) BlendDuration=GuardFootwork::Exit;
            if (AirPass) BlendDuration=FMath::Min(.067f,M.JumpPassReleaseS());
            Transition=BlendDuration;
        }
        if (Dt<=0 || M.PosterLocked) Transition=0;
        Transition=FMath::Max(0.f,Transition-Dt);
        Previous=Group;
        PriorHeight=Reset || !Locomotion ? 0 : HeadHeight;
        if (!Move) Syncing=false;
        MotorSpeed=float(P.Velocity.Size());
        Locomotion=Move && !Legacy && (!TrioTake.Sequence || TrioUpper) && !GuardPose;
        if (!Locomotion) Pitch=Guarded=ShoulderTurn=HipSwing=WalkWeight=0;
        Ground=Move || GuardPose || ReturnCross || LayGround || TrioTake.Sequence;
        HeightGuard=M.TeamSize==3 && !Legacy && !M.Ultimate && !M.PosterLocked && M.Phase!=EPlay::Dunk &&
            !P.Air && !P.Down && !P.Stun && !P.Slide && !LayGround && !ReturnCross &&
            (Locomotion || GuardPose || TrioTake.Sequence);
        Playback.Tick(HeightGuard,Reset,S,Angle,Step);
        if (Playback.Playing)
        {
            // Special actions must never inherit stale stance anchors.
            Feet[0]=Feet[1]=FStepLock{};
            PriorFeet[0]=PriorFeet[1]=FStepLock{};
        }
        Airborne=Jump;
        PlanCut(M,I,Original,Library,Reset,Dt,S,Speed);
        if (EuroBite)
        {
            const auto* Profile=M.T.DefenderReads.Profiles.Find(Name);
            if (Profile && Profile->RecoverEnd>0)
            {
                Base=Sample("OB_Rim_Bite",FMath::Clamp(P.Bite.Age/Profile->RecoverEnd,0.f,1.f));
                MirrorLay=Name=="DefBite_Euro_R";
            }
        }
        if ((Audit || AuditPlayback) && (EuroBite || (LayVisual && OffenseView::DriveTrace(Name))))
            UE_LOG(LogTemp,Display,TEXT("LONG_DRIVE seed=%d slot=%d live=%.4f host=%s frame=%.3f mirror=%d ground=%d layer=%s extension=%.3f"),
                int32(M.Audit.Seed),I,M.Live,*GetNameSafe(Base.Sequence),Base.Time*30,int(MirrorLay),int(LayGround),
                *GetNameSafe(RimLayer.Sequence),ExtensionWeight*RimWeight);
        const bool Gathering=!Reset && Secondary.Sequence && Secondary.Sequence->GetFName()=="A12_ReturnPickup";
        Secondary={};
        SecondaryWeight=0;
        if (!AirPass && !Legacy && !TouchWeight && !TrioTake.Sequence && !Borrowed.Sequence)
        {
            const auto Cue=SecondaryMotion::Select(M,I,Name,Gathering);
            // Swat also tracks a losing palm while the shot is rising. The
            // fly-by selector excludes called blocks and waits for close.
            // Let that miss play underneath the final off-target arm solve.
            if (Cue.Weight>0 && (!Swat.Weight || Cue.Clip=="A12_FlyBy"))
                if (auto* Take=Library.FindRef(Cue.Clip).Get())
                {
                    Secondary={Take,Cue.Frame/30.};
                    SecondaryWeight=Cue.Weight;
                }
        }
        Speed=S;
        Heading=HeadingNow;
        if (S>.25f) Yaw=Direction;
        Point=P.P;
        Velocity=V;
        Initialized=true;
    }

    // Secondary motion only. Destination owns root, ankle plants, grip and release.
    void PlanCut(const FMatch& M,int I,FSample Input,const TMap<FName,TObjectPtr<UAnimSequence>>& Library,
                 bool Reset,float Dt,float Current,float PriorSpeed)
    {
        const auto& P=M.A[I];
        const FName Name=Input.Sequence->GetFName();
        const bool Changed=Name!=PriorAction;
        const bool Owner=I==M.Owner && M.Phase==EPlay::Carry;
        const bool Simple=Name=="Dribble_Run" || Name=="Dribble_Idle";
        const bool Return=Name=="TT_Hold" || Name=="TT_HoldMirror" || Simple || Name=="TT_Reset";
        const bool Jab=Name=="TT_Jab_L" || Name=="TT_Jab_R";
        const bool Chase=Name=="A21_ChaseContest";
        const bool WasJab=PriorAction=="TT_Jab_L" || PriorAction=="TT_Jab_R";
        PostFake=Owner && P.Post.Active && Simple && !Reset ? (PostFake<0 ? 0.f : PostFake+Dt) : -1.f;
        if (Reset) JabExit=StopSell=ChaseExit=-1;
        if (JabExit>=0) JabExit+=Dt;
        if (StopSell>=0) StopSell+=Dt;
        if (ChaseExit>=0) ChaseExit+=Dt;
        if (!Reset && WasJab && Return)
        {
            JabExit=0;
            WasJabLeft=PriorAction=="TT_Jab_L";
        }
        if (!Return || !Owner) JabExit=-1;
        if (!Reset && Owner && Simple && PriorSpeed>2 && Current<PriorSpeed-.65f && StopSell<0) StopSell=0;
        if (!Simple || !Owner || StopSell>.30f) StopSell=-1;
        if (Chase) ChaseLeft=(P.Face^(M.Ball-P.P))<0;
        if (!Reset && PriorAction=="A21_ChaseContest" && !Chase) ChaseExit=0;
        if (Owner || P.Down || P.Whiff || P.Stun || ChaseExit>.25f) ChaseExit=-1;
        CutAge=Changed || Reset ? 0 : CutAge+Dt;
        PriorAction=Name;
        const int32 Earlier=CutId;
        CutId=0;
        Borrowed={};
        if (Name=="A12_PassReset" || OffenseView::DriveTrace(Name) || Name=="DefBite_Euro_L" || Name=="DefBite_Euro_R" || PostTake.Weight>0 || LayGrip>0 || Legacy || Reset || M.Ultimate || M.PosterLocked || P.Down || P.Stun || TouchWeight>0 ||
            TrioTake.Sequence || !P.FinishClip.IsNone() || M.Phase==EPlay::Inbound) return;

        auto Borrow=[&](int32 Id,FName Donor,int First,int LastFrame,float U,float Weight,bool Mirror)
        {
            if (U<=0 || U>=1) return;
            auto* Take=Library.FindRef(Donor).Get();
            if (!Take) return;
            CutId=Id;
            CutMirror=Mirror;
            CutWeight=Weight*FMath::SmoothStep(0.f,.25f,U)*FMath::SmoothStep(0.f,.25f,1-U);
            Borrowed={Take,FMath::Lerp(double(First),double(LastFrame),double(U))/30.};
            if (AuditPlayback && Earlier!=Id)
                COURT_REPORT(TEXT("ANIM_CUT seed=%d slot=%d live=%.4f cut=%d from=%s into=%s mirror=%d"),
                    int32(M.Audit.Seed),I,M.Live,Id,*Donor.ToString(),*Name.ToString(),int32(Mirror));
        };
        const bool Lay=Owner && P.Lay>0 && OffenseView::Lay(Name);
        const float U=Lay ? P.Lay/FMath::Max(.01f,float(M.MoveTiming(Name).LayTime)) : 0;
        const bool Crowded=(Lay || Name=="OB_Catch_Move" || Name=="OB_Catch_Set") &&
            M.IsPlayer(M.NearestOpponent(I)) && (P.P-M.A[M.NearestOpponent(I)].P).Size()<1.65;
        if (Lay && Name=="OB_Euro_Step" && U<.38f)
            Borrow(1,"Dunk_I",3,13,U/.38f,.32f,P.Left);
        else if (Owner && Return && JabExit>=0 && JabExit<.37f)
            Borrow(2,WasJabLeft?"TT_JabRecover_L":"TT_JabRecover_R",0,11,JabExit*30/11,.38f,false);
        else if (Crowded && (Name=="OB_Catch_Move" || Name=="OB_Catch_Set"))
            Borrow(3,"BallProtect_R",6,17,CutAge/.30f,.46f,P.Left);
        else if (StopSell>=0 && !P.Post.Active)
            Borrow(4,P.Left?"OB_Hesitation_Drop_L":"OB_Hesitation_Drop_R",11,19,StopSell*30/8,.32f,false);
        else if (ChaseExit>=0 && (GuardPose || Tracking || Name=="Run" || Name=="HandUp_Contest"))
            Borrow(5,"A21_ChaseContest",10,17,ChaseExit*30/7,.38f,ChaseLeft);
        else if (Lay && Crowded && U<.68f)
            Borrow(6,"Dunk_H",25,33,(U-.38f)/.30f,.22f,P.Left);
        else if (Jab)
            Borrow(7,Name=="TT_Jab_L"?"OB_InAndOut_L":"OB_InAndOut_R",0,6,CutAge/.20f,.40f,false);
        else if (Lay && Crowded)
            Borrow(8,"UL_Tala_AirSwitch",0,9,(U-.68f)/.32f,.22f,P.Left);
        else if (Owner && Simple && P.Post.Active && !P.Post.Drop && !P.Post.Hook)
            Borrow(9,"UL_Dani_UpAndUnder",29,41,PostFake/.40f,.22f,P.Left);
        else if (P.Whiff && (Name=="A21_SwipeMiss_L" || Name=="A21_SwipeMiss_R" || Name=="Steal_Whiff"))
            Borrow(10,"Trio_LaidOutC",0,8,CutAge*30/8,.25f,Name=="A21_SwipeMiss_L");
    }

    void FinishArms(FCompactPose& Pose)
    {
        if (!LimitArms) return;
        const auto& Bones=Pose.GetBoneContainer();
        static const FName Keys[2][4]={
            {"clavicle_r","upperarm_r","lowerarm_r","hand_r"},
            {"clavicle_l","upperarm_l","lowerarm_l","hand_l"}};
        for (int Side=0;Side<2;++Side)
        {
            FCompactPoseBoneIndex Indices[4];
            ArmRate::FChain Target;
            for (int J=0;J<4;++J)
            {
                Indices[J]=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Keys[Side][J])));
                if (!Indices[J].IsValid()) return;
                Target.Joint[J]=Pose[Indices[J]];
            }
            if (!ArmEvaluated)
            {
                const auto PriorArmState=Arms[Side];
                Arms[Side].Follow(PriorArmState,Target,ArmDt,ArmCut,BlockContact && Swat.Left==(Side==1));
            }
            for (int J=0;J<4;++J) Pose[Indices[J]]=Arms[Side].Pose.Joint[J];
        }
        ArmEvaluated=true;
    }

    virtual bool Evaluate(FPoseContext& Output) override
    {
        if (AuditPlayback) Evaluated.Reset();
        if (!Base.Sequence)
        {
            Output.ResetToRefPose();
            return true;
        }
        auto Read=[this](FPoseContext& Context, const FSample& Take)
        {
            FAnimationPoseData Data(Context);
            if (AuditPlayback) Evaluated.AddUnique(Take.Sequence);
            Take.Sequence->GetAnimationPose(Data,FAnimExtractContext(Take.Time));
        };
        Read(Output,Base);
        if (AirSwitch)
        {
            if (SwitchHost.Sequence)
            {
                FPoseContext Host(Output);
                Read(Host,SwitchHost);
                const float Mix=float(1.-LightsOut::SwitchWeight(Base.Time));
                for (auto J:Output.Pose.ForEachBoneIndex())
                    Output.Pose[J].BlendWith(Host.Pose[J],Mix);
            }
            // This clip starts in the air. Its first-frame root lock keeps
            // the takeoff offset, but LightsOut already supplies the entire
            // flight in world space. Retain only the traced local pose.
            Output.Pose[FCompactPoseBoneIndex(0)].SetTranslation(FVector::ZeroVector);
            FinishArms(Output.Pose);
            return true;
        }
        if (MirrorHandle || MirrorLay) MirrorTrio(Output.Pose);
        auto& Pose=Output.Pose;
        const auto& Bones=Pose.GetBoneContainer();
        auto Index=[&](FName Key)
        {
            return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Key)));
        };
        const auto Pelvis=Index("pelvis"), Spine=Index("spine_01");
        if (Pelvis.GetInt()<0 || Spine.GetInt()<0) return true;
        auto Mix=[&](const FSample& Take,float Weight,int32 Side=0,bool BothArms=false)
        {
            if (!Take.Sequence || Weight<=0) return;
            FPoseContext Layer(Output);
            Read(Layer,Take);
            const auto Shoulder=Index(Side<0?"clavicle_l":"clavicle_r");
            const auto Other=BothArms ? Index("clavicle_l") : Shoulder;
            for (auto J:Pose.ForEachBoneIndex())
            {
                if (Side || BothArms)
                {
                    auto Ancestor=J;
                    while (Ancestor.GetInt()>0 && Ancestor!=Shoulder && Ancestor!=Other) Ancestor=Bones.GetParentBoneIndex(Ancestor);
                    if (Ancestor!=Shoulder && Ancestor!=Other) continue;
                }
                Pose[J].BlendWith(Layer.Pose[J],Weight);
            }
        };
        if (PassLegs.Sequence && PassAirWeight>0)
        {
            // Preserve the pass spine, head, arms and physical root. Return
            // to E02's planted stance as the motor completes the descent.
            FPoseContext Flight(Output);
            Read(Flight,PassLegs);
            if (MirrorLay) MirrorTrio(Flight.Pose);
            for (auto J:Pose.ForEachBoneIndex())
            {
                auto Parent=J;
                while (Parent.GetInt()>0 && Parent!=Pelvis && Parent!=Spine)
                    Parent=Bones.GetParentBoneIndex(Parent);
                if (Parent==Pelvis) Pose[J].BlendWith(Flight.Pose[J],PassAirWeight);
            }
        }
        if (D06Reach.Sequence)
        {
            // Keep the mirrored D06 wrists on a single path into Ready.
            // Layup and Absorb have unrelated arm swings at the splice.
            const auto LeftClav=Index("clavicle_l"), RightClav=Index("clavicle_r");
            const bool SplitArms=D06Arms.Sequence && LeftClav.IsValid() && RightClav.IsValid();
            auto Recover=[&](const FSample& Donor,float Alpha)
            {
                if (Alpha<=0) return;
                FPoseContext Recovery(Output);
                Read(Recovery,Donor);
                for (auto J:Pose.ForEachBoneIndex())
                {
                    if (J.GetInt()==0) continue;
                    if (SplitArms)
                    {
                        auto Parent=J;
                        while (Parent.GetInt()>0 && Parent!=LeftClav && Parent!=RightClav)
                            Parent=Bones.GetParentBoneIndex(Parent);
                        if (Parent==LeftClav || Parent==RightClav) continue;
                    }
                    Pose[J].BlendWith(Recovery.Pose[J],Alpha);
                }
            };
            Recover(D06Reach,Tail.ReachWeight);
            Recover(D06Settle,Tail.SettleWeight);
            if (SplitArms) Mix(D06Arms,Tail.ArmRecovery(),0,true);
        }
        Mix(Fast,SpeedBlend);
        // Fit the captured directions to the current skeleton. Rotating in
        // parent space keeps bone lengths, twist bones and hand sockets intact.
        const OpticalStride::FSample Capture{Phase,OpticalWalk};
        auto HeightOf=[&](FCompactPoseBoneIndex Bone,bool Bind)
        {
            FVector Location=FVector::ZeroVector;
            for (auto J=Bone;J.IsValid();J=Bones.GetParentBoneIndex(J))
                Location=(Bind ? Bones.GetRefPoseTransform(J) : Pose[J]).TransformPosition(Location);
            return Location.Z;
        };
        const double StandingZ=HeightGuard || Audit ? HeightOf(Pelvis,true) : 0.;
        const bool LowStance=GuardPose || Lateral || Retreating || Guarded>.2f || (Tracking && !Support) || TrioTake.Sequence;
        const float Natural=!Playback.Playing && Locomotion && !LayGround && !ReturnCross ? OpticalWeight : 0.f;
        if (Natural>0)
        {
            auto Component=[&](FCompactPoseBoneIndex Joint)
            {
                FTransform Result=Pose[Joint];
                for (auto J=Bones.GetParentBoneIndex(Joint); J.IsValid(); J=Bones.GetParentBoneIndex(J))
                    Result*=Pose[J];
                return Result;
            };
            auto Align=[&](FCompactPoseBoneIndex Joint,FVector From,FVector To)
            {
                if (!Joint.IsValid() || From.IsNearlyZero() || To.IsNearlyZero()) return;
                const auto Parent=Bones.GetParentBoneIndex(Joint);
                const auto Q=Parent.IsValid() ? Component(Parent).GetRotation() : FQuat::Identity;
                const auto Diff=FQuat::FindBetweenNormals(From.GetSafeNormal(),To.GetSafeNormal());
                Pose[Joint].SetRotation((Q.Inverse()*FQuat::Slerp(FQuat::Identity,Diff,Natural)*Q*
                    Pose[Joint].GetRotation()).GetNormalized());
            };
            auto AimBone=[&](FName Joint,FName Child,FVector Target)
            {
                const auto J=Index(Joint), C=Index(Child);
                if (J.IsValid() && C.IsValid())
                    Align(J,Component(C).GetLocation()-Component(J).GetLocation(),Target);
            };
            auto Line=[&](FName Left,FName Right)
            {
                const auto L=Index(Left),R=Index(Right);
                return L.IsValid() && R.IsValid() ?
                    Component(L).GetLocation()-Component(R).GetLocation() : FVector::ZeroVector;
            };
            const auto Root=Bones.GetParentBoneIndex(Pelvis);
            const FVector Sway=Capture.Get(OpticalStride::Sway);
            const FVector Centre=Component(Pelvis).GetLocation();
            const FVector Target(Sway.X*Scale, Centre.Y, HeightGuard ? CourtHeight::Travel(StandingZ,Sway.Z,Scale) : (10.+Sway.Z)*Scale);
            Pose[Pelvis].AddToTranslation(Component(Root).InverseTransformVector(Target-Centre)*Natural);
            Align(Pelvis,Line("thigh_l","thigh_r"),Capture.Get(OpticalStride::Hips));
            const auto NeckJoint=Index("neck_01");
            if (NeckJoint.IsValid())
                Align(Spine,Component(NeckJoint).GetLocation()-Component(Spine).GetLocation(),
                    Capture.Get(OpticalStride::SpineLine));
            Align(Spine,Line("upperarm_l","upperarm_r"),Capture.Get(OpticalStride::Shoulders));
            for (int J=0;J<2;++J)
            {
                AimBone(J?"thigh_l":"thigh_r",J?"calf_l":"calf_r",Capture.Get(OpticalStride::Knee,J));
                AimBone(J?"upperarm_l":"upperarm_r",J?"lowerarm_l":"lowerarm_r",Capture.Get(OpticalStride::Upper,J));
                AimBone(J?"lowerarm_l":"lowerarm_r",J?"hand_l":"hand_r",Capture.Get(OpticalStride::Forearm,J));
            }
        }
        TArray<FTransform,TInlineAllocator<96>> CapturedBody;
        if (Playback.Playing)
        {
            CourtPlayback::Sample(Pose,Playback.Active,Index);
            if (Playback.Fade<1)
            {
                FPoseContext Outgoing(Output);
                CourtPlayback::Sample(Outgoing.Pose,Playback.Prior,Index);
                const float OutWeight=1-FMath::SmoothStep(0.f,1.f,Playback.Fade);
                for (auto J:Pose.ForEachBoneIndex()) Pose[J].BlendWith(Outgoing.Pose[J],OutWeight);
            }
            CapturedBody.Reserve(Pose.GetNumBones());
            for (auto J:Pose.ForEachBoneIndex()) CapturedBody.Add(Pose[J]);
        }
        else Mix(Gesture,GestureBlend*(Tracking?(Support?.66f:.42f):1.f));
        auto ChestLayer=[&](const FSample& Take,float Weight)
        {
            if (!Take.Sequence || Weight<=0) return;
            FPoseContext Layer(Output);
            Read(Layer,Take);
            for (auto J:Pose.ForEachBoneIndex())
            {
                auto Parent=J;
                while (Parent.GetInt()>0 && Parent!=Spine) Parent=Bones.GetParentBoneIndex(Parent);
                if (Parent==Spine) Pose[J].BlendWith(Layer.Pose[J],Weight);
            }
        };
        if (!Playback.Playing || !Support || (UpperPose.Sequence && UpperPose.Sequence->GetFName()!="Ready")) ChestLayer(UpperPose,UpperWeight);
        ChestLayer(BracePose,BodyUp*.9f);
        // The low arm stays flexed while the other denies the passing lane.
        Mix(ReadyArms,.78f*Contain*(1-BodyUp),-1);
        Mix(ContestArm,Contain*(1-BodyUp)*(1-WallUp),1);
        Mix(ContestArm,WallUp*(1-BodyUp),0,true);
        if (Locomotion && !Playback.Playing)
        {
            // Mesh +Y is forward. Rotate about -X to carry the upper spine
            // forward, leaving the component and planted feet on the floor.
            Pose[Pelvis].AddToTranslation(FVector(0,0,-Guarded*9.f));
            const float AddedSwing=HipSwing*(1-Natural);
            const FQuat HipYaw(FVector::UpVector,FMath::DegreesToRadians(AddedSwing));
            // Subtract the lean already baked into this take. The forward
            // axis is mesh Y (actor yaw is heading minus ninety degrees).

            const auto Upper=Index("spine_05");
            float Baked=0;
            if (Upper.GetInt()>=0)
            {
                FTransform Thorax=Pose[Upper];
                for (auto J=Bones.GetParentBoneIndex(Upper); J.GetInt()>0 && J!=Pelvis; J=Bones.GetParentBoneIndex(J))
                    Thorax*=Pose[J];
                const FVector Line=Pose[Pelvis].TransformVector(Thorax.GetTranslation());
                Baked=FMath::RadiansToDegrees(FMath::Atan2(Line.Y,Line.Z));
            }
            const FQuat Lean=FQuat(-FVector::ForwardVector,
                FMath::DegreesToRadians(FMath::Clamp(Pitch+Guarded*12.f-Baked,-20.f,30.f)));
            const FQuat ChestYaw(FVector::UpVector,FMath::DegreesToRadians(ShoulderTurn-2*AddedSwing));
            auto RotateInParent=[&](FCompactPoseBoneIndex Joint,const FQuat& Rotation)
            {
                FQuat Parent=FQuat::Identity;
                for (auto J=Bones.GetParentBoneIndex(Joint); J.GetInt()>=0; J=Bones.GetParentBoneIndex(J))
                    Parent=Pose[J].GetRotation()*Parent;
                Pose[Joint].SetRotation(Parent.Inverse()*Rotation*Parent*Pose[Joint].GetRotation());
            };
            RotateInParent(Pelvis,HipYaw);
            RotateInParent(Spine,Lean*ChestYaw);
            const auto Neck=Index("neck_01");
            if (Neck.GetInt()>=0)
                RotateInParent(Neck,FQuat(FVector::UpVector,FMath::DegreesToRadians(AddedSwing))*
                    Lean.Inverse());
        }
        Mix(Arm,1,Hand);
        Mix(FastArm,SpeedBlend,Hand);
        if (!Legacy && AirOffset!=0) Pose[Pelvis].AddToTranslation(FVector(0,0,AirOffset));
        if (!Legacy && Ground && !Playback.Playing)
        {
            Pose[Pelvis].SetRotation(FQuat(FVector::UpVector,FMath::DegreesToRadians(Twist))*Pose[Pelvis].GetRotation());
            const auto Axis=Pose[Pelvis].GetRotation().UnrotateVector(FVector::RightVector);
            Pose[Spine].SetRotation(FQuat(Axis,FMath::DegreesToRadians(-Bank))*Pose[Spine].GetRotation());
        }
        if (Tracking)
        {
            const FVector Axis=Pose[Pelvis].GetRotation().UnrotateVector(FVector::UpVector);
            Pose[Spine].SetRotation(FQuat(Axis,FMath::DegreesToRadians(ChestOffset*(1-.6f*Natural)))*Pose[Spine].GetRotation());
        }

        if (!Playback.Playing && !Legacy && Transition>0 && Source.Num()==Pose.GetNumBones())
            for (auto J:Pose.ForEachBoneIndex())
            {
                if (LiftBlend)
                {
                    auto Parent=J;
                    while (Parent.GetInt()>0 && Parent!=Pelvis && Parent!=Spine)
                        Parent=Bones.GetParentBoneIndex(Parent);
                    if (Parent!=Pelvis) continue;
                }
                Pose[J].BlendWith(Source[J.GetInt()],FMath::SmoothStep(0.f,BlendDuration,Transition));
            }

        if (TrioTake.Sequence)
        {
            // The first-frame root is locked in both binds. The match already
            // moved the component, so blend only the local pose before IK.
            FPoseContext Layer(Output);
            Read(Layer,TrioTake);
            if (TrioPose.Mirror) MirrorTrio(Layer.Pose);
            for (auto J:Pose.ForEachBoneIndex())
            {
                if (TrioUpper || Playback.Playing)
                {
                    auto Parent=J;
                    while (Parent.GetInt()>0 && Parent!=Spine) Parent=Bones.GetParentBoneIndex(Parent);
                    if (Parent!=Spine) continue;
                }
                Pose[J].BlendWith(Layer.Pose[J],TrioPose.Blend);
            }
        }
        // Layer only after the base transition. The arm detector, plant solve
        // and block IK retain the final word on the evaluated pose.
        double SecondaryDrop=0;
        FVector DonorThigh[2]={FVector::ZeroVector,FVector::ZeroVector};
        float KneeWeight=0;
        if (Secondary.Sequence)
        {
            const auto Clip=Secondary.Sequence->GetFName();
            FPoseContext Layer(Output);
            Read(Layer,Secondary);
            // In the rear-view miss the off hand is hidden until the wrist
            // drop. Keep that arm on the live pose while it is occluded.
            const auto Guide=Index("clavicle_l");
            for (auto J:Pose.ForEachBoneIndex())
            {
                auto Parent=J;
                bool GuideArm=false;
                while (Parent.GetInt()>0 && Parent!=Spine && Parent!=Pelvis)
                {
                    GuideArm|=Parent==Guide;
                    Parent=Bones.GetParentBoneIndex(Parent);
                }
                if (Parent==Spine || (Clip=="A12_FlyBy" && Parent==Pelvis && J!=Pelvis))
                {
                    const float Visible=Clip=="A12_MissStep" && GuideArm ?
                        FMath::SmoothStep(14.f,17.f,float(Secondary.Time*30)) : 1.f;
                    Pose[J].BlendWith(Layer.Pose[J],SecondaryWeight*Visible);
                }
            }
            if (Clip=="A12_HopCatch" || Clip=="A12_RimSway" || Clip=="A12_MissStep" || Clip=="A12_WristHold")
            {
                SecondaryDrop=FMath::Clamp(Pose[Pelvis].GetTranslation().Z-Layer.Pose[Pelvis].GetTranslation().Z,
                    0.,18.)*SecondaryWeight;
                KneeWeight=SecondaryWeight;
                for (int Side=0; Side<2; ++Side)
                {
                    const auto Hip=Index(Side?"thigh_l":"thigh_r");
                    const auto Knee=Index(Side?"calf_l":"calf_r");
                    if (Hip.IsValid() && Knee.IsValid())
                        DonorThigh[Side]=Layer.Pose[Hip].GetRotation().RotateVector(Layer.Pose[Knee].GetTranslation());
                }
            }
        }
        if (ReadyArms.Sequence)
        {
            // Evaluate in chest space after the route overlay, so a run,
            // catch preparation or one-arm contest keeps its own arm swing.
            // Only blend out the bilateral straight-arm silhouette.
            const auto ChestBone=Index("spine_05");
            float Wide=1.f;
            FVector Shoulders{}, Direction[2];
            for (int Side=0;Side<2;++Side)
            {
                const auto A=Index(Side?"upperarm_l":"upperarm_r");
                const auto B=Index(Side?"lowerarm_l":"lowerarm_r");
                const auto C=Index(Side?"hand_l":"hand_r");
                if (!A.IsValid() || !B.IsValid() || !C.IsValid() || !ChestBone.IsValid())
                {
                    Wide=0;
                    break;
                }
                auto InChest=[&](FCompactPoseBoneIndex Bone)
                {
                    FTransform T=Pose[Bone];
                    for (auto J=Bones.GetParentBoneIndex(Bone);J.GetInt()>0 && J!=ChestBone;J=Bones.GetParentBoneIndex(J))
                        T*=Pose[J];
                    return T.GetTranslation();
                };
                const FVector Elbow=InChest(B);
                const FVector ShoulderPoint=InChest(A);
                const FVector Upper=(Elbow-ShoulderPoint).GetSafeNormal();
                const FVector Forearm=(InChest(C)-Elbow).GetSafeNormal();
                Shoulders+=ShoulderPoint*(Side?1.:-1.);
                Direction[Side]=Upper;
                Wide=FMath::Min(Wide,FMath::SmoothStep(.55f,.84f,float(Upper|Forearm)));
            }
            if (Wide>0)
            {
                Shoulders.Normalize();
                const float Out=float(FMath::Min(Shoulders|Direction[1],-(Shoulders|Direction[0])));
                Wide*=FMath::SmoothStep(.45f,.76f,Out);
                // Keep both hands wider on defense and elbows
                // flexed on both sides. Leave spine, root and IK untouched.
                Mix(ReadyArms,Wide*(DefensiveArms?.64f:.92f),0,true);
            }
        }
        if (ThrowLook || ThrowHips)
        {
            // The spine carries the shoulders, arms, neck and head. Let the
            // hips trail a wrap until the follow-through finishes.
            Pose[Pelvis].SetRotation(FQuat(FVector::UpVector,FMath::DegreesToRadians(-ThrowHips))*Pose[Pelvis].GetRotation());
            const FVector Axis=Pose[Pelvis].GetRotation().UnrotateVector(FVector::UpVector);
            Pose[Spine].SetRotation(FQuat(Axis,FMath::DegreesToRadians(ThrowLook+ThrowHips))*Pose[Spine].GetRotation());
        }
        if (LobWeight>0)
        {
            if (LobMask&1) Mix(LobArms,LobWeight,1);
            if (LobMask&2) Mix(LobArms,LobWeight,-1);
        }
        if (TouchWeight>0)
        {
            if (HipCheck && TouchTake.Sequence)
            {
                FPoseContext Layer(Output);
                Read(Layer,TouchTake);
                for (auto J:Pose.ForEachBoneIndex())
                {
                    auto Parent=J;
                    while (Parent.GetInt()>0 && Parent!=Spine) Parent=Bones.GetParentBoneIndex(Parent);
                    if (Parent!=Spine) continue;
                    const FQuat Delta=FQuat::Slerp(FQuat::Identity,Layer.Pose[J].GetRotation(),TouchWeight);
                    Pose[J].SetRotation((Delta*Pose[J].GetRotation()).GetNormalized());
                    Pose[J].AddToTranslation(Layer.Pose[J].GetTranslation()*TouchWeight);
                }
            }
            else if (CosmeticHands) Mix(TouchTake,TouchWeight,0,true);
            else if (TouchTake.Sequence) ChestLayer(TouchTake,TouchWeight);
            else if (TouchJolt)
            {
                const FVector Axis=Pose[Pelvis].GetRotation().UnrotateVector(FVector::ForwardVector);
                Pose[Spine].SetRotation(FQuat(Axis,FMath::DegreesToRadians(JoltLean*TouchWeight))*Pose[Spine].GetRotation());
            }
        }
        const bool PlantCut=CutWeight>0 && (CutId==1 || CutId==2 || CutId==4);
        if (PlantCut) KneeWeight=CutWeight;
        if (Borrowed.Sequence && CutWeight>0)
        {
            FPoseContext Layer(Output);
            Read(Layer,Borrowed);
            if (CutMirror) MirrorTrio(Layer.Pose);
            // Rotate only, before the component-space reach solve. Keep hands,
            // sockets, feet and translations on the destination track.
            auto Rotate=[&](FCompactPoseBoneIndex J,float Weight)
            {
                if (J.IsValid())
                    Pose[J].SetRotation(FQuat::Slerp(Pose[J].GetRotation(),Layer.Pose[J].GetRotation(),Weight).GetNormalized());
            };
            if (CutId!=3 && CutId!=6)
            {
                Rotate(Spine,CutWeight);
                Rotate(Index("spine_02"),CutWeight);
                Rotate(Index("spine_03"),CutWeight);
            }
            for (bool LeftSide:{false,true})
            {
                if (PlantCut)
                {
                    const auto Hip=Index(LeftSide?"thigh_l":"thigh_r");
                    const auto Knee=Index(LeftSide?"calf_l":"calf_r");
                    if (Hip.IsValid() && Knee.IsValid())
                        DonorThigh[LeftSide]=Layer.Pose[Hip].GetRotation().RotateVector(Layer.Pose[Knee].GetTranslation());
                }
                if (CutId==3 && LeftSide==CutMirror) continue;
                const float W=CutWeight*((CutId==1 || CutId==2 || CutId==4 || CutId==7)?.45f:1.f);
                Rotate(Index(LeftSide?"clavicle_l":"clavicle_r"),W);
                Rotate(Index(LeftSide?"upperarm_l":"upperarm_r"),W);
                if (CutId==3 || CutId==5 || CutId==6 || CutId==10)
                    Rotate(Index(LeftSide?"lowerarm_l":"lowerarm_r"),W);
            }
        }
        if (RimLayer.Sequence && (RimWeight>0 || RimLegWeight>0))
        {
            FPoseContext Layer(Output);
            Read(Layer,RimLayer);
            if (PowerJoin.Sequence)
            {
                FPoseContext Power(Output);
                Read(Power,PowerJoin);
                if (MirrorJoin) MirrorTrio(Power.Pose);
                for (auto J:Layer.Pose.ForEachBoneIndex())
                    Layer.Pose[J].BlendWith(Power.Pose[J],PostTake.PowerBlend);
            }
            if (RimMirror) MirrorTrio(Layer.Pose);
            if (Extension.Sequence && ExtensionWeight>0)
            {
                FPoseContext Entry(Output);
                Read(Entry,Extension);
                if (ExtensionMirror) MirrorTrio(Entry.Pose);
                for (auto Joint:Layer.Pose.ForEachBoneIndex())
                    Layer.Pose[Joint].BlendWith(Entry.Pose[Joint],ExtensionWeight);
            }
            for (auto J:Pose.ForEachBoneIndex())
            {
                auto Parent=J;
                while (Parent.GetInt()>0 && Parent!=Spine && Parent!=Pelvis) Parent=Bones.GetParentBoneIndex(Parent);
                const bool DropTake=PostTake.Clip=="OB_Post_DropL" || PostTake.Clip=="OB_Post_DropR";
                const float Weight=Parent==Spine || (DropTake && Parent==Pelvis) ? RimWeight :
                    Parent==Pelvis ? RimLegWeight : 0.f;
                if (Weight>0) Pose[J].BlendWith(Layer.Pose[J],Weight);
            }
        }
        // The live plant solve and the contact, dribble and block IK passes
        // stay authoritative. Do not replace the contested finishing wrist.
        if (PairCue.Sequence && PairCue.Alpha>0)
        {
            FPoseContext Layer(Output);
            Read(Layer,{PairCue.Sequence,PairCue.Frame/30.});
            if (PairCue.Mirror) MirrorTrio(Layer.Pose);
            const auto L=Index("clavicle_l"), R=Index("clavicle_r");
            for (auto J:Pose.ForEachBoneIndex())
            {
                auto Parent=J;
                while (Parent.GetInt()>0 && Parent!=Spine && Parent!=Pelvis && Parent!=L && Parent!=R)
                    Parent=Bones.GetParentBoneIndex(Parent);
                if (Parent==Spine || ((Parent==L || Parent==R) && !PairCue.KeepArms && !TouchWeight))
                    Pose[J].BlendWith(Layer.Pose[J],PairCue.Alpha);
            }
        }
        // Passes, grips and ready hands may layer above the spine only.
        if (Playback.Playing)
            for (auto J:Pose.ForEachBoneIndex())
            {
                auto Ancestor=J;
                while (Ancestor.GetInt()>0 && Ancestor!=Spine && Ancestor!=Pelvis)
                    Ancestor=Bones.GetParentBoneIndex(Ancestor);
                if (Ancestor!=Spine) Pose[J]=CapturedBody[J.GetInt()];
            }
        // Resolve in component space with an analytic two-link leg. Keep the authored
        // knee pole, ankle rotation and segment lengths, even on an unreachable cut.
        TArray<FTransform,TInlineAllocator<64>> CS;
        CS.Reserve(Pose.GetNumBones());
        for (auto J:Pose.ForEachBoneIndex())
        {
            const int32 Parent=Bones.GetParentBoneIndex(J).GetInt();
            CS.Add(Parent<0?Pose[J]:Pose[J]*CS[Parent]);
        }
        // Aim, clip yaw and the counter-turn add together. Bound the actual
        // shoulder line after blending, before the arm reach uses its sockets.
        if (!Playback.Playing && Locomotion && Pump && Natural<1.f)
        {
            const auto UL=Index("upperarm_l"), UR=Index("upperarm_r");
            const auto TL=Index("thigh_l"), TR=Index("thigh_r");
            if (UL.IsValid() && UR.IsValid() && TL.IsValid() && TR.IsValid())
            {
                const FVector Across=CS[UL.GetInt()].GetLocation()-CS[UR.GetInt()].GetLocation();
                const FVector Hips=CS[TL.GetInt()].GetLocation()-CS[TR.GetInt()].GetLocation();
                const double Relative=FMath::FindDeltaAngleDegrees(Hips.Rotation().Yaw,Across.Rotation().Yaw);
                // Saturating the whole line makes the shoulders turn with
                // the hips. Reserve rotation for the opposing hip motion.
                const double HipAngle=FMath::FindDeltaAngleDegrees(double(Twist),Hips.Rotation().Yaw);
                const double Aim=FMath::Clamp(double(ShoulderTurn)*.15,-5.,5.);
                const double Oppose=Aim-1.75*HipAngle;
                const double Weight=FMath::SmoothStep(14.,22.,FMath::Abs(Relative));
                const double Desired=FMath::Lerp(Relative,Oppose,Weight);
                const double Excess=FMath::Max(0.,FMath::Abs(Desired)-16.);
                const double Limited=Desired-FMath::Sign(Desired)*Excess*Excess/(5.9+Excess);
                const double Correction=(Limited-Relative)*(1-Natural);
                if (FMath::Abs(Correction)>.001)
                {
                    const FQuat Parent=CS[Bones.GetParentBoneIndex(Spine).GetInt()].GetRotation();
                    const FQuat Adjust(FVector::UpVector,FMath::DegreesToRadians(Correction));
                    Pose[Spine].SetRotation(Parent.Inverse()*Adjust*Parent*Pose[Spine].GetRotation());
                    for (auto J:Pose.ForEachBoneIndex())
                        if (J.GetInt()>=Spine.GetInt())
                            CS[J.GetInt()]=Pose[J]*CS[Bones.GetParentBoneIndex(J).GetInt()];
                }
            }
        }
        const double InputZ=CS[Pelvis.GetInt()].GetLocation().Z;
        double BeforeReachZ=InputZ, Drop=0;
        FVector Goals[2]{};
        if (Playback.Playing)
        {
            // The actor origin includes lift, shoe offset and per-athlete scale.
            // Translate the entire pose once by the lowest heel or forefoot.
            double Plane=DBL_MAX;
            for (int FootSide=0;FootSide<2;++FootSide)
            {
                const auto Heel=Index(FootSide?"foot_l":"foot_r");
                const auto Toe=Index(FootSide?"ball_l":"ball_r");
                if (!Heel.IsValid() || !Toe.IsValid()) continue;
                Goals[FootSide]=World.TransformPosition(CS[Heel.GetInt()].GetLocation());
                for (auto PointIndex:{Heel,Toe})
                {
                    const double Z=World.TransformPosition(CS[PointIndex.GetInt()].GetLocation()).Z;
                    Plane=FMath::Min(Plane,Z-HeightOf(PointIndex,true)*World.GetScale3D().Z);
                }
            }
            if (Plane!=DBL_MAX)
            {
                const FVector LiftCS=World.InverseTransformVector(FVector(0,0,-Plane));
                const auto RootJoint=Bones.GetParentBoneIndex(Pelvis);
                Pose[Pelvis].AddToTranslation(RootJoint.IsValid() ?
                    CS[RootJoint.GetInt()].InverseTransformVector(LiftCS) : LiftCS);
                for (auto& SegmentCS:CS) SegmentCS.AddToTranslation(LiftCS);
                if (Audit)
                {
                    double FinalZ=DBL_MAX;
                    for (FName Key:{FName("foot_l"),FName("foot_r"),FName("ball_l"),FName("ball_r")})
                    {
                        const auto J=Index(Key);
                        if (J.IsValid()) FinalZ=FMath::Min(FinalZ,World.TransformPosition(CS[J.GetInt()].GetLocation()).Z-
                            HeightOf(J,true)*World.GetScale3D().Z);
                    }
                    UE_LOG(LogTemp,Display,TEXT("CMU_GROUND slot=%d t=%.5f clip=%d speed=%.3f rate=%.3f fade=%.3f before=%.4f after=%.4f"),
                        Player,Clock,int(Playback.Active.Clip),Speed,Playback.Active.Rate,Playback.Fade,Plane,FinalZ);
                }
            }
        }
        else
        {
            // Lateral takes crouch much deeper than the forward cycle. Filter
            // that change at the pelvis before reach correction, never at the feet.
            const auto Crown=Index("head");
            if (Locomotion && Crown.IsValid())
            {
                const double Raw=CS[Crown.GetInt()].GetLocation().Z;
                const double Floor=(132.-10.*Guarded)*Scale;
                const double Target=Raw<Floor ? FMath::Lerp(Floor,Raw,.12) : Raw;
                HeadHeight=PriorHeight>0 ? FMath::FInterpConstantTo(PriorHeight,Target,double(StepTime),40.) : Raw;
                const FVector Shift(0,0,FMath::Clamp(HeadHeight-Raw,-10.,14.));
                Pose[Pelvis].AddToTranslation(Shift);
                for (auto& Transform:CS) Transform.AddToTranslation(Shift);
            }
            // If the source has a low root, restore leg clearance before deriving
            // foot goals. The head filter and guarded offset share this budget.
            auto ShiftBody=[&](FVector DeltaCS)
            {
                const auto ParentBone=Bones.GetParentBoneIndex(Pelvis);
                Pose[Pelvis].AddToTranslation(ParentBone.IsValid() ?
                    CS[ParentBone.GetInt()].InverseTransformVector(DeltaCS) : DeltaCS);
                for (auto& BodyJoint:CS) BodyJoint.AddToTranslation(DeltaCS);
            };
            if (HeightGuard)
            {
                const double FloorShift=CourtHeight::Minimum(StandingZ,LowStance)-CS[Pelvis.GetInt()].GetLocation().Z;
                if (FloorShift>0) ShiftBody(FVector(0,0,FloorShift));
            }
            // The compact bind has a narrower shoulder span. Use joint spacing
            // instead of a fixed world distance for the ready stance.
            double HalfWidth=Width;
            if (Locomotion && ReadyFeet)
            {
                const auto Left=Index("upperarm_l"), Right=Index("upperarm_r");
                HalfWidth*=Left.IsValid() && Right.IsValid() ?
                    FVector::Distance(CS[Left.GetInt()].GetLocation(),CS[Right.GetInt()].GetLocation()) : 28.*Scale;
            }

            FVector ReachCenter[2]{};
            double ReachRadius[2]{};

            for (int32 Side=0; Side<2; ++Side)
            {
                const auto Ankle=Index(Side?"foot_l":"foot_r");
                if (Ankle.GetInt()<0) continue;
                const auto Knee=Bones.GetParentBoneIndex(Ankle);
                const auto Hip=Bones.GetParentBoneIndex(Knee);
                auto& A=CS[Ankle.GetInt()];
                auto& K=CS[Knee.GetInt()];
                auto& H=CS[Hip.GetInt()];
                const FVector Start=H.GetLocation(), Mid=K.GetLocation(), End=A.GetLocation();
                const float T=FMath::Frac(Phase+.5f*Side);
                auto& Lock=Feet[Side];
                Lock=PriorFeet[Side];
                const bool Still=Speed<(Tracking?.10f:.25f);
                // The traced walk has a longer support window than a run.
                // Its early heel strike must count toward that window too.
                const bool Cycle=Locomotion && !ReturnCross && !LayGround && !Still;
                if (!Cycle || !Lock.Valid) Lock.Early=0;
                const float Duty=Lock.Duty(Contact);
                const bool Plant=Ground && (Still || T<Duty);
                const FVector Foot=World.TransformPosition(End);
                // In local travel space the ankle moves backwards through contact.
                // Match that derivative on both ends of the return swing so a
                // released anchor never pops straight to a different clip's foot.
                const FVector Axis=World.GetRotation().RotateVector(
                    FRotator(0,Twist,0).RotateVector(FVector(Side?HalfWidth:-HalfWidth,0,0)));
                const FVector Track=World.GetLocation()+Axis;
                const FVector Forward(Velocity.GetSafeNormal(),0);
                const float U=FMath::Max(0.f,(T-Duty)/(1-Duty));
                const float Half=.5f*Contact*StrideCm;
                const float Fit=Cycle ? Natural : 0.f;
                FVector SourceGoal=Foot;
                FVector Strike=Track+Forward*Half;
                FQuat Rolling=A.GetRotation();
                if (Fit>0)
                {
                    const auto ToeIndex=Index(Side?"ball_l":"ball_r");
                    const FRotator TravelYaw(0,Twist,0);
                    if (ToeIndex.IsValid())
                    {
                        const FVector From=CS[ToeIndex.GetInt()].GetLocation()-End;
                        const FVector To=TravelYaw.RotateVector(Capture.Get(OpticalStride::Toe,Side));
                        Rolling=FQuat::FindBetweenNormals(From.GetSafeNormal(),To.GetSafeNormal())*Rolling;
                    }
                    // Scale the forward component by distance per cycle. Keep the
                    // measured ankle clearance independent of stride length.
                    const float Warp=FMath::Clamp(StrideCm/FMath::Lerp(208.26f,164.57f,OpticalWalk),.25f,1.24f);
                    auto Path=[&](float At)
                    {
                        const OpticalStride::FSample Sampled{At,OpticalWalk};
                        const FVector A0=Sampled.Get(OpticalStride::Ankle,Side);
                        const double LateralCm=Sampled.Get(OpticalStride::Sway).X+A0.X+
                            (Side?.5:-.5)*Sampled.Get(OpticalStride::Hips).X;
                        const double Across=(Side?1.:-1.)*FMath::Clamp(FMath::Abs(LateralCm),5.,16.)*Scale;
                        FVector Result=World.GetLocation()+Forward*(A0.Y*Warp)+
                            World.GetRotation().RotateVector(TravelYaw.RotateVector(FVector(Across,0,0)));
                        Result.Z=(10.+A0.Z)*Scale;
                        return Result;
                    };
                    SourceGoal=Path(Phase);
                    Strike=Path(.5f*Side);
                }
                FVector GoalWorld=Foot;
                if (LayGround && !DriveSteps)
                {
                    // Acquire each low ankle once and keep its sole orientation
                    // in court space through the accelerated gather.
                    const auto Toe=Index(Side?"ball_l":"ball_r");
                    bool Loaded=Foot.Z<=13 || (Toe.IsValid() &&
                        World.TransformPosition(CS[Toe.GetInt()].GetLocation()).Z<=7);
                    const FVector Sole(Foot.X,Foot.Y,10*Scale);
                    if (RimLegWeight>0)
                    {
                        // D10's camera solve flattens both ankles during the switch.
                        // Reuse its measured approach clearance (frames 0..4, cm)
                        // on the free foot, reversed for the departing left foot.
                        static constexpr float Clearance[]={15.2508f,18.9793f,14.2669f,6.3535f,0.f};
                        Loaded=OffenseView::TomahawkSupport(DunkFrame,Side==1);
                        if (!Loaded)
                        {
                            const float SwingPhase=Side ? (11.f-DunkFrame)/3.f : (DunkFrame-4.f)/4.f;
                            GoalWorld.Z=FMath::Max(Foot.Z,Sole.Z+Scale*WalkTrace::Sample(Clearance,SwingPhase));
                            if (!Side && GoalWorld.Z<=13) Loaded=true;
                        }
                    }
                    GoalWorld=Lock.PlantGoal(Loaded?Sole:GoalWorld,World.GetRotation()*A.GetRotation(),Loaded,FVector::ZeroVector);
                    if (Lock.Held) A.SetRotation(World.GetRotation().Inverse()*Lock.Sole);
                }
                else if (GuardPose || ReturnCross || (TrioTake.Sequence && !TrioUpper))
                {
                    // The pose already includes the stance width and swing path. Acquire
                    // each ankle after blending and hold it in court space through yaw.
                    const bool Loaded=TrioTake.Sequence ? TrioPose.StridePlanted(Side) : GuardPlant[Side];
                    GoalWorld=Lock.PlantGoal(Foot,World.GetRotation()*A.GetRotation(),Loaded,
                        (TrioTake.Sequence || ReturnCross) ? FVector::ZeroVector : GuardLead);
                    if (Lock.Held) A.SetRotation(World.GetRotation().Inverse()*Lock.Sole);
                    Lock.Swing=0;
                }
                else if (Locomotion || Tracking || DriveSteps)
                {
                    const float Lift=Lateral ? 9.f : Retreating ? 14.f : FMath::Clamp(Speed*3.8f,8.f,33.f);
                    const FVector Center=World.GetLocation();
                    const FVector Rest=Still && !DriveSteps && !ReadyFeet && Contain<=0 ? Foot : Track;
                    FVector Landing=Rest+Forward*(Still?0.f:Half);
                    if (Fit>0) Landing=FMath::Lerp(Landing,Strike,Fit);
                    Landing.Z=10*Scale;
                    const bool OtherStepping=(Side ? Feet[0] : PriorFeet[1]).Swing>0;
                    const bool Replant=!Cycle && Lock.Held && (!ReadyFeet || !OtherStepping) &&
                        (FVector::Dist2D(Lock.Anchor,Rest)>40*Scale ||
                        (Still && FVector::Dist2D(Lock.Anchor,Rest)>(ReadyFeet?5:19)*Scale && !OtherStepping &&
                         (Side==0 || ReadyFeet || FVector::Dist2D(PriorFeet[0].Anchor,Center)<32*Scale)));
                    if (!Lock.Valid)
                    {
                        Lock.Anchor=Landing;
                        Lock.LastGoal=Lock.Release=Landing;
                        Lock.Held=Plant;
                        Lock.Sole=World.GetRotation()*A.GetRotation();
                    }
                    // Returning to travel cancels any in-progress stance timer.
                    if (Cycle && Lock.Swing>0)
                    {
                        Lock.Release=Lock.LastGoal;
                        Lock.Swing=0;
                    }
                    const bool LandingEarly=!Still && U>.5f && Lock.Swing<=0 && (!Cycle || Lock.Early>0);
                    if (Lock.Held && ((!Plant && !LandingEarly) || Replant))
                        Lock.LiftOff(Cycle,Replant);
                    if (Still) Lock.SettleAtRest(Landing);
                    float Swing=U;
                    if (Lock.Swing>0)
                    {
                        Lock.Swing=FMath::Max(0.f,Lock.Swing-StepTime);
                        Swing=1-Lock.Swing*10.f;
                    }
                    if (Plant && !Lock.Held && Lock.Swing<=0)
                    {
                        Lock.Early=0;
                        Lock.PlantGoal(Landing,World.GetRotation()*A.GetRotation(),true,
                            -Forward*(Still?0.f:T*StrideCm));
                    }
                    if (Lock.Held)
                    {
                        GoalWorld=Lock.Anchor;
                        if (Fit>0)
                        {
                            const FVector Difference=SourceGoal-Lock.Anchor;
                            GoalWorld+=FVector(Difference.X,Difference.Y,0).GetClampedToMaxSize(2.)*Fit;
                            GoalWorld.Z=FMath::Lerp(GoalWorld.Z,SourceGoal.Z,double(Fit));
                        }
                        A.SetRotation(World.GetRotation().Inverse()*Lock.Sole);
                    }
                    else
                    {
                        const float Arc=FMath::Sin(PI*Swing);
                        const float Alpha=FMath::SmoothStep(0.f,1.f,Swing);
                        const float Clearance=Lift*Arc;
                        if (Lock.Swing>0 || Still)
                            GoalWorld=FMath::Lerp(Lock.Release,Landing,Alpha);
                        else
                        {
                            // Ease out of support in world space. The swing itself
                            // follows the hip, even during a high-speed reversal.
                            const float Travel=FMath::Lerp(-Half,Half,Alpha);
                            GoalWorld=FMath::Lerp(Lock.Release,Track+Forward*Travel,
                                FMath::SmoothStep(0.f,.16f,Swing));
                        }
                        GoalWorld.Z=FMath::Lerp(Lock.Release.Z,Landing.Z,Alpha)+
                            (Still && Lock.Release.Z>Landing.Z+1 ? 0.f : Clearance*Scale);
                        if (CrossStep>0 && (Axis|Forward)<0)
                            GoalWorld+=Forward*(24.f*Scale*Arc*CrossStep/.18f);
                        if (Fit>0)
                        {
                            const FVector Free=FMath::Lerp(Lock.Release,SourceGoal,FMath::SmoothStep(0.f,.12f,Swing));
                            GoalWorld=FMath::Lerp(GoalWorld,Free,Fit);
                        }
                        if (Cycle) GoalWorld=Lock.SwingTarget(GoalWorld,Speed,StepTime);
                        if (DriveSteps && !Still)
                        {
                            const auto Toe=Index(Side?"ball_l":"ball_r");
                            const double ToeDrop=Toe.IsValid() ?
                                Foot.Z-World.TransformPosition(CS[Toe.GetInt()].GetLocation()).Z : 0.;
                            if (Lock.DriveContact(GoalWorld,Landing.Z,ToeDrop,Swing,World.GetRotation()*A.GetRotation()))
                                A.SetRotation(World.GetRotation().Inverse()*Lock.Sole);
                        }
                        else if (!Still && Fit<.05f && Lock.TouchDown(GoalWorld,Landing.Z,Swing,World.GetRotation()*A.GetRotation()))
                        {
                            if (Cycle) Lock.Early=1.f-T;
                            A.SetRotation(World.GetRotation().Inverse()*Lock.Sole);
                        }
                    }
                }
                if (Fit>0)
                    A.SetRotation(FQuat::Slerp(A.GetRotation(),Rolling,Fit).GetNormalized());
                Lock.LastGoal=GoalWorld;
                Lock.Valid=Ground;
                Goals[Side]=GoalWorld;
                if (Ground && !Legacy && Lock.Held)
                {
                    const FVector Target=World.InverseTransformPosition(GoalWorld);
                    const double Radius=(Mid-Start).Size()+(End-Mid).Size()-.1;
                    ReachCenter[Side]=Target-Start;
                    ReachRadius[Side]=Radius;
                    const double ReachZ=FMath::Sqrt(FMath::Max(0.,Radius*Radius-FVector::DistSquared2D(Target,Start)));
                    Drop=FMath::Max(Drop,Start.Z-Target.Z-ReachZ);
                }
            }
            BeforeReachZ=CS[Pelvis.GetInt()].GetLocation().Z;
            // Apply captured compression after recording both ankle targets.
            Drop=FMath::Max(Drop,SecondaryDrop);
            if (Drop>0)
            {
                FVector Offset(0,0,-FMath::Min(Drop,18.));
                // A moving actor may reach the end of a planted leg even after
                // crouching. Shift the pelvis toward support before solving the
                // knees. Both legs share one correction, without stretching either.
                if (Drop>18.)
                {
                    for (int Pass=0;Pass<4;++Pass)
                    {
                        bool Reached=true;
                        for (int Side=0;Side<2;++Side)
                        {
                            const double Radius=ReachRadius[Side];
                            if (Radius<=0) continue;
                            const FVector Gap=ReachCenter[Side]-Offset;
                            if (Gap.SizeSquared()<=Radius*Radius) continue;
                            Offset+=Gap-Gap.GetClampedToMaxSize(Radius);
                            Reached=false;
                        }
                        if (Reached) break;
                    }
                }
                // The reach projections above can exceed the initial 18 cm cap.
                // Give up an unreachable anchor before folding the whole body.
                if (HeightGuard) Offset=CourtHeight::Limit(Offset,BeforeReachZ,StandingZ,LowStance);
                ShiftBody(Offset);
            }
            for (int32 Side=0; Side<2; ++Side)
            {
                const auto Ankle=Index(Side?"foot_l":"foot_r");
                if (Ankle.GetInt()<0) continue;
                const auto Knee=Bones.GetParentBoneIndex(Ankle);
                const auto Hip=Bones.GetParentBoneIndex(Knee);
                auto& A=CS[Ankle.GetInt()];
                auto& K=CS[Knee.GetInt()];
                auto& H=CS[Hip.GetInt()];
                const FVector Start=H.GetLocation(), Mid=K.GetLocation(), End=A.GetLocation();
                const FVector GoalWorld=Goals[Side];
                const auto& Lock=Feet[Side];
                if ((Ground || KneeWeight>0) && !Legacy)
                {
                    const double Upper=(Mid-Start).Size(), Lower=(End-Mid).Size();
                    FVector Target=Ground || SecondaryDrop>0 ? World.InverseTransformPosition(GoalWorld) : End;
                    if (HeightGuard && Ground && FVector::Distance(Start,Target)>Upper+Lower)
                    {
                        // Project onto the reachable circle at the same floor height.
                        const double Dz=Target.Z-Start.Z;
                        const double ReachXY=FMath::Sqrt(FMath::Max(0.,FMath::Square(Upper+Lower-.01)-Dz*Dz));
                        const FVector XY=FVector(Target.X-Start.X,Target.Y-Start.Y,0).GetClampedToMaxSize(ReachXY);
                        Target=Start+XY+FVector(0,0,Dz);
                        Feet[Side].LastGoal=World.TransformPosition(Target);
                        if (Lock.Held && FVector::Dist2D(Feet[Side].LastGoal,Lock.Anchor)>2.)
                            Feet[Side].LiftOff(true,false);
                    }
                    const FVector D=(Target-Start).GetSafeNormal();
                    const double L=FMath::Clamp((Target-Start).Size(),FMath::Abs(Upper-Lower)+.01,Upper+Lower-.01);
                    const double Along=(Upper*Upper-Lower*Lower+L*L)/(2*L);
                    const FVector BendAxis=Locomotion && ReadyFeet ?
                        FRotator(0,Twist,0).RotateVector(FVector(Side?.35:-.35,1,0)) : Mid-Start;
                    FVector Pole=FVector::VectorPlaneProject(BendAxis,D).GetSafeNormal();
                    if (Natural>0)
                    {
                        const FVector Hint=FRotator(0,Twist,0).RotateVector(Capture.Get(OpticalStride::Knee,Side));
                        FVector Captured=FVector::VectorPlaneProject(Hint,D).GetSafeNormal();
                        const FVector Ahead=FRotator(0,Twist,0).RotateVector(FVector::RightVector);
                        if ((Captured|Ahead)<.35) Captured=FVector::VectorPlaneProject(Ahead,D).GetSafeNormal();
                        Pole=FMath::Lerp(Pole,Captured,double(Natural)).GetSafeNormal();
                    }
                    if (KneeWeight>0 && !DonorThigh[Side].IsNearlyZero())
                    {
                        const FVector Hint=CS[Bones.GetParentBoneIndex(Hip).GetInt()].GetRotation().RotateVector(DonorThigh[Side]);
                        const FVector To=FVector::VectorPlaneProject(Hint,D).GetSafeNormal();
                        if ((Pole|To)>0) Pole=FMath::Lerp(Pole,To,double(KneeWeight)).GetSafeNormal();
                    }
                    if (!Pole.IsNearlyZero() && !D.IsNearlyZero())
                    {
                        const FVector Bend=Start+D*Along+Pole*FMath::Sqrt(FMath::Max(0.,Upper*Upper-Along*Along));
                        const FVector Goal=Start+D*L;
                        H.SetRotation(FQuat::FindBetweenNormals((Mid-Start).GetSafeNormal(),(Bend-Start).GetSafeNormal())*H.GetRotation());
                        K.SetRotation(FQuat::FindBetweenNormals((End-Mid).GetSafeNormal(),(Goal-Bend).GetSafeNormal())*K.GetRotation());
                        K.SetLocation(Bend);
                        A.SetLocation(Goal);
                        Pose[Hip]=H.GetRelativeTransform(CS[Bones.GetParentBoneIndex(Hip).GetInt()]);
                        Pose[Knee]=K.GetRelativeTransform(H);
                        Pose[Ankle]=A.GetRelativeTransform(K);
                    }
                }
                if (GuardAudit && (GuardPose || Tracking) && Lock.Held)
                {
                    const FVector W=World.TransformPosition(A.GetLocation());
                    UE_LOG(LogTemp,Display,TEXT("GUARD PLANT d=%d foot=%d rate=%.3f driftCm=%.4f clip=%s"),
                        Player,Side,ShuffleRate,FVector::Dist(W,GoalWorld),*Base.Sequence->GetName());
                }
                if (Audit && Ground)
                {
                    const FVector W=World.TransformPosition(A.GetLocation());
                    UE_LOG(LogTemp,Display,TEXT("STRIDE %d %d %.5f %.3f %.3f %.3f %.3f %.3f %d"),
                        Player,Side,Clock,Speed,W.X,W.Y,W.Z,Phase,int32(Lock.Held));
                    if ((Locomotion || GuardPose || ReturnCross || LayGround) && Lock.Held)
                        UE_LOG(LogTemp,Display,TEXT("SUPPORT %d %d %.5f %.5f"),Player,Side,Clock,
                            FVector::Dist2D(W,Lock.Anchor));
                    if (Tracking)
                        UE_LOG(LogTemp,Display,TEXT("FOOTLOCK %d %d %.5f %d %.3f %.3f %.3f %.3f %s"),
                            Player,Side,Clock,int32(Lock.Held),W.X,W.Y,W.Z,FVector::Dist(W,GoalWorld),Support?TEXT("offense"):TEXT("defense"));
                }
            }
            if (!HeightGuard && Locomotion && Crown.IsValid()) HeadHeight=CS[Crown.GetInt()].GetLocation().Z;
        }
        if (Audit && HeightGuard)
            UE_LOG(LogTemp,Display,TEXT("GAIT_HEIGHT %d %.5f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %s"),
                Player,Clock,Speed,StandingZ,InputZ,BeforeReachZ,Drop,HeightOf(Pelvis,false),
                HeightOf(Index("calf_l"),false),HeightOf(Index("calf_r"),false),*Base.Sequence->GetName());
        if (Audit && Locomotion)
        {
            const auto Upper=Index("spine_05"), Head=Index("head");
            if (Upper.IsValid() && Head.IsValid())
            {
                const auto UL=Index("upperarm_l"), UR=Index("upperarm_r");
                const auto TL=Index("thigh_l"), TR=Index("thigh_r");
                if (UL.IsValid() && UR.IsValid() && TL.IsValid() && TR.IsValid())
                {
                    const FVector Across=CS[UL.GetInt()].GetLocation()-CS[UR.GetInt()].GetLocation();
                    const FVector Hips=CS[TL.GetInt()].GetLocation()-CS[TR.GetInt()].GetLocation();
                    UE_LOG(LogTemp,Display,TEXT("STANCE %d %.5f %.3f %.3f %.3f %.3f"),Player,Clock,
                        Across.Size(),FVector::Dist2D(Goals[0],Goals[1]),Hips.Rotation().Yaw,Across.Rotation().Yaw);
                }
                const FVector Line=CS[Upper.GetInt()].GetLocation()-CS[Pelvis.GetInt()].GetLocation();
                const FVector Local=FRotator(0,Twist,0).UnrotateVector(Line);
                UE_LOG(LogTemp,Display,TEXT("POSTURE %d %.5f %.3f %.6f %.3f %.3f %d"),Player,Clock,Speed,
                    Phase,FMath::RadiansToDegrees(FMath::Atan2(Local.Y,Local.Z)),CS[Head.GetInt()].GetLocation().Z,int32(Pump));
            }
        }
        if (OpticalArms.Track && !Swat.Weight && !TouchWeight)
            UpperMotion::Apply(OpticalArms,Pose,CS,Index);
        if ((Pump && OpticalArms.Track!=UpperMotion::Back) || HandleFreeSide!=INDEX_NONE)
        {
            // Local +Y is forward, -X is the right hand. Reach from the
            // post-plant shoulder so the push follows the torso's lean.
            for (int32 Side=0;Side<2;++Side)
            {
                const auto Wrist=Index(Side?"hand_l":"hand_r");
                const auto Palm=Index(Side?"ball_socket_l":"ball_socket_r");
                if (!Wrist.IsValid() || !Palm.IsValid()) continue;
                const auto Elbow=Bones.GetParentBoneIndex(Wrist);
                const auto Shoulder=Bones.GetParentBoneIndex(Elbow);
                auto& U=CS[Shoulder.GetInt()];
                auto& L=CS[Elbow.GetInt()];
                auto& W=CS[Wrist.GetInt()];
                const double Sign=Side?1.:-1.;
                if (HandleFreeSide!=INDEX_NONE && Side!=HandleFreeSide) continue;
                const float Weight=HandleFreeSide!=INDEX_NONE ? 0.f : (Side ? Beat.LeftWeight() : 1-Beat.LeftWeight());
                const double Push=Beat.Push();
                const double Active=FMath::SmoothStep(0.f,.46f,Weight);
                // Always own the free arm in 3v3. Defender proximity changes
                // the reach, never the amount of locomotion arm swing.
                const double LayerWeight=LimitArms ? 1. : FMath::Max(Active,ShieldWeight);
                if (LayerWeight<=0) continue;
                const FVector Guard(Sign*23+MarkX*21,22+MarkY*20,117);
                FVector ElbowGuide(Sign*.45,-1,-.55);
                const FVector Drive=LimitArms ? DribbleStyle.Arm[Side].Sample(Beat.Phase,Side,Spread,ElbowGuide) :
                    FVector(Sign*Spread,29-5*Push,117-24*Push);
                FVector Target=FMath::Lerp(Guard,Drive,Active)*Scale;
                if (LimitArms && Active<1.)
                {
                    // Work down from the evaluated shoulder, including torso
                    // lean. A small counter-pulse follows the dribble beat.
                    const double Length=(U.GetLocation()-L.GetLocation()).Size()+
                        (L.GetLocation()-W.GetLocation()).Size();
                    const FVector Balance(Sign*.09+.17*MarkX*ShieldWeight,
                        .49+.06*Push+.10*MarkY*ShieldWeight,-.52+.06*Push);
                    Target=FMath::Lerp(U.GetLocation()+Balance*Length,Drive*Scale,Active);
                    ElbowGuide=FMath::Lerp(FVector(Sign*.42,-.65,-1),ElbowGuide,Active);
                }
                const FVector Fingers=CS[Palm.GetInt()].GetLocation()-W.GetLocation();
                // Fix roll as well as direction. With fingers forward, the
                // little finger belongs outside the index on both hands.
                const auto Pointer=Index(Side?"index_01_l":"index_01_r");
                const auto Pinky=Index(Side?"pinky_01_l":"pinky_01_r");
                const FQuat OriginalWrist=W.GetRotation();
                CarryBounce::Reach(U,L,W,Target,ElbowGuide,Fingers);
                if (Pointer.IsValid() && Pinky.IsValid())
                {
                    const FVector Across=CS[Pinky.GetInt()].GetLocation()-CS[Pointer.GetInt()].GetLocation();
                    const auto SourceFrame=FRotationMatrix::MakeFromXY(Fingers,Across).ToQuat();
                    const FVector Aim(Sign*.16,1,.12-.65*Push*Active);
                    const auto GoalFrame=FRotationMatrix::MakeFromXY(Aim,FVector(Sign,0,0)).ToQuat();
                    W.SetRotation(GoalFrame*SourceFrame.Inverse()*OriginalWrist);
                }
                Pose[Shoulder].BlendWith(U.GetRelativeTransform(CS[Bones.GetParentBoneIndex(Shoulder).GetInt()]),LayerWeight);
                Pose[Elbow].BlendWith(L.GetRelativeTransform(U),LayerWeight);
                Pose[Wrist].BlendWith(W.GetRelativeTransform(L),LayerWeight);
            }
        }
        if (SquareWeight>0)
        {
            const auto* Track=SquareGuard ? ShotGather20::Guard : ShotGather20::Forward;
            const int32 K=FMath::Clamp(int32(SquareFrame),0,8);
            const auto& A=Track[K];
            const auto& B=Track[K+1];
            const auto R=Index("upperarm_r"), Lft=Index("upperarm_l");
            if (R.IsValid() && Lft.IsValid())
            {
                const FVector Mid=(CS[R.GetInt()].GetLocation()+CS[Lft.GetInt()].GetLocation())*.5;
                const FVector Grip=Mid+FMath::Lerp(A.Grip,B.Grip,SquareFrame-K);
                for (bool Left:{false,true})
                {
                    const auto Wrist=Index(Left?"hand_l":"hand_r"), Palm=Index(Left?"ball_socket_l":"ball_socket_r");
                    if (!Wrist.IsValid() || !Palm.IsValid()) continue;
                    const auto Elbow=Bones.GetParentBoneIndex(Wrist), Shoulder=Bones.GetParentBoneIndex(Elbow);
                    auto U=CS[Shoulder.GetInt()], L=CS[Elbow.GetInt()], W=CS[Wrist.GetInt()];
                    const FVector Pole=FMath::Lerp(Left?A.LeftPole:A.RightPole,Left?B.LeftPole:B.RightPole,SquareFrame-K);
                    const FVector Target=Grip+FVector(Left?CarryBounce::RadiusCm:-CarryBounce::RadiusCm,0,0);
                    CarryBounce::Reach(U,L,W,Target,Pole,CS[Palm.GetInt()].GetLocation()-W.GetLocation());
                    Pose[Shoulder].BlendWith(U.GetRelativeTransform(CS[Bones.GetParentBoneIndex(Shoulder).GetInt()]),SquareWeight);
                    Pose[Elbow].BlendWith(L.GetRelativeTransform(U),SquareWeight);
                    Pose[Wrist].BlendWith(W.GetRelativeTransform(L),SquareWeight);
                }
            }
        }
        if (PostTime>=0)
        {
            // Retarget the traced post fake in shoulder space. The post
            // motor still owns translation, facing, legs and the drop exit.
            constexpr int LastPost=UE_ARRAY_COUNT(PostTrace::Samples)-1;
            const float SampleAt=FMath::Min(PostTime*30.f,float(LastPost));
            const int K=FMath::Min(int(SampleAt),LastPost-1);
            const auto& A=PostTrace::Samples[K];
            const auto& B=PostTrace::Samples[K+1];
            const float Blend=FMath::SmoothStep(0.f,.1f,PostTime);
            for (int32 Side=0;Side<2;++Side)
            {
                const auto Wrist=Index(Side?"hand_l":"hand_r");
                const auto Palm=Index(Side?"ball_socket_l":"ball_socket_r");
                if (!Wrist.IsValid() || !Palm.IsValid()) continue;
                const auto Elbow=Bones.GetParentBoneIndex(Wrist);
                const auto Shoulder=Bones.GetParentBoneIndex(Elbow);
                auto U=CS[Shoulder.GetInt()],L=CS[Elbow.GetInt()],W=CS[Wrist.GetInt()];
                const bool LeftTrack=bool(Side)!=PostLeft;
                const FVector Flip(PostLeft?-1:1,1,1);
                const FVector HandDelta=Flip*FMath::Lerp(LeftTrack?A.WristL:A.WristR,LeftTrack?B.WristL:B.WristR,SampleAt-K);
                const FVector Pole=Flip*FMath::Lerp(LeftTrack?A.ElbowL:A.ElbowR,LeftTrack?B.ElbowL:B.ElbowR,SampleAt-K);
                const FVector Fingers=CS[Palm.GetInt()].GetLocation()-W.GetLocation();
                CarryBounce::Reach(U,L,W,U.GetLocation()+HandDelta*Scale,Pole,Fingers);
                Pose[Shoulder].BlendWith(U.GetRelativeTransform(CS[Bones.GetParentBoneIndex(Shoulder).GetInt()]),Blend);
                Pose[Elbow].BlendWith(L.GetRelativeTransform(U),Blend);
                Pose[Wrist].BlendWith(W.GetRelativeTransform(L),Blend);
            }
        }
        // Preserve lower-body locomotion. Until paired takes arrive, reach
        // with both arms on a jam and only the near arm on a late attempt.
        if (TouchWeight>0 && !TouchJolt && (HipCheck || CosmeticHands || !TouchTake.Sequence))
        for (bool Left:{false,true})
        {
            if ((HipCheck || LateReach) && Left!=TouchLeft) continue;
            const auto Wrist=Index(Left?"hand_l":"hand_r"), Palm=Index(Left?"ball_socket_l":"ball_socket_r");
            if (!Wrist.IsValid() || !Palm.IsValid()) continue;
            const auto Elbow=Bones.GetParentBoneIndex(Wrist), Shoulder=Bones.GetParentBoneIndex(Elbow);
            auto U=CS[Shoulder.GetInt()], L=CS[Elbow.GetInt()], W=CS[Wrist.GetInt()];
            const double Sign=Left ? 1. : -1.;
            FVector Aim=TouchPoint+FVector(HipCheck ? 0. : Sign*TouchSpread,0,0);
            if (CosmeticHands)
            {
                // Leave elbow flex even when the opponent runs out of reach during the fade.
                const FVector Origin=U.GetLocation();
                const double Span=(L.GetLocation()-Origin).Size()+(W.GetLocation()-L.GetLocation()).Size();
                Aim=Origin+(Aim-Origin).GetClampedToMaxSize(.925*Span);
            }
            CarryBounce::Reach(U,L,W,Aim,FVector(Sign*.45,-1,-.55),CS[Palm.GetInt()].GetLocation()-W.GetLocation());
            Pose[Shoulder].BlendWith(U.GetRelativeTransform(CS[Bones.GetParentBoneIndex(Shoulder).GetInt()]),TouchWeight);
            Pose[Elbow].BlendWith(L.GetRelativeTransform(U),TouchWeight);
            Pose[Wrist].BlendWith(W.GetRelativeTransform(L),TouchWeight);
        }
        if (Swat.Weight>0)
        {
            // Keep the sampled jump legs and off arm. Rebuild the striking
            // chain from this mesh's reference lengths, after all overlays.
            const auto Collar=Index(Swat.Left?"clavicle_l":"clavicle_r");
            const auto Socket=Index(Swat.Left?"ball_socket_l":"ball_socket_r");
            if (Collar.IsValid() && Socket.IsValid())
            {
                const auto Wrist=Bones.GetParentBoneIndex(Socket);
                const auto Elbow=Bones.GetParentBoneIndex(Wrist);
                const auto Shoulder=Bones.GetParentBoneIndex(Elbow);
                auto& Palm=CS[Socket.GetInt()];
                for (auto J:Pose.ForEachBoneIndex())
                {
                    const auto Parent=Bones.GetParentBoneIndex(J);
                    CS[J.GetInt()]=Bones.GetRefPoseTransform(J);
                    if (Parent.IsValid()) CS[J.GetInt()]*=CS[Parent.GetInt()];
                    if (J==Pelvis)
                    {
                        auto& Hip=CS[J.GetInt()];
                        Hip.SetLocation(Swat.Lean.RotateVector(Hip.GetLocation())+FVector(0,0,FBlockPose::ToeOff));
                        Hip.SetRotation(Swat.Lean*Hip.GetRotation());
                    }
                }
                Swat.Arm(CS[Collar.GetInt()],CS[Shoulder.GetInt()],CS[Elbow.GetInt()],
                         CS[Wrist.GetInt()],Palm);
                auto Apply=[&](FCompactPoseBoneIndex J)
                {
                    const auto Parent=Bones.GetParentBoneIndex(J);
                    const auto& Up=CS[Parent.GetInt()];
                    const FTransform LocalPose=CS[J.GetInt()].GetRelativeTransform(Up);
                    Pose[J].BlendWith(LocalPose,Swat.Weight);
                };
                Pose[Socket].BlendWith(Bones.GetRefPoseTransform(Socket),Swat.Weight);
                for (auto J=Wrist;J.IsValid();J=Bones.GetParentBoneIndex(J))
                {
                    Apply(J);
                    if (J==Pelvis) break;
                }
            }
        }
        // Include late pass, gather, swat and off-ball IK in the same budget.
        FinishArms(Pose);
        // A taller bind can run out of shoulder travel even when the common
        // forward rig reaches. Follow through with the airborne body, keeping
        // the arm links and palm socket rigid. Never move the simulation.
        if (Swat.Weight>0 && Pelvis.IsValid() && ResolveSwat)
        {
            const auto Socket=Index(Swat.Left?"ball_socket_l":"ball_socket_r");
            if (Socket.IsValid())
            {
                FTransform PalmPose=Pose[Socket];
                for (auto J=Bones.GetParentBoneIndex(Socket);J.IsValid();J=Bones.GetParentBoneIndex(J))
                    PalmPose*=Pose[J];
                const FVector Delta=Swat.Target-PalmPose.GetLocation();
                const auto Parent=Bones.GetParentBoneIndex(Pelvis);
                FTransform RootPose=FTransform::Identity;
                for (auto J=Parent;J.IsValid();J=Bones.GetParentBoneIndex(J)) RootPose*=Pose[J];
                const FVector Follow=(Delta-Delta.GetClampedToMaxSize(7.)).GetClampedToMaxSize(30.);
                Pose[Pelvis].AddToTranslation(RootPose.InverseTransformVector(Follow)*Swat.Weight);
            }
        }
        Last.Reset(Pose.GetNumBones());
        for (auto J:Pose.ForEachBoneIndex()) Last.Add(Pose[J]);
        return true;
    }
};
}

FAnimInstanceProxy* URimStride::CreateAnimInstanceProxy() { return new FStrideProxy(this); }
void URimStride::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) { delete static_cast<FStrideProxy*>(InProxy); }

void URimStride::Drive(USkeletalMeshComponent* Body,const FMatch& Match,int32 Player,float Dt,const FString& Folder,
                       const FTrioMotion::FPose& Trio,const FOffBallHands::FCue* Hands,const FPaintPair::FCue* Pair,bool CatchTarget)
{
    auto* Single=Body->GetSingleNodeInstance();
    auto* Seq=Single?Cast<UAnimSequence>(Single->GetAnimationAsset()):nullptr;
    auto* Blend=Single ? Cast<UBlendSpace>(Single->GetAnimationAsset()) : nullptr;
    UAnimSequence* Idle=nullptr;
    const float SignedSpeed=(Match.IsPlayer(Player)) ? Match.A[Player].GuardState.LateralMps*100 : 0;
    const float Weight=FMath::Clamp(FMath::Abs(SignedSpeed)/GuardFootwork::MaxCmS,0.f,1.f);
    if (Blend)
    {
        for (const auto& Sample:Blend->GetBlendSamples())
        {
            if (Sample.SampleValue.X==0) Idle=Sample.Animation.Get();
            else if (Sample.SampleValue.X*SignedSpeed>0) Seq=Sample.Animation.Get();
        }
        if (!Seq) Seq=Idle;
    }
    if (!Seq) return;
    const double Time=Single->GetCurrentTime()*(Blend ? Seq->GetPlayLength() : 1.f);
    auto* Instance=Cast<URimStride>(Body->GetPostProcessInstance());
    if (!Instance)
    {
        const FString Path=TEXT("/Game/Hoops/Stride/")+FPaths::GetCleanFilename(Folder)+TEXT("/");
        // During a rolling import the original single-node player remains usable.
        if (!FPackageName::DoesPackageExist(Path+TEXT("ABP_Stride"))) return;
        auto* BP=LoadClass<URimStride>(nullptr,*(Path+TEXT("ABP_Stride.ABP_Stride_C")));
        if (!BP) return;
        // The default forced reinit discards the single-node clip already
        // sought by Animate. Keep its asset, position and playback state
        // when installing the stride layer, including on the first finish.
        Body->SetOverridePostProcessAnimBP(BP,false);
        Body->InitializeAnimScriptInstance(false);
        Instance=Cast<URimStride>(Body->GetPostProcessInstance());
        if (!Instance) return;
        for (const TCHAR* Key:PostMotion::Assets)
        {
            const FString Asset=Folder/Key;
            if (FPackageName::DoesPackageExist(Asset))
                if (auto* Take=LoadObject<UAnimSequence>(nullptr,*(Asset+TEXT(".")+Key)))
                    Instance->Takes.Add(Key,Take);
        }
        for (const auto& W:ContestedLayup::Windows)
        {
            const FString Asset=Folder/W.Name;
            if (FPackageName::DoesPackageExist(Asset))
                if (auto* Take=LoadObject<UAnimSequence>(nullptr,*(Asset+TEXT(".")+W.Name)))
                    Instance->Takes.Add(FName(W.Name),Take);
        }
        for (const TCHAR* Key : {TEXT("HandUp_Contest"),TEXT("BodyBlock_Brace"),TEXT("Def_Two_Hand_Wall"),
            TEXT("OB_Rim_Running"),TEXT("Layup_L"),TEXT("Layup_R"),TEXT("OB_Rim_Extension"),TEXT("OB_Rim_Bite"),TEXT("OB_Power_Lay"),TEXT("OB_Rim_D01"),TEXT("OB_Rim_D08"),TEXT("OB_Rim_D09"),TEXT("OB_Rim_D10"),TEXT("OB_Rim_D22")})
            if (auto* Take=LoadObject<UAnimSequence>(nullptr,*(Folder/Key+TEXT(".")+Key)))
                Instance->Takes.Add(Key,Take);
        for (const TCHAR* Key : {TEXT("Def_DropStep_L"),TEXT("Def_DropStep_R"),
            TEXT("Dunk_I"),TEXT("TT_K17_B05"),TEXT("TT_JabRecover_L"),TEXT("TT_JabRecover_R"),TEXT("BallProtect_R"),
            TEXT("OB_Hesitation_Drop_L"),TEXT("OB_Hesitation_Drop_R"),TEXT("A21_ChaseContest"),
            TEXT("Dunk_H"),TEXT("OB_InAndOut_R"),TEXT("OB_InAndOut_L"),TEXT("UL_Tala_AirSwitch"),
            TEXT("UL_Dani_UpAndUnder"),TEXT("Trio_LaidOutC"),
            TEXT("A12_MissStep"),TEXT("A12_PassReset"),TEXT("A12_HopCatch"),TEXT("A12_WristHold"),
            TEXT("A12_ReturnPickup"),TEXT("A12_FlyBy"),TEXT("A12_RimSway"),
            TEXT("AlleyOop_Call"),TEXT("AlleyOop_Catch_OneHand_L"),
            TEXT("AlleyOop_Catch_OneHand_R"),TEXT("AlleyOop_Catch_TwoHand")})
        {
            const FString AssetPath=Folder/TEXT("TimingV2")/Key;
            if (FPackageName::DoesPackageExist(AssetPath))
                if (auto* Overlay=LoadObject<UAnimSequence>(nullptr,*(AssetPath+TEXT(".")+Key)))
                    Instance->Takes.Add(Key,Overlay);
        }
        for (const TCHAR* Key : {TEXT("Ready"),TEXT("Stance"),TEXT("Bounce"),TEXT("BounceL"),
            TEXT("JogFree"),TEXT("JogBall"),TEXT("JogBallL"),TEXT("RunFree"),TEXT("RunBall"),TEXT("RunBallL"),
            TEXT("TurboFree"),TEXT("TurboBall"),TEXT("TurboBallL"),TEXT("ShuffleL"),TEXT("ShuffleR"),
            TEXT("Retreat"),TEXT("Launch"),TEXT("Brake"),TEXT("TurnL"),TEXT("TurnR"),TEXT("Cut90L"),TEXT("Cut90R"),
            TEXT("Pivot180L"),TEXT("Pivot180R"),TEXT("Rise"),TEXT("Absorb")})
        {
            auto* Take=LoadObject<UAnimSequence>(nullptr,*(Path+Key+TEXT(".")+Key));
            if (!Take)
            {
                Body->SetOverridePostProcessAnimBP(nullptr);
                return;
            }
            Instance->Takes.Add(Key,Take);
        }
    }
    Instance->Action=Seq;
    auto& Proxy=Instance->GetProxyOnGameThread<FStrideProxy>();
    Proxy.AuditPlayback=FParse::Param(FCommandLine::Get(),TEXT("ArmAudit")) ||
        (OffenseView::LayFilmProof() && Match.TeamSize==3 && OffenseView::DriveHost(Match.A[Player])==Seq->GetFName());
    Proxy.World=Body->GetComponentTransform();
    Proxy.Swat=FBlockPose::Sample(Match,Player,Proxy.World);
    Proxy.ResolveSwat=Match.PendingBlock.Player==Player || (Match.Swat.Player==Player && Match.Swat.Active(Match));
    const auto& Touch=Match.A[Player].Bowl.Touch;
    Proxy.PairCue=Pair ? *Pair : FPaintPair::FCue{};
    Proxy.TouchWeight=0;
    Proxy.TouchTake={};
    Proxy.CosmeticHands=false;
    FName ContactClip=Touch.Clip;
    float ContactAge=Touch.Age;
    if (Touch.Weight>0 && Match.IsPlayer(Touch.Other))
    {
        Proxy.TouchWeight=Touch.Weight;
        Proxy.HipCheck=Touch.Checking();
        Proxy.TouchLeft=Touch.Left;
        Proxy.TouchJolt=Touch.JoltLeft>0;
        Proxy.LateReach=Touch.Clip=="DC_LateReach_L" || Touch.Clip=="DC_LateReach_R";
        Proxy.TouchSpread=Match.BowlRules.JamSpreadM*100;
        Proxy.JoltLean=Match.BowlRules.JamLeanDeg;
        Proxy.TouchPoint=Proxy.World.InverseTransformPosition(Proxy.HipCheck ? Touch.HipTarget :
            FVector(Match.A[Touch.Other].P,Match.BowlRules.JamChestM)*100);
    }
    else if (Hands && Hands->Blend>0 && Match.IsPlayer(Hands->Other) && !Proxy.Swat.Weight)
    {
        Proxy.CosmeticHands=true;
        Proxy.HipCheck=!Hands->Both;
        Proxy.TouchLeft=Hands->Left;
        Proxy.TouchJolt=Proxy.LateReach=false;
        Proxy.TouchSpread=Match.BowlRules.JamSpreadM*100;
        Proxy.TouchWeight=FMath::SmoothStep(0.f,1.f,Hands->Blend);
        ContactClip=Hands->Clip();
        ContactAge=Hands->Both ? Hands->Age : FMath::Min(Hands->Age,Match.BowlRules.CheckPlantS);
        const V2 Other=Match.A[Hands->Other].P;
        const V2 Toward=(Other-Match.A[Player].P).GetSafeNormal();
        Proxy.TouchPoint=Proxy.World.InverseTransformPosition(
            FVector(Other-Toward*.20,Hands->Both ? Match.BowlRules.JamChestM : 1.14)*100);
    }
    if (Proxy.TouchWeight>0)
    {
        if (!Instance->Takes.Contains(ContactClip))
        {
            const FString Path=Folder/TEXT("TimingV2")/ContactClip.ToString();
            UAnimSequence* Take=FPackageName::DoesPackageExist(Path) ?
                LoadObject<UAnimSequence>(nullptr,*(Path+TEXT(".")+ContactClip.ToString())) : nullptr;
            Instance->Takes.Add(ContactClip,Take);
        }
        if (auto* Take=Instance->Takes.FindChecked(ContactClip).Get())
            Proxy.TouchTake={Take,FMath::Min(double(ContactAge),double(Take->GetPlayLength()))};
        if (Proxy.CosmeticHands && !Proxy.TouchTake.Sequence) Proxy.TouchWeight=0;
    }
    // Retain only the selected host while the single-node player swaps
    // to the air switch. Never load a sequence from the pose worker.
    if (Match.Ultimate && Match.Owner==Player && Match.Phase==EPlay::Dunk)
        if (const auto* K=PowerDunks::Timing(Match.LastDunk[Player]))
            if (Seq->GetFName()==FName(K->Clip))
                Instance->Takes.Add(Seq->GetFName(),Seq);
    Proxy.Scale=Folder.EndsWith(TEXT("Guard"))?.97f:1.05f;
    Proxy.Audit=FParse::Param(FCommandLine::Get(),TEXT("StrideAudit"));
    Proxy.Legacy=FParse::Param(FCommandLine::Get(),TEXT("OldStride"));
    Proxy.PreviousCuts=FParse::Param(FCommandLine::Get(),TEXT("PreviousCuts"));
    Proxy.GuardAudit=Match.IsLockedDown(Player) && FParse::Param(FCommandLine::Get(),TEXT("LockdownProof"));
    Proxy.ShuffleRate=Match.A[Player].GuardState.PlaybackRate;
    Proxy.GuardLead=FVector::ZeroVector;
    if (Blend && Proxy.ShuffleRate>0)
    {
        // Center the extra ground covered during half a cycle about the plant.
        const float Extra=FMath::Max(0.f,FMath::Abs(SignedSpeed)/GuardFootwork::MaxCmS/Proxy.ShuffleRate-1);
        const float StrideM=SignedSpeed<0 ? -GuardFootwork::StrideL : GuardFootwork::StrideR;
        const V2 Face=Match.A[Player].Face;
        Proxy.GuardLead=FVector(-Face.Y,Face.X,0)*(Extra*StrideM*100*.25f);
    }
    if (FTrioMotion::Enabled(Match) || !Trio.Clip.IsNone() || Proxy.TrioTake.Sequence)
    {
        const bool HadLegs=Proxy.TrioTake.Sequence && !Proxy.TrioUpper;
        Proxy.TrioTake={};
        Proxy.TrioPose={};
        if (!Proxy.Legacy && !Trio.Clip.IsNone())
        {
            auto& Take=Instance->Takes.FindOrAdd(Trio.Clip);
            if (!Take)
            {
                const FString Path=OffenseView::Sequence(Match,Folder,Trio.Clip);
                Take=LoadObject<UAnimSequence>(nullptr,*(Path+TEXT(".")+Trio.Clip.ToString()));
            }
            if (Take)
            {
                Proxy.TrioTake={Take.Get(),Trio.NormalizedTime*Take->GetPlayLength()};
                Proxy.TrioPose=Trio;
            }
        }
        Proxy.TrioUpper=Proxy.TrioTake.Sequence && FStrideProxy::TravelOverlay(Trio.Clip,
            float(Match.A[Player].Velocity.Size()),Proxy.TrioUpper);
        if (HadLegs && Proxy.TrioUpper)
        {
            // The same live runner accelerated through the route cutoff.
            // Keep LastGoal for the swing limiter instead of spawning both
            // ankles at the new track width on the first running frame.
            for (auto& Foot:Proxy.Feet) Foot.ResumeTravel();
        }
        else if (HadLegs!=bool(Proxy.TrioTake.Sequence && !Proxy.TrioUpper))
            Proxy.Feet[0]=Proxy.Feet[1]=FStepLock{};
        Proxy.TrioTime=Match.Live;
    }
    Proxy.Plan(Match,Player,Dt,{Seq,Time},Instance->Takes,CatchTarget);
    Proxy.SquareWeight=ShotGather20::Weight(Match,Player,Seq->GetFName());
    Proxy.SquareFrame=FMath::Min(9.f,Match.A[Player].Hold*30.f);
    Proxy.SquareGuard=Folder.EndsWith(TEXT("Guard"));
    // This post-process proxy samples assets itself. Preserve the single-node
    // blendspace's two adjacent weights and phase before applying stance IK.
    if (Blend && Idle && Idle!=Seq && Proxy.GuardPose)
    {
        Proxy.Fast={Idle,Single->GetCurrentTime()*Idle->GetPlayLength()};
        Proxy.SpeedBlend=1-Weight;
    }
}

void URimStride::PlaybackSources(USkeletalMeshComponent* Body,TArray<UAnimSequence*>& Out)
{
    Out.Reset();
    if (auto* Instance=Cast<URimStride>(Body->GetPostProcessInstance()))
        Out.Append(Instance->GetProxyOnGameThread<FStrideProxy>().Evaluated);
    else if (auto* Single=Body->GetSingleNodeInstance())
        if (auto* Seq=Cast<UAnimSequence>(Single->GetAnimationAsset())) Out.Add(Seq);
}

FString URimStride::ArmSources(USkeletalMeshComponent* Body)
{
    auto* Instance=Cast<URimStride>(Body->GetPostProcessInstance());
    if (!Instance) return TEXT("proxy=none");
    const auto& P=Instance->GetProxyOnGameThread<FStrideProxy>();
    return FString::Printf(TEXT("base=%s upper=%s weight=%.2f carry=%d transition=%.3f"),
        *GetNameSafe(P.Base.Sequence),*GetNameSafe(P.UpperPose.Sequence),P.UpperWeight,int(P.Pump),P.Transition);
}

bool URimStride::OpticalGrip(USkeletalMeshComponent* Body)
{
    auto* Instance=Cast<URimStride>(Body->GetPostProcessInstance());
    return Instance && Instance->GetProxyOnGameThread<FStrideProxy>().OpticalArms.Grip;
}

void URimStride::PostBall(USkeletalMeshComponent* Body,FVector& Ball)
{
    auto* Instance=Body ? Cast<URimStride>(Body->GetPostProcessInstance()) : nullptr;
    if (!Instance) return;
    const auto& Pick=Instance->GetProxyOnGameThread<FStrideProxy>().PostTake;
    // A spin keeps its live HandleRhythm bounce and crossover contacts.
    if (Pick.Weight<=0) return;
    if (Pick.Clip=="OB_Post_Baseline" || Pick.Clip=="OB_Post_Middle")
    {
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(),TEXT("StrideAudit")))
        {
            const double Gap=FMath::Min(FVector::Dist(Body->GetSocketLocation("ball_socket_l"),Ball*100),
                FVector::Dist(Body->GetSocketLocation("ball_socket_r"),Ball*100));
            UE_LOG(LogTemp,Display,TEXT("POST_BALL %s %.3f %.3f %.3f %.3f"),
                *Pick.Clip.ToString(),Pick.Frame,Pick.Weight,Ball.Z*100,Gap);
        }
#endif
        return;
    }
    const bool Left=Pick.Clip=="OB_Post_DropL" || (Pick.Clip=="OB_Post_Back" ? !Pick.Mirror : Pick.Mirror);
    const FVector Palm=Body->GetSocketLocation(Left ? "ball_socket_l" : "ball_socket_r");
    FVector Target=Palm;
    if (Pick.Bounce>=0)
    {
        CarryBounce::FBeat Beat;
        Beat.Phase=FMath::Frac(Pick.Bounce);
        Target=Beat.Center(Palm,Palm);
    }
    Ball=FMath::Lerp(Ball,Target*.01,Pick.Weight);
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(),TEXT("StrideAudit")))
        UE_LOG(LogTemp,Display,TEXT("POST_BALL %s %.3f %.3f %.3f %.3f"),
            *Pick.Clip.ToString(),Pick.Frame,Pick.Weight,Ball.Z*100,FVector::Distance(Palm,Ball*100));
#endif
}

float URimStride::LayGripWeight(USkeletalMeshComponent* Body)
{
    auto* Instance=Body ? Cast<URimStride>(Body->GetPostProcessInstance()) : nullptr;
    return Instance ? Instance->GetProxyOnGameThread<FStrideProxy>().LayGrip : 0.f;
}

void URimStride::AuditTrio(USkeletalMeshComponent* Body)
{
    auto* Instance=Cast<URimStride>(Body->GetPostProcessInstance());
    if (!Instance) return;
    const auto& Proxy=Instance->GetProxyOnGameThread<FStrideProxy>();
    if (!Proxy.TrioTake.Sequence) return;
    const auto& Pose=Proxy.TrioPose;
    double Worst=0;
    int Held=0;
    for (int Side=0;Side<2;++Side)
    {
        const auto& Lock=Proxy.Feet[Side];
        if (!Lock.Held) continue;
        ++Held;
        const FVector Actual=Body->GetSocketLocation(Side ? TEXT("foot_l") : TEXT("foot_r"));
        Worst=FMath::Max(Worst,FVector::Distance(Actual,Lock.Anchor));
    }
    UE_LOG(LogTemp,Display,TEXT("TRIO POSE live=%.4f slot=%d clip=%s u=%.5f blend=%.3f mask=%d held=%d driftCm=%.8f"),
           Proxy.TrioTime,Proxy.Player,*Pose.Clip.ToString(),Pose.NormalizedTime,Pose.Blend,
           int(Pose.PlantMask),Held,Worst);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

bool DribbleHeightHealthy(USkeletalMeshComponent* Body,double Standing)
{
    return CourtHeight::Healthy(Standing,Body->GetSocketLocation("pelvis").Z,
        Body->GetSocketLocation("calf_l").Z,Body->GetSocketLocation("calf_r").Z);
}

// Read the exact proxy evaluated by the two-bind mesh regression.
URimStride::FDribbleTrack URimStride::SelectedOnMesh(USkeletalMeshComponent* Body,int Side)
{
    auto* Instance=Cast<URimStride>(Body->GetPostProcessInstance());
    if (!Instance) return nullptr;
    const auto& State=Instance->GetProxyOnGameThread<FStrideProxy>();
    if (State.OpticalArms.Track==UpperMotion::CrossGather && State.OpticalArms.GatherBlend>=.999f) return UpperMotion::CrossGather;
    const auto& Mix=State.DribbleStyle.Arm[Side];
    return Mix.Age>=UpperMotion::FadeS && State.Pump ? Mix.Target : nullptr;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtPlaybackTest,"T3.Stride.CourtPlayback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCourtPlaybackTest::RunTest(const FString&)
{
    CourtPlayback::FPlayer Player;
    for (int K=0;K<6;++K)
    {
        const float Pace[]={0,.5f,2.8f,6.5f,2.f,1.5f};
        for (int N=0;N<13;++N)
        {
            Player.Tick(true,false,Pace[K],K==4?90.f:K==5?180.f:0.f,1.f/60);
            TestTrue(TEXT("Captured rate limits"),Player.Active.Rate>=.75f && Player.Active.Rate<=1.35f);
            TestTrue(TEXT("Finite stride"),!Player.Active.Read(3).ContainsNaN());
            if (K && !N) TestTrue(TEXT("New state enters through blend"),Player.Fade<.1f);
        }
        TestEqual(TEXT("Velocity selects cycle"),int(Player.Active.Clip),K);
        TestEqual(TEXT("Blend completes"),Player.Fade,1.f);
    }
    Player.Tick(false,false,0,0,0);
    TestFalse(TEXT("No locomotion on an action"),Player.Playing);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitHeightTest,"T3.Stride.GaitHeight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGaitHeightTest::RunTest(const FString&)
{
    for (double BindZ:{86.,100.,114.})
        for (bool Stance:{false,true})
            for (int F=0;F<64;++F)
            {
                const OpticalStride::FSample Cycle{F/64.f,float(F%2)};
                const double Desired=CourtHeight::Travel(BindZ,Cycle.Get(OpticalStride::Sway).Z,1.05);
                const FVector Shift=CourtHeight::Limit(FVector(40,20,-60),Desired,BindZ,Stance);
                TestTrue(TEXT("Even a distant anchor cannot collapse the pelvis"),
                    CourtHeight::Healthy(BindZ,Desired+Shift.Z,BindZ*.4,BindZ*.4));
                TestTrue(TEXT("Bound lateral recovery"),Shift.Size2D()<=7.001);
            }
    TestFalse(TEXT("Kneeling fails"),CourtHeight::Healthy(100,90,8,45));
    TestFalse(TEXT("Collapsed hips fail"),CourtHeight::Healthy(100,81,45,45));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardAnchorTest,"T3.Defense.PlantedFoot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGuardAnchorTest::RunTest(const FString&)
{
    for (const double Sign : {-1.,1.})
    {
        FStepLock Foot;
        const FVector Origin(20,0,10), Lead(0,Sign*9,0);
        for (int K=0;K<=7;++K)
        {
            const FVector Moving=Origin+FVector(0,K*Sign*5,0);
            const FVector Goal=Foot.PlantGoal(Moving,FQuat::Identity,true,Lead);
            Foot.Valid=true;
            TestEqual(TEXT("Zero world drift through planted support"),FVector::Distance(Goal,Origin+Lead),0.);
        }
        const FVector Landing(20,Sign*40,10);
        TestTrue(TEXT("Release swing"),Foot.PlantGoal(Landing,FQuat::Identity,false,Lead)==Landing);
        TestTrue(TEXT("Reacquire at new landing"),Foot.PlantGoal(Landing,FQuat::Identity,true,-Lead)==Landing-Lead);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWalkTraceTest,"T3.Stride.WalkTrace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWalkTraceTest::RunTest(const FString&)
{
    const auto& Bands=TravelBands::Get();
    TestEqual(TEXT("Walk holds to the lower boundary"),Bands.Walk(Bands.WalkEnd),1.f);
    TestEqual(TEXT("Walk fades out at jog"),Bands.Walk(Bands.JogStart),0.f);
    TestEqual(TEXT("Full run before sprint"),Bands.Run(Bands.RunStart),1.f);
    TestTrue(TEXT("Walk bounce below jog"),CarryBounce::TravelRate(1.2f)<CarryBounce::TravelRate(3.f));
    for (float Pace:{.8f,1.2f,1.8f})
    {
        CarryBounce::FBeat Beat;
        bool Left=false;
        float Phase=.17f;
        const float Offset=OffBall::NearestPlant(Phase,Beat.Phase);
        const float Cycle=Pace*100/CarryBounce::TravelRate(Pace);
        for (int Frame=0;Frame<240;++Frame)
        {
            Beat.Advance(1.f/60,Pace,false,Left);
            const float Next=OffBall::Advance(Phase,Pace/60,Cycle,1.f/60);
            Phase=OffBall::Synchronize(Phase,Next,FMath::Frac(Beat.Phase+Offset),1.f/60);
            if (Frame>=60 && Beat.Phase<.02f)
                TestTrue(TEXT("Bounce lands at loaded foot"),FMath::Abs(FMath::FindDeltaAngleDegrees(
                    Phase*360,Offset*360))<10);
        }
    }
    // WalkProof 119 at 1.187 m/s. The left heel landed at .898;
    // waiting until .568 after wrap used to trigger a second stance step.
    FStepLock WalkFoot;
    WalkFoot.Valid=WalkFoot.Held=true;
    WalkFoot.Early=1.f-.898f;
    const float End=WalkFoot.Duty(WalkTrace::Duty);
    TestTrue(TEXT("Toe-off before the spurious .565 replant"),End<.565f);
    TestTrue(TEXT("Traced double support includes pre-wrap contact"),End+WalkFoot.Early>.5f);
    WalkFoot.LastGoal=FVector(-635.747,-10.83,10.5);
    WalkFoot.LiftOff(true,true);
    TestFalse(TEXT("Walk toe-off stays on the travel phase"),WalkFoot.Swing>0);
    const FVector Rest(-577.66,-10.83,10.5);
    WalkFoot.SettleAtRest(Rest);
    TestTrue(TEXT("Low trailing foot settles from its last location"),
        WalkFoot.Swing>0 && WalkFoot.Release.Equals(WalkFoot.LastGoal));
    WalkFoot.Swing=.04f;
    WalkFoot.SettleAtRest(Rest);
    TestEqual(TEXT("Settle timer cannot restart every frame"),WalkFoot.Swing,.04f);
    TestTrue(TEXT("Walk includes double support"),WalkTrace::Duty>.5f && WalkTrace::Duty<.7f);
    for (float Mix:{0.f,.5f,1.f})
    {
        const OpticalStride::FSample Heel{0,Mix}, Swing{.6875f,Mix}, Wrap{.99999f,Mix};
        TestTrue(TEXT("Continuous optical cycle"),Heel.Get(OpticalStride::Ankle).Equals(Wrap.Get(OpticalStride::Ankle),.02));
        TestTrue(TEXT("Measured swing clears court"),Swing.Get(OpticalStride::Ankle).Z>10.);
        TestTrue(TEXT("Heel rolls off support"),Swing.Get(OpticalStride::Toe).Z<Heel.Get(OpticalStride::Toe).Z);
        TestTrue(TEXT("Opposed shoulder swing"),Heel.Get(OpticalStride::Forearm).Y!=Heel.Get(OpticalStride::Forearm,1).Y);
    }
    for (float Size:{.97f,1.05f})
        for (float Style:{-2.f,2.f})
            for (float Speed=.4f; Speed<=2.3f; Speed+=.05f)
            {
                const auto Run=OffBall::Gait(Speed,false,false,0,Size,Style);
                const float Weight=TravelBands::Get().Walk(Speed);
                const float Cycle=FMath::Lerp(Run.Cycle,WalkTrace::Distance(Speed,Size,Style),Weight);
                const float Duty=FMath::Lerp(Run.Contact,WalkTrace::Duty,Weight);
                TestTrue(TEXT("No rushed steps"),Speed*200/Cycle<3.f);
                TestTrue(TEXT("Within replant radius"),Cycle*Duty*.5f<40*Size);
            }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrideSprintTest,"T3.Stride.SprintContinuity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStrideSprintTest::RunTest(const FString&)
{
    for (FName Clip : {FName("Trio_RelocateJog"),FName("Trio_RotateSlide"),FName("Trio_Closeout"),
                       FName("Trio_Backdoor"),FName("Trio_VCut"),FName("Trio_HelpStunt")})
    {
        TestTrue(TEXT("Travel owns fast route plants"),FStrideProxy::TravelOverlay(Clip,5.2f,false));
        TestTrue(TEXT("Travel keeps legs on deceleration"),FStrideProxy::TravelOverlay(Clip,2.8f,true));
        TestFalse(TEXT("Slow route retains its own plants"),FStrideProxy::TravelOverlay(Clip,1.f,true));
    }
    TestFalse(TEXT("Paired screen stays full body"),FStrideProxy::TravelOverlay("Trio_ScreenSet",5.f,true));
    // Seed 119, defender switching from lateral to forward at 4.397 m/s.
    FStepLock Runner;
    Runner.Valid=true;
    Runner.LastGoal=FVector(58.102,175.288,18.359);
    const FVector Across(13.066,160.183,25.253);
    const FVector One=Runner.SwingTarget(Across,4.397f,1.f/60);
    TestTrue(TEXT("No one-frame crossover snap"),FVector::Distance(One,Runner.LastGoal)<20.);
    TestEqual(TEXT("Preserve flight height"),One.Z,Across.Z);
    Runner.LastGoal=Runner.SwingTarget(Across,4.397f,1.f/120);
    TestTrue(TEXT("Same travel at 120 Hz"),Runner.SwingTarget(Across,4.397f,1.f/120).Equals(One,.001));
    Runner.Held=true;
    TestTrue(TEXT("No filtering through a plant"),Runner.SwingTarget(Across,4.397f,1.f/60).Equals(Across));
    // Seed 119, slot 3, accelerating out of RelocateJog at 3.241 m/s.
    Runner.LastGoal=Runner.Anchor=FVector(-426.424,572.084,11.009);
    Runner.Early=.08f;
    Runner.ResumeTravel();
    TestTrue(TEXT("Route handoff retains support until toe-off"),
        Runner.Valid && Runner.Held && Runner.Early==0 && Runner.Release.Equals(Runner.Anchor));
    Runner.LiftOff(true,false);
    const FVector NextTrack=Runner.SwingTarget(FVector(-409.104,503.911,18.906),3.241f,1.f/60);
    TestTrue(TEXT("Route exit spans multiple frames"),FVector::Distance(NextTrack,Runner.Anchor)<20.);
    FTravelMix Mix;
    Mix.Update(4.3f,0.f,4.5f,true);
    for (int N=0;N<120;++N)
    {
        Mix.Update(N%2 ? 4.65f : 4.35f,1.f/60,4.5f,false);
        TestFalse(TEXT("Pressure oscillation keeps the same clip pair"),Mix.Fast);
    }
    Mix.Update(6.f,.1f,4.5f,false);
    TestTrue(TEXT("Sustained turbo reaches the fast pair"),Mix.Fast);

    // b0001, paired runner at 4.565 m/s. Contact at .950, 40 cm
    // behind at .193. A second plant used to interrupt flight at .355.
    for (float Mps : {4.565f,5.478f,5.934f,7.f,8.f})
    {
        const auto Gait=OffBall::Gait(Mps,false,false,0.f,.97f);
        FStepLock Foot;
        Foot.Valid=Foot.Held=true;
        Foot.Early=.05f;
        Foot.LastGoal=FVector(606.809,-191.33,9.7);
        TestTrue(TEXT("Early touchdown counts toward support"),Foot.Duty(Gait.Contact)<Gait.Contact);
        Foot.LiftOff(true,true);
        TestTrue(TEXT("Release from the actual anchor"),Foot.Release.Equals(Foot.LastGoal));
        TestFalse(TEXT("No timed replant on a moving leg"),Foot.Swing>0 || Foot.Held);
        float Phase=.193f;
        for (int N=0;N<8;++N)
        {
            Phase=OffBall::Advance(Phase,Mps/60.f,Gait.Cycle,1.f/60);
            const float U=(Phase-Foot.Duty(Gait.Contact))/(1-Foot.Duty(Gait.Contact));
            FVector Goal(0,0,10+20*FMath::Sin(PI*U));
            TestFalse(TEXT("No second touchdown during ascent"),Foot.TouchDown(Goal,10,U,FQuat::Identity));
        }
    }
    FStepLock Still;
    Still.LiftOff(false,true);
    TestTrue(TEXT("Ready stance can still reposition"),Still.Swing>0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrideSlideTest,"T3.Stride.PlantSlide",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStrideSlideTest::RunTest(const FString&)
{
    FStepLock Lead;
    Lead.Valid=true;
    Lead.Release=FVector(544,11,10);
    FVector Rising(547,12,14),Descending(677,10,14);
    TestFalse(TEXT("Drive toe-off does not replant"),Lead.DriveContact(Rising,10,8,.04f,FQuat::Identity));
    TestTrue(TEXT("Loaded toe stays on release point"),Rising.Equals(FVector(544,11,14)));
    TestTrue(TEXT("Acquire on forefoot"),Lead.DriveContact(Descending,10,8,.96f,FQuat::Identity));
    TestTrue(TEXT("Keep anchor through ankle load"),
        Lead.PlantGoal(FVector(685,10,10),FQuat::Identity,true,FVector::ZeroVector).Equals(FVector(677,10,10)));
    // At the previous 2070 contact one foot spanned 2.21 m. Each
    // approach must now change support before exceeding leg reach.
    for (float Rate : {3.02f,3.40f,4.86f})
    {
        FStrideProxy Drive;
        Drive.Scale=1;
        Drive.Phase=.08f;
        int Changes=0;
        float HeldCm[2]{};
        for (int Tick=0; Tick<60; ++Tick)
        {
            Drive.AdvanceDriveSteps(Rate/60,1.f/60,Rate,0);
            for (int Side=0; Side<2; ++Side)
            {
                if (FMath::Frac(Drive.Phase+Side*.5f)<Drive.Contact)
                {
                    if (!HeldCm[Side]) ++Changes;
                    HeldCm[Side]+=Rate*100/60;
                    TestTrue(TEXT("Long gather releases inside leg reach"),HeldCm[Side]<70);
                }
                else HeldCm[Side]=0;
            }
        }
        TestTrue(TEXT("Drive alternates supports through run-in"),Changes>=3 && Changes<=5);
    }
    // Seed 154/174, final Dribble_Run swing before D10, measured in cm.
    FStepLock Incoming;
    FVector GoalAtContact(811.270,-9.75,11.4);
    TestFalse(TEXT("Rising foot remains free"),Incoming.TouchDown(GoalAtContact,10.5,.04f,FQuat::Identity));
    TestTrue(TEXT("Acquire descending ankle"),Incoming.TouchDown(GoalAtContact,10.5,.98f,FQuat::Identity));
    Incoming.Valid=true;
    const FVector Next=Incoming.PlantGoal(FVector(814.849,-9.75,10.5),FQuat::Identity,true,FVector::ZeroVector);
    TestTrue(TEXT("No 3.579 cm phase wrap slide"),Next.Equals(FVector(811.270,-9.75,10.5)));
    for (float Speed:{1.5f,4.f,7.f,9.f})
    {
        const auto Step=OffBall::Gait(Speed,false,false,0);
        FStepLock Foot;
        FVector First{};
        float Phase=0;
        int Samples=0;
        for (int Frame=0;Frame<120;++Frame)
        {
            const FTransform Body(FRotator(0,Frame*1.5,0),FVector(Frame*Speed*100/60,0,0));
            const bool Plant=Phase<Step.Contact;
            const bool New=Plant && !Foot.Held;
            const FVector Goal=Foot.PlantGoal(Body.TransformPosition(FVector(0,11,10)),
                Body.GetRotation(),Plant,FVector(20,0,0));
            Foot.Valid=true;
            if (New) First=Goal;
            else if (Plant)
            {
                ++Samples;
                const FVector World=Body.TransformPosition(Body.InverseTransformPosition(Goal));
                TestTrue(TEXT("world slide below two cm"),FVector::Distance(World,First)<2);
            }
            Phase=OffBall::Advance(Phase,Speed/60,Step.Cycle,1.f/60);
        }
        TestTrue(TEXT("sampled sustained plants"),Samples>0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrideRecoveryTest,"T3.Stability.StrideRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStrideRecoveryTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    M.A[0].Velocity={};
    FStrideProxy Proxy;
    auto* Idle=NewObject<UAnimSequence>(NewObject<USkeletalMeshComponent>(),TEXT("Idle_Ready"));
    auto PreviousHandler=SetEnsureHandler([](const FEnsureHandlerArgs& Args) {
        return FCString::Strstr(Args.Message,TEXT("Missing stride take"))!=nullptr;
    });
    ON_SCOPE_EXIT { SetEnsureHandler(MoveTemp(PreviousHandler)); };
    const TMap<FName,TObjectPtr<UAnimSequence>> Empty;
    Proxy.Plan(M,0,1.f/60,{Idle,.25},Empty);
    TestTrue(TEXT("Preserve original pose and clock"),Proxy.Base.Sequence==Idle && Proxy.Base.Time==.25);
    Proxy.Event="Brake";
    Proxy.Plan(M,0,1.f/60,{Idle,.25},Empty);
    TestTrue(TEXT("Drop missing brake"),Proxy.Event.IsNone() && !Proxy.Gesture.Sequence && !Proxy.GestureBlend);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrideDonorTest,"T3.Stride.DonorCuts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStrideDonorTest::RunTest(const FString&)
{
    for (const FString& Bind:{FString(TEXT("Guard")),FString(TEXT("Forward"))})
    {
        FMatch M;
        M.Start(-1,119);
        M.Gain(0);
        M.Phase=EPlay::Carry;
        auto& P=M.A[0];
        P.P={0,0};
        for (int J:M.Opponents(0)) M.A[J].P={1,0};
        TMap<FName,TObjectPtr<UAnimSequence>> Library;
        auto Check=[&](int Id,FName Action,FName Donor,int First,int End,bool Mirror)
        {
            const FString Asset=TEXT("/Game/Hoops/")+Bind+TEXT("/TimingV2/")+Donor.ToString();
            auto* Seq=LoadObject<UAnimSequence>(nullptr,*(Asset+TEXT(".")+Donor.ToString()));
            if (!TestNotNull(*Asset,Seq)) return;
            Library.Add(Donor,Seq);
            auto* Input=NewObject<UAnimSequence>(NewObject<USkeletalMeshComponent>(),Action);
            FStrideProxy Proxy;
            Proxy.PriorAction=Id==2 ? FName("TT_Jab_L") : Id==5 ? FName("A21_ChaseContest") : Action;
            Proxy.Tracking=Id==5;
            M.Owner=Id==5 || Id==10 ? M.NearestOpponent(0) : 0;
            P.Post.Active=Id==9;
            P.Whiff=Id==10 ? .3f : 0.f;
            P.Left=Id==1 || Id==3 || Id==6 || Id==8 || Id==9;
            P.Lay=Id==1 || Id==6 || Id==8 ? (Id==1?.19f:Id==6?.53f:.84f)*M.MoveTiming(Action).LayTime : 0.f;
            for (int Frame=0;Frame<=5;++Frame)
                Proxy.PlanCut(M,0,{Input,0},Library,false,1.f/60,0,Frame?0:4);
            TestEqual(*Asset,Proxy.CutId,Id);
            TestTrue(*Asset,Proxy.Borrowed.Sequence==Seq && Proxy.CutWeight>0 &&
                Proxy.Borrowed.Time*30>=First && Proxy.Borrowed.Time*30<=End && Seq->GetPlayLength()*30+.01>=End);
            TestEqual(*Asset,Proxy.CutMirror,Mirror);
            Proxy.PlanCut(M,0,{Input,0},Library,true,1.f/60,0,0);
            TestFalse(TEXT("Reset drops donor"),Proxy.Borrowed.Sequence!=nullptr);
        };
        Check(1,"OB_Euro_Step","Dunk_I",3,13,true);
        Check(2,"TT_Reset","TT_JabRecover_L",0,11,false);
        Check(3,"OB_Catch_Move","BallProtect_R",6,17,true);
        Check(4,"Dribble_Run","OB_Hesitation_Drop_R",11,19,false);
        Check(5,"Run","A21_ChaseContest",10,17,false);
        Check(6,"OB_Euro_Step","Dunk_H",25,33,true);
        Check(7,"TT_Jab_R","OB_InAndOut_R",0,6,false);
        Check(8,"OB_Euro_Step","UL_Tala_AirSwitch",0,9,true);
        Check(9,"Dribble_Idle","UL_Dani_UpAndUnder",29,41,true);
        Check(10,"A21_SwipeMiss_L","Trio_LaidOutC",0,8,true);
    }
    return true;
}
#endif
