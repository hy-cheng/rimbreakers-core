#include "Hoops.h"
#include "StealPulse.h"
#include "TakeoffRipple.h"
#include "DunkFlight.h"
#include "RimPlane.h"
#include "OffBallStride.h"
#include "Scouting.h"
#include "Animation/BlendSpace.h"
#include "GuardFootwork.inl"
#include "Animation/AnimSingleNodeInstance.h"
#include "LightsOut.h"
#include "PowerDunks.h"
#include "OffenseView.h"
#include "JumpPassView.h"
#include "PivotTakes.h"
#include "PosterPair.h"
#include "RimStride.h"
#include "ShotGather20.h"
#include "AbilityGrip.h"
#include "CourtEcho.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "CourtMarker.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "CourtCameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

namespace
{
// The blendspace axis is signed lateral speed in cm/s. Its single-node clock is normalized.
bool PlayGuardShuffle(USkeletalMeshComponent* Body,const FString& Folder,const FHooper& P,
                      FName& PlayingClip,float& Age,float Dt,float Cycle)
{
    static const FString Name=[] {
        FString Value;
        GConfig->GetString(TEXT("Lockdown"),TEXT("ShuffleBlend"),Value,GGameIni);
        return Value;
    }();
    auto* Single=Body->GetSingleNodeInstance();
    if (!Single || Name.IsEmpty() || Cycle<=0) return false;
    const FName Key(*Name);
    if (PlayingClip!=Key)
    {
        const FString Path=(Folder/TEXT("TimingV2")/Name)+TEXT(".")+Name;
        auto* Blend=LoadObject<UBlendSpace>(nullptr,*Path,nullptr,LOAD_NoWarn | LOAD_Quiet);
        if (!Blend) return false;
        Single->SetAnimationAsset(Blend,true,0);
        PlayingClip=Key;
        Age=0;
    }
    Age+=Dt;
    const auto& G=P.GuardState;
    Single->SetBlendSpacePosition(FVector(G.LateralMps*100,0,0));
    Single->SetPosition(FMath::IsNearlyZero(G.LateralMps) ? FMath::Frac(Age/Cycle) : G.ShufflePhase,false);
    return true;
}

bool HasDunkLanding(FName Clip)
{
    for (const auto& Take : PowerDunks::Takes)
        if (Clip == Take.Clip) return true;
    return Clip == "Ult_Landslide" ||
           Clip == "Ult_Circuit_Breaker" || Clip == "Partner_Reverse" || Clip == "Partner_Clutch";
}
}

bool OffBall::InboundReady(const FMatch& M,int I,const FCommands* Human)
{
    if (M.Phase!=EPlay::Inbound || !M.IsTeammate(M.Owner,I) || !M.CanReceive(I) || !M.A[I].Free())
        return false;
    if (Human)
    {
        const auto& C=*Human;
        if (!C.Move.IsNearlyZero() || !C.Flick.IsNearlyZero() || C.Spin || C.Turbo || C.Stance ||
            C.Pass || C.Shoot || C.Release || C.Jump || C.Reach || C.Palm || C.Pick || C.Post ||
            C.Special || C.SpecialUp || C.Ultimate || C.SigHeld || C.Lob || C.PlainLob || C.ScreenCalled)
            return false;
    }
    // The automatic inbound has no shot utility requirement. Use the same
    // swept lane and interception veto as an ordinary unpowered exchange.
    return HoopsAI::FPlanRead(M,M.Owner).DeliveryTo(I).ExchangeLane;
}

void ACourtHUD::Animate(int I, float Dt)
{
    auto &P = M.A[I];
    auto *Body = Players[I].Get();
    const float LandingSpan=P.LandingSpan>0 ? P.LandingSpan : M.T.LandingBlend;
    bool Own = M.Owner == I, Carry = Own && M.Phase == EPlay::Carry, Dunk = Own && M.Phase == EPlay::Dunk;
    bool Moving = P.Velocity.Size() > .2;
    FName Clip = Carry ? (Moving ? "Dribble_Run" : "Dribble_Idle")
                       : (Moving ? (P.Velocity.Size() > 7 ? "Sprint_Turbo" : "Run") : "Idle_Ready");
    bool Loop = false;
    float Position = -1;
    float VisualLaunch=-1.f;
    if (P.Landing > 0)
    {
        Clip = (HasDunkLanding(Playing[I]) || Playing[I]=="Alley_Oop_Finish") ? Playing[I] : FName(P.LongLanding ? "Dunk_Long" : "Dunk_Tomahawk");
        Position = FMath::Lerp(26.f, 36.f, 1 - P.Landing / LandingSpan) / 30;
    }
    else if (P.Stun)
    {
        Clip = "Charge_Stumble";
        const float Span=P.Bowl.StumbleSpan>0 ? P.Bowl.StumbleSpan : P.Pose=="Charge_Stumble" ? M.AlleyRules.StumbleS : M.T.Stumble;
        Position = FMath::Max(0.f,1-P.Stun/FMath::Max(UE_SMALL_NUMBER,Span))*1.1f;
    }
    else if (P.Whiff)
    {
        Clip = "Steal_Whiff";
        Position = (1 - P.Whiff / M.T.Miss) * 1.3f;
    }
    else if (P.Reach || P.Rush)
    {
        Clip = P.Delay ? "Skill_Activate" : "Steal_Lunge";
        Position = P.Delay ? M.T.RushWarn - P.Delay
                           : .30f * (1 - (P.Rush ? P.Step / M.Data[I].SignatureValue : P.Reach / M.T.Poke));
    }
    else if (Own && M.Phase == EPlay::Tell)
    {
        Clip = "Ultimate_Offense";
        Position = .36f * M.Elapsed / M.Duration;
    }
    else if (Own && M.Ultimate)
    {
        Clip = "Ultimate_Offense";
        Position = .36f + .61f * M.Elapsed / M.Duration;
    }
    else if (Dunk)
    {
        Clip = M.OopFinish ? "Alley_Oop_Finish" : (M.Sky || P.SigMove==SigMoves::EMove::Dunk) ? "Dunk_Long" : "Dunk_Tomahawk";
        if (ActivePower >= 0) Clip = PowerDunks::Takes[ActivePower].Clip;
        Position = M.Elapsed / M.Duration * 26.f / 30;
    }
    else if (P.Air)
    {
        Clip = "Block";
        Position = P.Air / M.AirTime(P) * 1.2f;
    }
    else if (P.Lay)
        Clip = P.Finish == EFinish::Putback ? "Putback" : P.Left ? "Layup_L" : "Layup_R";
    else if (P.CrossAge)
    {
        const auto &Move = M.Data[I].ReplacesMove;
        Clip = !M.MoveTiming(P.MoveClip).SpinExitM.IsNearlyZero() ? "Spin" : Move == "Crossover:StepBack" ? "StepBack"
             : P.Repeat ? (P.Left ? "Crossover_Wide_L" : "Crossover_Wide_R")
                        : (P.Left ? "Crossover_L" : "Crossover_R");
        Position = P.CrossAge;
    }
    else if (P.Post.Active)
    {
        Clip=P.Post.Hook ? "Hook_Left" : P.Post.Drop ? "Power_Drop_Step" : "Dribble_Idle";
        if (P.Post.Hook || P.Post.Drop) Position=P.Post.Age;
    }
    else if (P.Seal > 0 || P.Sealed)
    {
        Clip = "BoxOut_Seal";
        const float Entry = M.Data[I].ReplacesMove == "Seal:Anchor" ? .08f : M.T.SealTime;
        Position = P.Seal < Entry ? P.Seal / Entry * 4 / 30 : 4.f / 30 + FMath::Fmod(P.Seal - Entry, 20.f / 30);
    }
    else if (P.Mark >= 0 && M.A[P.Mark].Sealed && V2::Distance(P.P, M.A[P.Mark].P) < 1.8)
    {
        Clip = "BoxOut_Contest";
        Loop = true;
    }
    else if (P.Route == ERoute::Set)
    {
        Clip = "BodyBlock_Brace";
        Position = .4f;
    }
    else if (P.PassHandS>0)
    {
        Clip="Swipe";
        Position=.1f+(FPassRelease::TipPoseS-P.PassHandS);
    }
    else if (P.Palm || P.Call)
        Clip = P.Palm ? "HandUp_Contest" : "CallForBall";
    else if (P.Swipe)
    {
        Clip = "Swipe";
        Position = P.Swipe;
    }
    else if (P.ShotCue()==EShotCue::Jumper || P.StepButtonS)
    {
        Clip = P.Finish == EFinish::Fade && !P.Margin && !P.Comet ? "Fadeaway" : "Jumper";
        Position = .63f * FMath::Min(1.f, P.Hold / M.ShotTarget(I));
    }
    else if (P.Slide || P.Cross || P.Step)
        Clip = P.Slide ? "Defensive_Slide_L" : "Skill_Activate";
    else if (P.PoseTime > 0)
    {
        Clip = P.Pose;
        if (Clip == "Jumper")
            Position = P.Lock && Carry ? P.Lock * 1.4f : .63f + M.T.Jump - P.PoseTime;
        if (Clip == "Ultimate_Defense")
            Position = 1.03f + FMath::Max(0.f, M.T.Notice - P.PoseTime - M.T.Freeze);
    }
    else if (P.Route == ERoute::Backdoor && P.RouteTime > .8f)
        Clip = "Cut_Plant";
    else if (M.TeamOf(I) != M.Team && (P.Stance || P.Route == ERoute::Deny))
    {
        Clip = P.Route == ERoute::Deny ? "Deny_Stance" : !Moving ? "Defensive_Stance_Idle"
             : (P.Velocity | V2(-P.Face.Y, P.Face.X)) < 0 ? "Defensive_Slide_L" : "Defensive_Slide_R";
        Loop = true;
    }
    else
        Loop = true;
    // Match the role takes to each move's silhouette, keeping travel in the simulation.
    const FName Id = M.Data[I].Id;
    bool Super=M.Ultimate || M.Phase==EPlay::Tell;
    if(M.StopLeft && (I==M.Stopper || I==M.RelayReceiver || (I==M.Stopped && P.Down)))
    {
        auto& D=M.Data[M.Stopper];
        Position=D.CinemaBeatWallS-M.StopLeft;
        if(I==M.Stopper) Clip=D.UltimateClip;
        else if(I==M.Stopped)
        {
            Clip=D.UltimatePrimary=="CageStrip"?"React_Seated":"Knockdown_Fall_Back";
            Position=FMath::Max(0.f,Position-D.CinemaHitWallS)*1.25f;
        }
        else if(D.UltimatePrimary=="CageStrip") Clip="Partner_High_Trap";
        else if(D.UltimatePrimary=="LaneCutOutlet") Clip="Partner_Outlet";
    }
    else if(P.Down>0)
    {
        float AgeDown=P.Fallen-P.Down;
        bool Long=P.Fallen>1;
        if(Long && AgeDown<.75f)
        { Clip=AgeDown<.6f?"Knockdown_Fall_Back":"Knockdown_Hold_Back"; Position=AgeDown<.6f?AgeDown:AgeDown-.6f; }
        else if(P.Down>.6f && !Long)
        { Clip=I%2?"React_Ankle_L":"React_Ankle_R"; Position=AgeDown; }
        else
        { Clip=P.Pose=="React_Seated"?"Recover_Seated":"Knockdown_GetUp"; Position=1.2f-P.Down*(Long?1:2); }
    }
    else if(Super && M.Caller>=0 && (I==M.Caller || I==M.RelayReceiver))
    {
        const auto& D=M.Data[M.Caller];
        FName Action;
        if(I==M.Caller)
        {
            Action=D.UltimateClip;
            if(D.UltimatePrimary=="ApexThree" && V2::Distance(M.Origin,M.Goal)<6) Action="Ult_Orbital_Three_Drift";
        }
        else if(D.UltimatePrimary=="PartnerMonsterDunk") Action="Partner_Cinematic_Lob";
        else if(D.UltimatePrimary=="BlindGlassLob") Action="Partner_Reverse";
        else if(D.UltimatePrimary=="SplitLaser") Action="Partner_Clutch";
        if(!Action.IsNone()){Clip=Action; Position=M.Elapsed+(M.Ultimate?.75f:0.f);}
    }
    else if(Clip=="Ultimate_Defense")
    { Clip=M.Data[I].UltimateClip; Position=M.T.Notice-P.PoseTime; }
    else if(P.Pose=="Skill_Activate" && (P.PoseTime>0 || P.Step || P.Wind || P.Arm || P.Rush || P.Comet || P.FloatShot))
    { Clip=M.Data[I].SignatureClip; Position=-1; Loop=false; }
    if (!Super && !M.StopLeft && !P.Down && !P.Landing && !Dunk)
        Clip=OffenseView::Pick(M,I,Clip,Playing[I]);
    // Keep the skill through release. Shoot clears the input flags and
    // assigns a generic jumper/layup pose before the first flight sample.
    const bool SkillGather=Carry && AbilityGrip::Signature(P);
    const bool SkillFollow=Own && M.Phase==EPlay::Shot && !M.Ultimate && !M.ReleasedSkill.IsNone() && P.PoseTime>0;
    if (SkillGather || SkillFollow)
    {
        Clip=SkillGather ? M.Data[I].SignatureClip : M.ReleasedSkill;
        Loop=false;
    }
    const bool FinishingFeed=Carry && P.Lay && P.LobLay;
    const bool ReceivingLay=M.Phase==EPlay::Pass && M.LayLob && M.PassReceiver==I && M.LayFeed.RimFeed();
    const float FeedU=ReceivingLay ? FMath::Clamp(M.Elapsed/M.Duration,0.f,1.f) : 0.f;
    if (ReceivingLay && FeedU>.15f)
    {
        Clip=P.P.Y>M.LayFeed.Hoop.Y ? "Layup_R" : "Layup_L";
        Loop=false;
    }
    const bool LayVisual=OffenseView::Lay(Clip) && Clip==P.MoveClip && !P.LayTake.IsNone() &&
        (P.Lay || (P.PoseTime>0 && (P.Pose=="Layup_L" || P.Pose=="Layup_R")));
    const FName LayHost=LayVisual ? OffenseView::DriveHost(P) : NAME_None;
    if (LayVisual) Clip=LayHost;
    const auto& Rhythm=M.HandleBeat;
    const bool HandlePose=Carry && Rhythm.Valid() && !Super && !P.Down && !P.Landing &&
        (Clip==Rhythm.Clip || ((Rhythm.DoubleCross() || Rhythm.Studied()) && Clip==P.MoveClip) || Clip=="Dribble_Run" || Clip=="Dribble_Idle");
    if (HandlePose)
    {
        // Keep pumping on the surrounding beats, including the remainder
        // of an unchanged break window after the authored exit.
        Clip=Rhythm.Playing() ? Rhythm.Clip : FName(Moving?"Dribble_Run":"Dribble_Idle");
        Position=-1;
    }
    const bool React=!P.Bite.Clip.IsNone() && !P.Air && !P.Down && (!Super || (M.Ultimate && M.Data[M.Caller].UltimatePrimary=="ShammgodDunk"));
    if (React)
    {
        Clip=P.Bite.Clip;
        Position=P.Bite.Age;
        Loop=false;
    }
    // Cache optional takes (including misses). Keep the normal locomotion until imported.
    const FName GuardTake=M.DefenseClip(I);
    bool GuardTrack=false;
    FName GuardKey;
    if (!Super && !React && !GuardTake.IsNone())
    {
        GuardKey=FName(*(ClipFolder[I]/TEXT("TimingV2")/GuardTake.ToString()));
        if (!Clips.Contains(GuardKey))
        {
            const FString Path=GuardKey.ToString()+TEXT(".")+GuardTake.ToString();
            Clips.Add(GuardKey,LoadObject<UAnimSequence>(nullptr,*Path,nullptr,LOAD_NoWarn | LOAD_Quiet));
        }
        if (Clips[GuardKey].Get())
        {
            Clip=GuardTake;
            GuardTrack=true;
            const auto& Rules=M.DefenseRules;
            if (Carry) Position=P.GuardState.Reaction.Age;
            Loop=Clip==Rules.Def_Shuffle_L || Clip==Rules.Def_Shuffle_R || Clip==Rules.Def_Stance_Idle;
        }
    }
    // Keep the pre-transfer poses as fallbacks for rigs without TT takes.
    const auto& Threat=M.ThreatState;
    const bool ShowThreat=Carry && Threat.Holding() && P.Free() && !Super && !React;
    if (ShowThreat)
    {
        Clip=Threat.Move==TripleThreat::EMove::Pump ? "OB_Pump_Fake" :
             Threat.Move==TripleThreat::EMove::Jab ? (Threat.Side>0 ? "OB_Quick_R" : "OB_Quick_L") : "OB_Catch_Set";
        Loop=false;
    }
    // A Signature dribble reuses an Ultimate take (UL_*) but plays as a handle move.
    const bool SigTake=(HandlePose && Clip==Rhythm.Clip && HandleRhythm::Takes[Rhythm.Row].Single) ||
        (P.CrossAge && P.SigMove==SigMoves::EMove::Handle && Clip==SigMoves::ClipFor(P.SigId,NAME_None));
    const bool Offense=P.FinishClip.IsNone() && (LayVisual || (ReceivingLay && OffenseView::Lay(Clip)) || Clip.ToString().StartsWith(TEXT("OB_")) || SigTake);
    const auto& Beat = Highlights.Beats[I];
    const bool PosterAttack=M.PosterVariant>=0 && I==M.PosterDunker && (M.PosterLocked || (M.PosterAge>0 && P.Landing));
    const bool PosterBlock=M.PosterVariant>=0 && I==M.PosterDefender &&
        (M.PosterLocked || (M.PosterElapsed>0 && (P.Down || (M.PosterAge>0 && M.PosterElapsed<.72f && FPlayHighlights::Dead(M)))));
    const bool Paired=PosterAttack || PosterBlock;
    if (Paired)
    {
        Clip=PosterPair::Clip(M.PosterVariant,PosterAttack,ClipFolder[M.PosterDunker].EndsWith(TEXT("Guard")));
        Loop=false;
    }
    const auto* Track=M.Ultimate ? nullptr : M.DunkTrack();
    const bool AttackTrack=P.FinishClip.IsNone() && Track && I==M.DunkActor && (Dunk || P.Landing);
    const bool BlockTrack=Track && I==M.PosterDefender && M.PosterDunker==M.DunkActor &&
        (M.PosterLocked || (M.PosterSlamAt>0 && P.Down && Track->Contact+M.PosterElapsed-M.PosterSlamAt<Track->End));
    const bool Authored=AttackTrack || BlockTrack;
    const double TrackTime=!Authored ? 0. : Dunk || M.PosterLocked ? double(M.Elapsed) :
        AttackTrack ? Track->Land-P.Landing : Track->Contact+M.PosterElapsed-M.PosterSlamAt;
    if (Authored)
    {
        Clip=AttackTrack ? Track->Clip : Track->BlockClip;
        Loop=false;
    }
    const bool Pullup = !Authored && !Paired && Beat.Clip=="Cel_Rim_Pullup" && FPlayHighlights::Dead(M);
    const bool Highlight = P.FinishClip.IsNone() && !Authored && !React && !Paired && !Beat.Clip.IsNone() && Beat.Age>=0 && !Dunk && !M.StopLeft &&
        (!P.Landing || Pullup) && (!P.Down || Beat.Clip=="React_GetUp_Glare") &&
        (!Beat.Cosmetic || FPlayHighlights::Dead(M));
    if (Highlight) { Clip=Beat.Clip; Loop=false; }
    // A relay receiver owns the ball, but the caller owns the finish.
    // The receiver's personal approach would plant a dribble in midair.
    const bool Relay=Super && I==M.RelayReceiver && I!=M.Caller;
    const bool Pivot=!Relay && M.Data[I].UltimatePrimary=="PivotSpinDunk";
    const bool DoubleTake=M.Data[I].UltimatePrimary=="UpAndUnder";
    const bool IsLightsOut=!Relay && (DoubleTake || M.Data[I].UltimatePrimary=="ShammgodDunk") && !P.NormalJump && (Own || P.Landing>0);
    const bool TimingClip=!P.FinishClip.IsNone();
    if (TimingClip)
    {
        Clip=P.FinishClip;
        Position=IsLightsOut ? LightsOut::LocalTime(M.LastDunk[I],P.FinishAge,DoubleTake) : P.FinishAge;
        Loop=false;
    }
    // A plain Lights Out fallback (no clip) flies the generic Ultimate dunk, not the tell pose.
    else if (Own && Super && (Pivot || (IsLightsOut && M.Phase!=EPlay::Dunk)))
    {
        // The authored pivot starts after the interruptible tell.
        const bool Approach=Pivot && V2::Distance(M.Origin,M.Goal)>M.Data[I].UltimateTiming.StartDistanceM+.4;
        Clip=Approach ? "Dribble_Run" : "Ultimate_Offense";
        Position=Approach ? M.Elapsed : .36f*M.Elapsed/M.Duration;
    }
    const auto& Screen=P.Bowl;
    const bool ScreenPose=(Screen.ScreenLeft>0 || Screen.HardLeft>0) && !Authored &&
        !TimingClip && !Highlight && !Paired && !React && !P.Air && !P.Down && !Own;
    float ScreenTime=0;
    if (ScreenPose)
    {
        Loop=false;
        ScreenTime=Screen.ScreenLeft>0 ? 1-Screen.ScreenLeft/Screen.ScreenSpan : 1-Screen.HardLeft/M.BowlRules.SlipS;
        // The paired layer owns the impact. Blend back to a stable base at release.
        if (Screen.ImpactLeft>0)
        {
            Clip=Screen.ScreenLeft>0 ? "Def_Stance_Idle" : "Trio_ScreenSet";
            ScreenTime=0;
        }
        else if (Screen.ScreenLeft<=0) Clip="Trio_ScreenSet";
        else if (Screen.ScreenResult==EScreenResult::Over) Clip="Trio_FightOver";
        else if (Screen.ScreenResult==EScreenResult::Under) Clip="Trio_GoUnder";
        else Clip="Trio_ScreenBump";
    }
    FName ThreatTake;
    float ThreatPhase=0;
    if (!Highlight && !Authored && !Paired && !ScreenPose && !TimingClip && !Super)
    {
        using TripleThreat::EMove;
        const auto& R=M.ThreatRules;
        if (React && P.Bite.CatchSide)
        {
            const auto& D=M.T.DefenderReads.Profiles.FindChecked(P.Bite.Clip);
            const bool Recover=P.Bite.Elapsed>=D.RecoverStart;
            const bool Right=P.Bite.CatchSide>0;
            if (P.Bite.Lunge>0) ThreatTake=Recover ? "TT_RecoverPump" : "TT_BitePump";
            else if (Recover) ThreatTake=Right ? "TT_RecoverJab_R" : "TT_RecoverJab_L";
            else ThreatTake=Right ? "TT_BiteJab_R" : "TT_BiteJab_L";
            ThreatPhase=Recover ? (P.Bite.Elapsed-D.RecoverStart)/(D.RecoverEnd-D.RecoverStart) :
                P.Bite.Elapsed/D.RecoverStart;
        }
        else if (Carry && P.Free() && !GuardTrack && !React)
        {
            if (Threat.Move==EMove::Settle)
            {
                // Catch attachment to plant spans five 30 Hz frames.
                constexpr float PlantS=5.f/30;
                if (Threat.Age<PlantS)
                {
                    ThreatTake=Threat.Side>0 ? "TT_Catch" : "TT_CatchMirror";
                    ThreatPhase=Threat.Age/PlantS;
                }
                else
                {
                    ThreatTake=Threat.Side>0 ? "TT_Hold" : "TT_HoldMirror";
                    ThreatPhase=FMath::Frac((Threat.Age-PlantS)/(.4f));
                }
            }
            else if (Threat.Move==EMove::Jab)
            {
                ThreatTake=Threat.Side>0 ? "TT_Jab_R" : "TT_Jab_L";
                ThreatPhase=Threat.Age/(R.JabS+R.ReadS);
            }
            else if (Threat.Move==EMove::Pump)
            {
                ThreatTake="TT_Pump";
                ThreatPhase=Threat.Age/(R.PumpS+R.ReadS);
            }
            else if (Threat.Move==EMove::Retreat)
            {
                ThreatTake="TT_Reset";
                ThreatPhase=Threat.Age/R.RetreatS;
            }
            else if (Threat.Fakes && Threat.Age<R.ShoulderS &&
                     (Threat.Move==EMove::BlowBy || Threat.Move==EMove::Rip))
            {
                ThreatTake=Threat.Side>0 ? "TT_Go_L" : "TT_Go_R";
                ThreatPhase=Threat.Age/R.ShoulderS;
            }
        }
    }
    if (Carry && !Highlight && !Authored && !Paired && !ScreenPose && !TimingClip &&
        !Super && !React && !GuardTrack && !P.Down && !P.Stun && P.Response.Clip.IsNone())
    {
        const float Charge=P.Hold>0 ? P.Hold/FMath::Max(UE_SMALL_NUMBER,M.ShotTarget(I)) : 0.f;
        const auto Sample=PivotTakes::Select(Threat,P.Post,M.PostRules,Clip,ThreatTake,Playing[I],ThreatPhase,Charge);
        if (!Sample.Clip.IsNone())
        {
            ThreatTake=Sample.Clip;
            ThreatPhase=Sample.Phase;
        }
    }
    OffBall::FInboundTarget Outlet;
    if (M.Phase==EPlay::Inbound && !Authored && !Paired && !React && !TimingClip && !Highlight &&
        !ScreenPose && !PaintPair.Claims(I) && P.Response.Clip.IsNone() && ThreatTake.IsNone())
    {
        const bool Local=M.LocalTeams || M.Basics;
        const bool Driven=Local ? !M.Cpu[I] : !Auto && M.Selected==I;
        Outlet=OffBall::InboundTarget(M,I,Clip,Driven ? (Local ? &M.Script[I] : &Intent) : nullptr);
        if (!Outlet.Take.IsNone())
        {
            ThreatTake=Outlet.Take;
            ThreatPhase=OffBall::CatchPhase;
        }
    }
    FName ThreatKey;
    if (!ThreatTake.IsNone())
    {
        ThreatKey=FName(*(ClipFolder[I]/TEXT("TimingV2")/ThreatTake.ToString()));
        if (!Clips.Contains(ThreatKey))
        {
            const FString Path=ThreatKey.ToString()+TEXT(".")+ThreatTake.ToString();
            Clips.Add(ThreatKey,LoadObject<UAnimSequence>(nullptr,*Path,nullptr,LOAD_NoWarn | LOAD_Quiet));
        }
        if (Clips[ThreatKey].Get()) Clip=ThreatTake;
        else
        {
            ThreatKey=NAME_None;
            Outlet.Take=NAME_None; // Keep the stride overlay on rigs missing the full take.
        }
    }
    const bool PowerTake = ActivePower >= 0 && Clip == PowerDunks::Takes[ActivePower].Clip;
    // Use the physical jump and block IK unchanged. Only the sampled pose changes.
    const bool Response=!P.Response.Clip.IsNone() && !Authored && !Paired && !TimingClip &&
        !Super && !React && !ScreenPose && !P.Down && !P.Stun && ThreatKey.IsNone();
    if (Response)
    {
        Clip=P.Response.Clip;
        Loop=false;
    }
    const bool AirPass=P.JumpPassAge>=0 && P.JumpPassAge<=JumpPassView::EndS &&
        !P.Down && !P.Stun && !React && !Authored && !Paired && !TimingClip &&
        !Response && !ScreenPose && !Highlight && !Super && !Dunk && !P.Landing;
    if (AirPass)
    {
        ThreatKey=NAME_None;
        Clip="A12_PassReset";
        Loop=false;
    }
    const bool MenuTake=HomeCast.Scene && HandlePose && Clip==Rhythm.Clip &&
        !Clip.ToString().StartsWith(TEXT("OB_Between_")) && !Clip.ToString().StartsWith(TEXT("OB_Behind_"));
    const FName KeyName=!ThreatKey.IsNone() ? ThreatKey : GuardTrack && Clip==GuardTake ? GuardKey : FName(*((Authored || TimingClip || ScreenPose || Response || MenuTake || AirPass) ? ClipFolder[I] / TEXT("TimingV2") / Clip.ToString() :
        OffenseView::Sequence(M,ClipFolder[I],Clip)));
    if (!Clips.Contains(KeyName))
    {
        FString Path = KeyName.ToString() + TEXT(".") + Clip.ToString();
        Clips.Add(KeyName, LoadObject<UAnimSequence>(nullptr, *Path));
    }
    auto *Seq = Clips[KeyName].Get();
    const auto& GuardRules=M.DefenseRules;
    const bool GuardPose=GuardTrack && Clip==GuardTake;
    if (GuardPose && Seq && (Clip==GuardRules.Def_Shuffle_L || Clip==GuardRules.Def_Shuffle_R ||
        Clip==GuardRules.Def_Stance_Idle) && PlayGuardShuffle(Body,ClipFolder[I],P,Playing[I],PoseAge[I],
            Dt*(M.Freeze ? M.T.Dilation : 1),Seq->GetPlayLength()))
        Seq=nullptr; // The blendspace owns playback until the next single clip.
    if (Seq && Clip != Playing[I])
    {
#if WITH_EDITOR
        if (M.TeamSize==3 && (OffenseView::LayFilmProof() ||
            (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("ArmAudit")))) &&
            (LayVisual || Clip=="Hook_Left" || Clip=="TT_K17_B09"))
            UE_LOG(LogTemp,Display,TEXT("RIM_SELECTION seed=%d slot=%d live=%.3f profile=%s path=%s stage=%s"),
                int32(M.Audit.Seed),I,M.Live,*P.MoveClip.ToString(),*KeyName.ToString(),
                Carry ? TEXT("gather") : TEXT("follow"));
#endif
        Playing[I] = Clip;
        PoseAge[I] = 0;
        Body->SetAnimation(Seq);
#if WITH_EDITOR
        if (!Outlet.Take.IsNone() && Clip==Outlet.Take &&
            (FParse::Param(FCommandLine::Get(),TEXT("ArmAudit")) || FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof"))))
            UE_LOG(LogTemp,Display,TEXT("INBOUND_BIND live=%.3f slot=%d from=%d clip=%s phase=%.3f"),
                M.Live,I,M.Owner,*Seq->GetName(),ThreatPhase);
        // Log the sequence actually bound, including a mid-dunk poster swap.
        // FullMatchProof can run without the harness or ArmAudit.
        if (M.TeamSize==3 && (Dunk || (Carry && P.Lay && P.Finish==EFinish::Putback)) &&
            (FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof")) || FParse::Param(FCommandLine::Get(),TEXT("ArmAudit"))))
            UE_LOG(LogTemp,Display,TEXT("DUNK_PLAY seed=%d live=%.3f trip=%d slot=%d clip=%s range=%.3f index=%d pair=%d lob=%d poster=%d put=%d ultimate=%d"),
                int32(M.Audit.Seed),M.Live,M.Id,I,*Seq->GetName(),Dunk ? M.Distance : V2::Distance(P.P,M.Rim(M.Team)),
                Dunk ? M.DunkIndex : INDEX_NONE,PosterAttack ? M.PosterVariant : INDEX_NONE,
                int(Dunk && M.Alley.Valid()),int(Dunk && M.PosterLocked),int(!Dunk),int(M.Ultimate));
#endif
        Body->SetPlayRate(0);
    }
    FName BallSocket = Clip=="Ult_Landslide" ? "ball_socket_l" : "ball_socket_r";
    float GatherWeight = 0, HoldFraction = 0, Attach = GuardPose && Carry ? 1.f : 0.f;
    if (Seq)
    {
        PoseAge[I] += Dt * (M.Freeze ? M.T.Dilation : 1);
        float Len = Seq->GetPlayLength();
        // Seek through the authored notify times. Gameplay owns fractional-frame gates.
        auto Marker = [Seq](FName Name, float Frame) {
            for (const auto &Event : Seq->Notifies)
                if (const auto *Cue = Cast<UCourtMarker>(Event.Notify); Cue && Cue->Cue == Name)
                    return Event.GetTime();
            return Frame / 30.f;
        };
        if (AirPass)
        {
            const auto Exchange=JumpPassView::Sample(P,M.JumpPassReleaseS(),M.PassFacing.ChestDeg);
            Position=Exchange.PassS;
            BallSocket=Exchange.Socket();
            Attach=Carry && P.Throw.Left>0 ? 1.f : Own && M.Phase==EPlay::Pass ?
                1-FMath::SmoothStep(0.f,FMath::Min(.08f,M.Duration*.33f),M.Elapsed) : 0.f;
        }
        else if (Authored)
        {
            Position=FMath::Max(0.,TrackTime+(BlockTrack?Track->Sync:0));
            BallSocket="ik_hand_gun";
        }
        else if (Paired)
        {
            const float Contact=Marker("PosterContact",35);
            const float Slam=Marker("release",FMath::RoundToInt(Contact*30)+5);
            if (PosterAttack)
            {
                BallSocket="ik_hand_gun";
                const float Land=Marker("land",58);
                HoldFraction=FMath::Clamp((Marker("let_go",50)-Slam)/(Land-Slam),0.f,.8f);
                Position=M.PosterLocked ? FMath::Lerp(Contact,Slam,M.PosterProgress()) :
                    FMath::Lerp(Slam,Land,1-P.Landing/LandingSpan);
            }
            else
            {
                const float End=Marker("ready",100);
                const float U=P.Down && M.PosterRecovery>0 ? 1-P.Down/M.PosterRecovery :
                    (M.PosterElapsed-M.PosterSlamAt)/.50f;
                Position=M.PosterLocked ? Contact+M.PosterProgress()*PosterPair::SlamSpan :
                    FMath::Lerp(Contact+PosterPair::SlamSpan,End,FMath::Clamp(U,0.f,1.f));
            }
        }
        else if (HasDunkLanding(Clip) && (Dunk || P.Landing > 0 || (Own && M.Phase == EPlay::Tell)))
        {
            // Seek rather than dispatch notifies. Slow motion can skip fractional frames.
            const float ImpactTime = Marker("contact", -1);
            const float Release = Marker("release", -1);
            const float Contact = Release >= 0 ? Release : ImpactTime >= 0 ? ImpactTime : Marker("impact", -1);
            if (Contact > .75f)
            {
                if (Dunk)
                    Position = FMath::Lerp(PowerTake ? Marker("gather", 2) : .75f, Contact, M.Elapsed / M.Duration);
                else if (P.Landing > 0)
                {
                    const float Land = Marker("land", -1);
                    const float End = Land > Contact ? Land : Len;
                    Position = FMath::Lerp(Contact, End, 1 - P.Landing / LandingSpan);
                    const float LetGo = Marker("let_go", -1);
                    if (LetGo > Contact && End > LetGo)
                        HoldFraction = (LetGo - Contact) / (End - Contact);
                }
            }
            const float Gather = Marker("gather", -1);
            const float SwitchAt = Marker("hand_to_hand", -1);
            if (Gather >= 0 && SwitchAt >= Gather && Release > SwitchAt)
            {
                // V3b bakes the off-hand handover on the independent IK track.
                if (Body->DoesSocketExist("ik_hand_gun"))
                    BallSocket = "ik_hand_gun";
                if (Own && M.Phase == EPlay::Tell)
                    GatherWeight = FMath::SmoothStep(Gather, Gather + .05f, Position);
            }
        }
        else if (Clip == "Dunk_Long" || Clip == "Dunk_Tomahawk")
        {
            const float ReleaseAt = Marker("release", 26);
            if (Dunk)
            {
                Position = ReleaseAt * M.Elapsed / M.Duration;
                if (Clip=="Dunk_Tomahawk" && !M.Ultimate && !PosterAttack)
                {
                    VisualLaunch=OffenseView::TomahawkLaunchS;
                }
            }
            else if (P.Landing > 0)
                Position = FMath::Lerp(ReleaseAt, Marker("land", 36), 1 - P.Landing / LandingSpan);
        }
        else if (Offense && !Highlight)
        {
            Loop=false;
            const float ReleaseAt=Marker("release",17);
            const float Scale=M.T.HandleMoveTimeScale;
            if (const auto* StepShot=M.T.StepBacks.Find(Clip))
            {
                Position=StepShot->AuthoredAge(P.CrossAge ? P.CrossAge : P.Hold ? P.Hold : StepShot->DurationS-P.PoseTime);
                Attach=Carry?1.f:0.f;
            }
            else if (!P.Link.Clip.IsNone() && Clip==P.Link.Clip)
            {
                Position=P.Link.Age/Scale;
                Attach=1;
            }
            else if (M.T.FumbleClips.Contains(Clip))
                Position=Len-P.PoseTime/Scale;
            else if (HandlePose && Clip==Rhythm.Clip)
            {
                if (SigTake) BallSocket="ik_hand_gun";
                Position=Rhythm.Seconds();
                Attach=1;
            }
            else if (P.CrossAge)
            {
                Position=P.CrossAge/Scale;
                Attach=1;
                // A reused Ultimate dribble carries the ball on its baked IK track, as Lights Out does.
                if (SigTake) BallSocket="ik_hand_gun";
            }
            else if (OffenseView::Shot(Clip))
            {
                // Match owns root lift. The catch branch starts five frames into the take.
                const float Start=Clip=="OB_Catch_Shoot" ? Marker("branch",5) : 0.f;
                const bool Held=Carry && P.Hold>0;
                Position=Held ? Start+M.T.Perfect*FMath::Min(1.f,P.Hold/M.ShotTarget(I)) : Len-P.PoseTime;
                Attach=Held ? 1.f : 0.f;
            }
            else if (OffenseView::Lay(Clip) || (LayVisual && Clip==LayHost))
            {
                const auto& ClipTiming=M.MoveTiming(LayVisual ? P.MoveClip : Clip);
                const float ReleasePoint=Marker("release",OffenseView::LayReleaseFrame(Clip));
                const int LaunchFrame=OffenseView::LayLaunchFrame(Clip);
                const float LaunchPoint=Clip=="OB_Euro_Step" ? LaunchFrame/30.f : Marker("launch",LaunchFrame);
                VisualLaunch=LaunchPoint;
                const float Follow=ClipTiming.ReleaseS>0 ? ClipTiming.ClipDurationS-ClipTiming.ReleaseS : M.T.Jump;
                const bool Held=Carry && (P.Lay || P.Hold);
                // LaneOpenS is the motor's final planted tick. Map both
                // landmarks independently when the visual take changes.
                if (Held && P.Lay<=ClipTiming.LaneOpenS)
                {
                    Position=LaunchPoint*P.Lay/FMath::Max(.001f,ClipTiming.LaneOpenS);
                    if (OffenseView::DriveTrace(Clip) && P.LeadS>0)
                    {
                        // Match the first attacking support to the motor's end of run-in.
                        const float Entry=Clip=="OB_Rim_Euro" ? 12.f/30 : 14.f/30;
                        const float Lead=P.LeadEnd(ClipTiming);
                        const float Lift=P.LeadS+ClipTiming.LaneOpenS/P.GroundRate;
                        Position=P.LayElapsed<Lead ? Entry*P.LayElapsed/Lead :
                            FMath::Lerp(Entry,LaunchPoint,FMath::Clamp((P.LayElapsed-Lead)/FMath::Max(.001f,Lift-Lead),0.f,1.f));
                    }
                }
                else if (Held)
                    Position=FMath::Lerp(LaunchPoint,ReleasePoint,FMath::Clamp(
                        (P.Lay-ClipTiming.LaneOpenS)/FMath::Max(.001f,ClipTiming.LayTime-ClipTiming.LaneOpenS),0.f,1.f));
                else
                    Position=FMath::Lerp(ReleasePoint,Len,1-FMath::Clamp(P.PoseTime/FMath::Max(.001f,Follow),0.f,1.f));
                if (ReceivingLay)
                    Position=FeedU<M.LayFeed.PlantS ? LaunchPoint*(FeedU-.15f)/(M.LayFeed.PlantS-.15f) :
                        FMath::Lerp(LaunchPoint,ReleasePoint,.55f*(FeedU-M.LayFeed.PlantS)/(1-M.LayFeed.PlantS));
                Attach=Held?1.f:Own && M.Phase==EPlay::Shot ? 1-FMath::SmoothStep(0.f,.085f,M.Elapsed):0.f;
            }
            else if (Clip=="OB_Pump_Fake")
            {
                Position=Len*(1-FMath::Clamp(P.PoseTime/M.T.FakeTime,0.f,1.f));
                Attach=Carry?1.f:0.f;
            }
            else if (OffenseView::Pass(Clip))
            {
                Position=P.Throw.Left ? FMath::Max(0.f,ReleaseAt-P.Throw.Left) : ReleaseAt+FMath::Max(0.f,M.T.Recovery-P.PoseTime);
                Attach=P.Throw.Left ? 1.f : Own && M.Phase==EPlay::Pass ? 1-FMath::SmoothStep(0.f,FMath::Min(.08f,M.Duration*.33f),M.Elapsed):0.f;
            }
            else if (Clip=="OB_Catch_Set" || Clip=="OB_Catch_Move")
            {
                const float LeftS=Carry ? -P.Caught : M.Duration-M.Elapsed;
                Position=FMath::Max(0.f,Marker("catch",5)-LeftS);
                Attach=Carry ? 1-FMath::SmoothStep(.18f,.24f,P.Caught) :
                    1-FMath::SmoothStep(0.f,FMath::Min(.105f,M.Duration*.4f),LeftS);
            }
            else if (Clip=="OB_Rebound")
            {
                Position=Marker("catch",17)*(P.Air ? FMath::Min(1.f,P.Air/(M.T.Jump*.5f)):1.f)+(Carry?P.Caught:0);
                Attach=Carry?1-FMath::SmoothStep(.25f,.45f,P.Caught):0.f;
            }
            else if (Clip=="OB_Box_Out" || Clip=="OB_Screen")
            {
                const float Start=Marker("hold",12), End=Marker("hold_end",18);
                Position=PoseAge[I]<Start ? PoseAge[I] : Start+FMath::Fmod(PoseAge[I]-Start,FMath::Max(.01f,End-Start));
            }
            else Position=PoseAge[I];
        }
        else if (Clip=="Putback")
            Position=P.Lay?Marker("release",11)*P.Lay/M.T.LayTime:Marker("release",11)+M.T.Jump-P.PoseTime;
        else if (Clip == "Alley_Oop_Finish")
        {
            const float ReleaseAt = Marker("release", 17);
            Position = Dunk ? FMath::Lerp(Marker("catch", 4), ReleaseAt, M.Elapsed / M.Duration)
                            : FMath::Lerp(ReleaseAt, Marker("land", 27), 1 - P.Landing / LandingSpan);
        }
        else if (Clip == "Pass_Bounce" || Clip == "Pass_Intercept")
            Position = (Clip == "Pass_Bounce" ? Marker("release", 7) : Marker("catch", 5)) + M.T.Recovery - P.PoseTime;
        else if (Clip == "Rebound_Catch")
            Position = Marker("catch", 5) * FMath::Min(1.f, P.Caught / .18f) + FMath::Max(0.f, P.Caught - .18f);
        else if (Clip == "HandUp_Contest")
            Position = FMath::Min(Marker("contest_end", 14), PoseAge[I]);
        if (GuardPose && !Own)
        {
            const auto& G=P.GuardState;
            if (G.ChaseAge>=0)
                Position=G.ChaseAge<GuardFootwork::TurnS ? G.ChaseAge : G.ChaseAge-GuardFootwork::TurnS;
            else if (G.SealLeft>0 && (Clip==GuardRules.Def_Seal_L || Clip==GuardRules.Def_Seal_R))
                Position=FMath::Min(GuardFootwork::ShowHoldS,.4f+GuardRules.SealS-G.SealLeft);
            else if (G.SwingLeft>0 && (Clip==GuardRules.Def_Swing_L || Clip==GuardRules.Def_Swing_R))
            {
                // The reversal needs the loaded hip and release (frames
                // 7..16), not the anticipation of a full beaten turn.
                const float U=1-FMath::Clamp(G.SwingLeft/FMath::Max(.01f,GuardRules.SwingS),0.f,1.f);
                Position=(7.f+9.f*U)/GuardFootwork::Hz;
            }
            else if (Clip==GuardRules.Def_AngleShow_L || Clip==GuardRules.Def_AngleShow_R)
                Position=FMath::Min(GuardFootwork::ShowHoldS,PoseAge[I]);
            else if (Clip==GuardRules.Def_Closeout)
            {
                const auto& Path=GuardFootwork::Remaining;
                int K=0;
                while (K+2<int(UE_ARRAY_COUNT(Path)) && Path[K+1]>G.CloseRemaining) ++K;
                const float U=FMath::Clamp((Path[K]-G.CloseRemaining)/(Path[K]-Path[K+1]),0.f,1.f);
                Position=(K+U)/GuardFootwork::Hz;
            }
        }
        if (Highlight)
        {
            // Seek the successful contact on its event frame. Never predict a steal or possession.
            const float Begin = Beat.Cosmetic ? 0.f : Marker("contact",0);
            const float End = Marker("ready",int(Len*30));
            const float Until = Beat.Cosmetic ? 1.16f : .54f;
            // The swept hit owns frame zero, including every hit-stop render.
            const float ImpactAge=M.Swat.Active(M) && M.Swat.Player==I ? M.Elapsed : Beat.Age;
            Position = FMath::Lerp(Begin,End,FMath::Clamp(ImpactAge/Until,0.f,1.f));
            if (Pullup) HoldFraction = Marker("let_go",28)/End;
        }
        // The post pickup played on B09. Shoot clears Post before setting
        // Hook_Left, so the new sequence must begin at release, not load.
        if (Clip=="Hook_Left" && !P.Post.Active && P.Pose=="Hook_Left" && P.PoseTime>0)
            Position=OffenseView::HookFollow(Marker("release",16.5f),Len,P.PoseTime,M.PostRules.FollowS);
        if (!ThreatKey.IsNone())
        {
            Loop=false;
            Position=Len*FMath::Clamp(ThreatPhase,0.f,1.f);
            if (ThreatTake=="TT_Catch" || ThreatTake=="TT_CatchMirror")
                Position=FMath::Lerp(Marker("attach",4),Marker("plant",9),FMath::Clamp(ThreatPhase,0.f,1.f));
            else if (ThreatTake=="TT_Go_L" || ThreatTake=="TT_Go_R")
                Position=FMath::Lerp(Marker("hold",13),Len,ThreatPhase);
            else if (ThreatTake=="TT_Pump")
            {
                // The sell coincides with full extension, even when the
                // two rigs or a new pump take have different durations.
                const float Peak=Marker("hold",7);
                const float Sell=M.ThreatRules.PumpS;
                Position=Threat.Age<=Sell ? Peak*Threat.Age/Sell :
                    FMath::Lerp(Peak,Len,(Threat.Age-Sell)/M.ThreatRules.ReadS);
            }
            Attach=Carry ? 1.f : 0.f;
        }
        else if (ShowThreat && !Highlight)
        {
            const auto& R=M.ThreatRules;
            if (Threat.Move==TripleThreat::EMove::Pump)
                Position=Len*FMath::Min(1.f,Threat.Age/(R.PumpS+R.ReadS));
            else if (Threat.Move==TripleThreat::EMove::Jab)
                Position=M.MoveTiming(Clip).FumbleS*FMath::Min(1.f,Threat.Age/R.JabS);
            else Position=Marker("catch",17)+Threat.Age;
            Attach=1;
        }
        if (ScreenPose) Position=Len*ScreenTime;
        if (Response) Position=P.Response.Age;
        if ((SkillGather || SkillFollow) && Clip==M.Data[I].SignatureClip)
        {
            const float Release=Marker("release",16.5f);
            Position=SkillGather ? AbilityGrip::Gather(M,I,Release) : Release+(GripOwner==I && GripReleaseAge<0 ? 0.f : M.Elapsed);
        }
        if (Position >= 0)
            Position = FMath::Min(Position, Len);
        Body->SetPosition(Position >= 0 ? Position
                          : Loop        ? FMath::Fmod(PoseAge[I], Len)
                                        : FMath::Min(PoseAge[I], Len),
                          false);
    }
    const OffBall::FSupport BaseMotion(Clip);
    const bool ShowForDrive=BaseMotion.Travel && BaseMotion.Active(M,I) &&
        !Response && !React && !Paired && !Authored && !TimingClip && !Highlight &&
        !ScreenPose && !PaintPair.Claims(I) && OffBall::KickReady(M,I);
    FTrioMotion::FPose OffBallPose;
    if (!AirPass && !Response && !GuardPose && !P.GuardState.Assisting && ThreatKey.IsNone() && !ScreenPose && FTrioMotion::Enabled(M) && !Highlight && !React && !Paired && !Authored &&
        !PowerTake && !TimingClip && !M.StopLeft && !P.Post.Active && !P.Bowl.StumbleSpan)
        OffBallPose=FTrioMotion(M,M.T.Trio).Sample(I,TrioPlayback[I]);
    else
        TrioPlayback[I]={};
    // A full-body relocation jog would hide the traced catch arms.
    if (ShowForDrive && OffBallPose.Clip=="Trio_RelocateJog") OffBallPose={};
    if (ScreenPose && Screen.ImpactLeft>0)
        OffBallPose=FTrioMotion(M,M.T.Trio).ScreenImpact(I);
    // The spin is baked into the skeleton. Use the same rim-relative basis as the hand track.
    const V2 Heading=!Outlet.Take.IsNone() && Clip==Outlet.Take ? Outlet.Facing(M,I) :
        Pivot && TimingClip && Clip==M.Data[I].UltimateTiming.Clip ?
        RimPlane::PivotHeading(RimPlane::Approach(P.FinishOrigin,M.Rim(M.TeamOf(I))),P.FinishAxis) :
        GuardPose && P.GuardState.ChaseAge>=0 ? P.GuardState.ChaseBasis : P.Face;
    float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X)) - 90;
    if (OffBallPose.Blend>0 && !OffBallPose.Forward.IsNearlyZero())
    {
        const auto& Axis=OffBallPose.Forward;
        const float TargetYaw=FMath::RadiansToDegrees(FMath::Atan2(Axis.Y,Axis.X))-90;
        Yaw+=OffBallPose.Blend*FMath::FindDeltaAngleDegrees(Yaw,TargetYaw);
    }
    float Lean = P.Margin ? -22 : P.Cross ? (P.Delay ? 25 : -25) : P.Comet ? 20 : 0;
    if (P.Roof)
        Lean = -10;
    if (P.Slide)
        Lean = 32;
    if (Own && M.Ultimate && Dunk && !Pivot && !IsLightsOut && Clip != "Ult_Landslide")
        Yaw += M.Elapsed / M.Duration * 360;
    double Lift = M.Height(I);
    // An authored finish or poster may have replaced the reaction clip above.
    if (React && Clip==P.Bite.Clip)
    {
        const auto* Reaction=M.T.DefenderReads.Profiles.Find(Clip);
        if (ensureMsgf(Reaction && !Reaction->Root.IsEmpty() && Reaction->RecoverEnd>0,
            TEXT("Missing reaction lift %s"),*Clip.ToString()))
            Lift=Reaction->Sample(P.Bite.Age).Z;
    }
    if (P.Landing)
        Lift = (M.T.RimHeight - M.T.Hand) * P.Landing / LandingSpan;
    // Root lock leaves horizontal travel with gameplay. Restore the authored jump and hang.
    V2 Feet=P.P;
    if (Authored)
    {
        const auto Point=Track->World(M.DunkStart,M.DunkDir,P.ForwardRig,TrackTime,BlockTrack);
        Feet=Dunk ? P.P : V2(Point);
        Lift=AttackTrack && Dunk ? M.Height(I) : Point.Z;
        Yaw=FMath::RadiansToDegrees(FMath::Atan2(M.DunkDir.Y,M.DunkDir.X))-90+(BlockTrack?Track->Yaw:0);
        Lean=0;
    }
    if (Paired && Seq)
    {
        const V2 Dir=M.PosterDirection*(PosterAttack?1.:-1.);
        Yaw=FMath::RadiansToDegrees(FMath::Atan2(Dir.Y,Dir.X))-90;
        Lean=0;
        const FVector Root=Seq->ExtractRootTrackTransform(FAnimExtractContext(double(Position)),nullptr).GetTranslation();
        Lift=.01*Root.Z;
        if (PosterBlock)
        {
            const double Return=1-FMath::SmoothStep(.58,1.,double(Position/Seq->GetPlayLength()));
            Feet+=V2(FRotator(0,Yaw,0).RotateVector(Root))*(.01*Return);
        }
    }
    if (Highlight && Seq)
    {
        if (!Beat.Face.IsNearlyZero())
            Yaw = FMath::RadiansToDegrees(FMath::Atan2(Beat.Face.Y,Beat.Face.X))-90;
        Lean=0;
        const FVector Root = Seq->ExtractRootTrackTransform(FAnimExtractContext(double(Position)),nullptr).GetTranslation();
        Lift = .01 * Root.Z;
        if (Beat.Pair())
        {
            // Each partner reaches the shared contact point on frame 18. Let formation keep moving.
            const float Weight = FMath::SmoothStep(0.f,15.f,Position*30)*(1-FMath::SmoothStep(20.f,36.f,Position*30));
            const V2 Center = (P.P+M.A[Beat.Partner].P)*.5;
            const V2 Right(Beat.Face.Y,-Beat.Face.X);
            const V2 Anchor = Center - Beat.Face*.71 + Right*.16;
            if (Beat.Bump)
            {
                // Both chests meet on the first accent at frame 11, then separate on landing.
                const double U = FMath::Clamp((Position*30.-3.)/16.,0.,1.);
                const double Arc = 4*U*(1-U);
                Lift += .27*Arc;
                // At frame 11 the raised forearms meet at different depths
                // on each bind pair. Split their measured clearance equally
                // during the airborne arc, leaving both landings in place.
                const int Forwards=int(P.ForwardRig)+int(M.A[Beat.Partner].ForwardRig);
                const double ClearanceM=Forwards==2 ? .095 : Forwards==1 ? .045 : .02;
                const double StandOff=.215*Body->GetComponentScale().X+ClearanceM;
                Feet = FMath::Lerp(Feet,Center-Beat.Face*StandOff,Arc);
            }
            else
                Feet = FMath::Lerp(Feet,Anchor + Beat.Face*(-.01*Root.Y) + Right*(.01*Root.X),double(Weight));
        }
    }
    if (PowerTake && Seq)
    {
        const FVector Travel = Seq->ExtractRootTrackTransform(FAnimExtractContext(double(Position)), nullptr).GetTranslation();
        if (!Dunk) Lift = .01 * Travel.Z;
        // The bind faces local +Y. Only add the cross-court curve to the simulated drive.
        Feet += V2(FRotator(0,Yaw,0).RotateVector(FVector(.01*Travel.X,0,0)));
    }
    if(M.Ultimate && Own)
    {
        if(!Dunk && Id=="camille_laurent")
        {
            Lift=M.OrbitalLift(M.Elapsed);
        }
    }
    if (TimingClip) { Lift=P.FinishLift; Lean=0; }
    if (Dunk) Lift=M.Height(I);
    if (M.Swat.Active(M) && M.Swat.Player==I)
    {
        // The jump clock already supplies the elevation. Never layer the
        // cinematic jump root on top of the physical contact.
        Lift=M.AirHeight(P);
        Lean=0;
        Yaw=FMath::RadiansToDegrees(FMath::Atan2(P.Face.Y,P.Face.X))-90;
    }
    Body->SetWorldLocationAndRotation(FVector(Feet, Lift + .015) * 100, FRotator(0, Yaw, Lean));
    // Resolve the opponent joint on the game thread. Workers receive only the point.
    auto& Touch=P.Bowl.Touch;
    if (Touch.Checking() && M.IsPlayer(Touch.Other))
        if (auto* OtherBody=Players[Touch.Other].Get(); OtherBody && OtherBody->DoesSocketExist(Touch.HipSocket))
            Touch.HipTarget=OtherBody->GetSocketLocation(Touch.HipSocket);
    const auto& Cue=HandsLayer.Cues[I];
    const bool PlainGuard=GuardPose && (Clip==GuardRules.Def_Shuffle_L ||
        Clip==GuardRules.Def_Shuffle_R || Clip==GuardRules.Def_Stance_Idle);
    const bool CatchTarget=(!AirPass && Outlet.Ready) || (ShowForDrive && OffBallPose.Clip.IsNone());
    const bool HandsFree=!AirPass && !CatchTarget && !Response && (!GuardPose || PlainGuard) && !Highlight && !React && !Paired &&
        !Authored && !PowerTake && !TimingClip && !Super && ThreatKey.IsNone() && !ScreenPose && !Beat.Bump &&
        (OffBallPose.Clip.IsNone() || OffBallPose.Clip=="Trio_VCut" || OffBallPose.Clip=="Trio_Backdoor" ||
            OffBallPose.Clip=="Trio_RelocateJog") &&
        (PlainGuard || BaseMotion.Travel || BaseMotion.Cut || Clip=="Deny_Stance" || Clip=="Defensive_Stance_Idle" ||
            Clip=="Defensive_Slide_L" || Clip=="Defensive_Slide_R");
    // An interrupted layer must not pop back in at full weight when the higher-priority pose ends.
    HandsLayer.Occupied[I]=!HandsFree;
    const bool UseHands=HandsFree && Cue.Blend>0 && !PaintPair.Claims(I) && !PaintPair.Claims(Cue.Other);
    URimStride::Drive(Body,M,I,Dt,ClipFolder[I],OffBallPose,UseHands ? &Cue : nullptr,PaintPair.For(I),CatchTarget);
    Body->TickAnimation(0, false);
    if (!HomeCast.Scene && Dt>0 && Seq) Mix.PoseCues(this,M,I,Seq,Position,Beat.Bump,ClipFolder[I].EndsWith(TEXT("Guard")));
    Body->RefreshBoneTransforms();
#if WITH_EDITOR
    if (LayVisual && M.TeamSize==3 && OffenseView::LayFilmProof())
    {
        // Read evaluated assets after RefreshBoneTransforms. A requested layer
        // may be absent, suppressed or still at zero weight.
        TArray<UAnimSequence*> LaySources;
        URimStride::PlaybackSources(Body,LaySources);
        FString BoundHost, BoundContest;
        for (UAnimSequence* Source:LaySources)
        {
            if (!Source) continue;
            if (Source->GetFName()==LayHost) BoundHost=Source->GetPathName();
            if (Source->GetName().StartsWith(TEXT("OB_CL_"))) BoundContest=Source->GetPathName();
        }
        UE_LOG(LogTemp,Display,TEXT("LAY_PLAY seed=%d slot=%d live=%.4f profile=%s requested=%s played=%d host=%s overlay=%s weight=%.3f stage=%s"),
            int32(M.Audit.Seed),I,M.Live,*P.MoveClip.ToString(),*LayHost.ToString(),int(!BoundHost.IsEmpty()),
            BoundHost.IsEmpty()?TEXT("None"):*BoundHost,BoundContest.IsEmpty()?TEXT("None"):*BoundContest,
            URimStride::LayGripWeight(Body),Carry?TEXT("gather"):TEXT("follow"));
    }
    if (UseHands && M.Harness && FParse::Param(FCommandLine::Get(),TEXT("HandsAudit")))
    {
        const V2 Gap=M.A[Cue.Other].P-P.P;
        double Bend=180;
        for (bool Left:{false,true}) if (Cue.Both || Left==Cue.Left)
        {
            const FVector U=Body->GetSocketLocation(Left?"upperarm_l":"upperarm_r");
            const FVector E=Body->GetSocketLocation(Left?"lowerarm_l":"lowerarm_r");
            const FVector W=Body->GetSocketLocation(Left?"hand_l":"hand_r");
            Bend=FMath::Min(Bend,FMath::RadiansToDegrees(FMath::Acos((E-U).GetSafeNormal()|(W-E).GetSafeNormal())));
        }
        UE_LOG(LogTemp,Display,TEXT("HANDS_TAKE %d %d %d %s %.3f %.2f %.2f %.2f %.2f %.2f"),
            Regulation.Frame,I,Cue.Other,*Cue.Clip().ToString(),Cue.Blend,P.P.X,P.P.Y,Gap.X,Gap.Y,Bend);
    }
#endif
    const bool InspectArms=FParse::Param(FCommandLine::Get(),TEXT("ArmAudit"));
    if (InspectArms) ArmAudit[I].Sample(Body,M,I,Dt,Clip,OffBallPose.Clip,Regulation.Frame);
    static const bool CheckTrio=FParse::Param(FCommandLine::Get(),TEXT("TrioAudit")) ||
        FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof"));
    if (CheckTrio && !OffBallPose.Clip.IsNone()) URimStride::AuditTrio(Body);
    if (Carry && P.Post.Active && P.SigMove==SigMoves::EMove::Post && Clip=="Dribble_Idle")
    {
        const FVector Palm=Body->GetSocketLocation(P.Left?"ball_socket_l":"ball_socket_r");
        VisualBall=(Palm+FVector(P.Face,0)*CarryBounce::RadiusCm)*.01;
    }
    if (Carry && (M.Dribbling || HandlePose) && (Clip=="Dribble_Run" || Clip=="Dribble_Idle") &&
        Body->DoesSocketExist("ball_socket_r") && Body->DoesSocketExist("ball_socket_l"))
        VisualBall=M.DribbleBeat.Center(Body->GetSocketLocation("ball_socket_r"),
                                        Body->GetSocketLocation("ball_socket_l"))*.01;
#if WITH_EDITOR
    if (Carry && (Clip=="Dribble_Run" || Clip=="Dribble_Idle") &&
        (FParse::Param(FCommandLine::Get(),TEXT("DribbleClose")) || FParse::Param(FCommandLine::Get(),TEXT("DribbleFollow"))))
    {
        const FVector Palm=Body->GetSocketLocation(P.Left?"ball_socket_l":"ball_socket_r");
        UE_LOG(LogTemp,Display,TEXT("DRIBBLE live=%.4f phase=%.4f gap=%.3f speed=%.2f height=%.2f left=%d"),
            M.Live,M.Dribbling ? M.DribbleBeat.Phase : FMath::Frac(float(M.Live*10/PI)),FMath::Abs(FVector::Dist(Palm,VisualBall*100)-CarryBounce::RadiusCm),
            P.Velocity.Size(),VisualBall.Z*100,int(P.Left));
    }
#endif
    if (AirPass && Seq)
    {
        const FVector PalmCm=Body->GetSocketLocation(BallSocket);
        if (Attach>0) VisualBall=FMath::Lerp(VisualBall,PalmCm*.01,Attach);
        if (InspectArms || FParse::Param(FCommandLine::Get(),TEXT("StrideAudit")))
            UE_LOG(LogTemp,Display,TEXT("JUMP_PASS_VIEW seed=%d actor=%d live=%.4f age=%.4f clip=%s bind=%s left=%d dir=%.3f,%.3f frame=%.2f lift=%.3f attach=%.3f gapCm=%.3f"),
                int32(M.Audit.Seed),I,M.Live,P.JumpPassAge,*Seq->GetName(),*ClipFolder[I],int(P.JumpPassLeft),
                P.JumpPassDir.X,P.JumpPassDir.Y,Position*30,Lift,Attach,FVector::Dist(PalmCm,VisualBall*100));
    }
    else if (LayVisual && (OffenseView::NativeLay(Clip) || Clip=="OB_Power_Lay" ||
        Clip.ToString().StartsWith(TEXT("OB_Rim_"))) && Attach>0)
        VisualBall=FMath::Lerp(VisualBall,Body->GetSocketLocation(P.LayLeft?"ball_socket_l":"ball_socket_r")*.01,Attach);
    else if (Attach>0 && Body->DoesSocketExist("ik_hand_gun"))
    {
        FVector Grip=Body->GetSocketLocation("ik_hand_gun");
        if (URimStride::OpticalGrip(Body))
        {
            const FVector Palm=Body->GetSocketLocation("ball_socket_r");
            Grip=AbilityGrip::Center(Palm,Body->GetSocketLocation("ball_socket_l"));
#if WITH_EDITOR
            if (InspectArms && Attach>=1.f)
                UE_LOG(LogTemp,Display,TEXT("UPPER_GRIP clip=%s slot=%d gapCm=%.4f"),*Clip.ToString(),I,
                    FMath::Abs(FVector::Dist(Palm,Grip)-CarryBounce::RadiusCm));
#endif
        }
        if (LayVisual)
        {
            const float Weight=URimStride::LayGripWeight(Body);
            if (Weight>0)
                Grip=FMath::Lerp(Grip,Body->GetSocketLocation(P.LayLeft?"ball_socket_l":"ball_socket_r"),Weight);
        }
        VisualBall=FMath::Lerp(VisualBall,Grip*.01,Attach);
    }
    if (Seq && Attach>0 && Cast<URimStride>(Body->GetPostProcessInstance()))
    {
        const float Square=ShotGather20::Weight(M,I,Seq->GetFName());
        if (Square>0)
        {
            const FVector R=Body->GetSocketLocation("ball_socket_r"), L=Body->GetSocketLocation("ball_socket_l");
            VisualBall=FMath::Lerp(VisualBall,(R+L)*.005,Square);
#if WITH_EDITOR
            if (M.Harness && M.PlayerCount()==6 && FParse::Param(FCommandLine::Get(),TEXT("GatherProof")))
                UE_LOG(LogTemp,Display,TEXT("C10_GRIP %d %s %.4f %.4f %.4f %.4f"),Regulation.Frame,*ClipFolder[I],P.Hold,Square,
                    FMath::Abs((VisualBall*100-R).Size()-CarryBounce::RadiusCm),FMath::Abs((VisualBall*100-L).Size()-CarryBounce::RadiusCm));
#endif
        }
    }
    if (HandlePose && Clip==Rhythm.Clip && Rhythm.Playing() && Seq)
    {
        // Preserve the authored horizontal route (including behind the
        // hips). Blend to the evaluated palm at the two carry boundaries.
        const auto& BeatProfile=HandleRhythm::Takes[Rhythm.Row];
        const float Edge=FMath::Min(Rhythm.At+Rhythm.Lead,BeatProfile.Last()-Rhythm.At);
        const FVector Palm=Body->GetSocketLocation(Rhythm.Left()?"ball_socket_l":"ball_socket_r");
        const FVector CarryCenter=M.DribbleBeat.Center(Palm,Palm);
        FVector Center=FMath::Lerp(CarryCenter,VisualBall*100,FMath::SmoothStep(0.f,.13f,Edge));
        Center=BeatProfile.Attach(Center,Palm,Rhythm.SourceBeat(),Edge);
        const float Floor=FMath::Abs(Rhythm.At-FMath::RoundToFloat(Rhythm.At));
        Center.Z=FMath::Lerp(CarryBounce::RadiusCm,FMath::Max(CarryBounce::RadiusCm,Center.Z),
            FMath::SmoothStep(0.f,.06f,Floor));
        VisualBall=Center*.01;
    }
#if WITH_EDITOR
    if (I==0 && FParse::Param(FCommandLine::Get(),TEXT("SignatureProof")) &&
        (Dunk || P.Post.Active || HandlePose || !P.SigId.IsNone() || Clip.ToString().StartsWith(TEXT("OB_"))))
        UE_LOG(LogTemp,Display,TEXT("SIG POSE hero=%s clip=%s slot=%s left=%d t=%.4f"),
            *M.Data[I].Id.ToString(),*Clip.ToString(),*P.SigId.ToString(),int(P.Left),Position);
    if (Carry && FParse::Param(FCommandLine::Get(),TEXT("DribbleMoveAudit")) &&
        (HandlePose || M.Dribbling || Rhythm.Linked))
    {
        const FVector Center=VisualBall*100;
        auto Gap=[&](FName Socket){return FMath::Abs(FVector::Dist(Body->GetSocketLocation(Socket),Center)-CarryBounce::RadiusCm);};
        UE_LOG(LogTemp,Display,TEXT("HANDLE POSE t=%.5f clip=%s sim=%.5f source=%.5f beat=%.5f phase=%.5f z=%.3f leftGap=%.3f rightGap=%.3f"),
            M.Live,*Clip.ToString(),P.CrossAge,Position,Rhythm.At,M.DribbleBeat.Phase,Center.Z,Gap("ball_socket_l"),Gap("ball_socket_r"));
    }
#endif
    if (GatherWeight > 0)
    {
        VisualBall = FMath::Lerp(VisualBall, Body->GetSocketLocation(BallSocket) * .01, GatherWeight);
    }
    if (Carry && Seq) URimStride::PostBall(Body,VisualBall);
    // Constrain the animated socket, then take the ball from that same pose.
    // Preserve the grip through the first landing frame after possession flips.
    auto BothHands = [&]() {
        return (Body->GetSocketLocation("ball_socket_r")+Body->GetSocketLocation("ball_socket_l"))*.5;
    };
    if (Highlight && !Beat.Cosmetic && Seq && Clip!="Def_Set_Chest")
    {
        const bool Board = Clip=="Def_High_Board";
        const FVector Catch = Board || Clip=="Def_Two_Hand_Wall" ? BothHands() : Body->GetSocketLocation("ball_socket_r");
        if (Carry && Clip!="Def_Glass_Pin" && Clip!="Def_Crowd_Spike" && Clip!="Def_Two_Hand_Wall")
        {
            const float Grab = Clip=="Def_Dive_Poke" ? FMath::SmoothStep(21.f,24.f,Position*30) : 1.f;
            VisualBall = FMath::Lerp(VisualBall,Catch*.01,Grab*(1-FMath::SmoothStep(.28f,.53f,Beat.Age)));
        }
    }
    if (TimingClip && Seq)
    {
        const auto& Timing=M.Data[I].UltimateTiming;
        const bool ScoringTake=Clip==Timing.Clip && (Pivot || M.Data[I].UltimatePrimary=="DoubleSpinFade");
        const float At=P.FinishAge;
        if (ScoringTake)
        {
            // Align the scaled mesh to the baked ball centre while airborne.
            // After the slam the socket follows the wrist, not the falling ball.
            const float Contact=Pivot ? Timing.RimContact : Timing.BallRelease;
            const float LetGo=Pivot ? Timing.RimHangEnd : Timing.BallRelease;
            const float Begin=Pivot ? Timing.Apex : Timing.Takeoff;
            if (At<=Begin) FinishGripCm[I]=FVector::ZeroVector;
            else if (At<=Contact)
            {
                const FVector Target=Pivot && At>=Contact ? FVector(M.Rim(M.TeamOf(I)),M.T.RimHeight) : FVector(M.Ball,M.Z);
                FinishGripCm[I]=(Target*100-Body->GetSocketLocation("ik_hand_gun"))*FMath::SmoothStep(Begin,Contact,At);
            }
            Body->AddWorldOffset(FinishGripCm[I]*(1-FMath::SmoothStep(LetGo,Timing.Land,At)));
        }
        if (Own && Super && (IsLightsOut || (ScoringTake && (Pivot || At<=Timing.BallRelease))))
        {
            FVector Center=Body->GetSocketLocation("ik_hand_gun");
            if (Clip=="UL_Tala_AirSwitch" && Dunk)
            {
                // The trace holds left through hide, touches both at 9 and
                // receives right at 10. Keep the sampled route and correct
                // the grip for mesh scale. Gameplay owns the rim target.
                const float Frame=Position*30.f;
                auto Grip=[&](FName Hand)
                {
                    const FVector Wrist=Body->GetSocketLocation(Hand);
                    return Wrist+(Center-Wrist).GetSafeNormal()*CarryBounce::RadiusCm;
                };
                const double Switch=LightsOut::SwitchWeight(Position);
                const FVector Exchange=FMath::Lerp(Grip("hand_l"),Grip("hand_r"),FMath::SmoothStep(8.f,10.f,Frame));
                const FVector Held=FMath::Lerp(Center,Exchange,Switch);
                const FVector Flight=FVector(M.Ball,M.Z)*100;
                const double Align=Switch*(1.-FMath::SmoothStep(0.f,3.f,Frame)+FMath::SmoothStep(11.f,14.f,Frame));
                const FVector Offset=(Flight-Held)*Align;
                Body->AddWorldOffset(Offset);
                Center=Held+Offset;
#if WITH_EDITOR
                if (FParse::Param(FCommandLine::Get(),TEXT("DribbleMoveAudit")))
                    UE_LOG(LogTemp,Display,TEXT("AIR GRIP frame=%.3f left=%.3f right=%.3f z=%.3f"),Frame,
                        FVector::Dist(Center,Body->GetSocketLocation("hand_l"))-CarryBounce::RadiusCm,
                        FVector::Dist(Center,Body->GetSocketLocation("hand_r"))-CarryBounce::RadiusCm,Center.Z);
#endif
            }
            VisualBall=Center*.01;
        }
    }
    if (AttackTrack && Seq)
    {
        // Mesh scale affects the arm but never the court-space root. Bring
        // the grip onto the baked socket path at the cylinder, then let go.
        const double Grip=FMath::SmoothStep(Track->Apex,Track->Contact,TrackTime)*
            (1-FMath::SmoothStep(Track->Hang,Track->Land,TrackTime));
        FVector Target=Track->Ball(M.DunkStart,M.DunkDir,P.ForwardRig,TrackTime,M.Origin)+FVector(M.DunkEntryOffset(TrackTime),0);
        if (Dunk) Target.Z=DunkFlight::Path(M).Height(M.Elapsed);
        Body->AddWorldOffset((Target*100-Body->GetSocketLocation(BallSocket))*Grip);
        if (Dunk)
        {
            const FVector Base=Body->GetSocketLocation(BallSocket)*.01;
            if (!M.Alley.Valid()) VisualBall=Base;
            else if (!M.AlleyCaught) VisualBall=FVector(M.Ball,M.Z);
            else
            {
                float Seconds, Weight;
                M.Alley.Layer(M.Elapsed,M.AlleyRules.LayerRate,Seconds,Weight);
                const FName Socket=M.Alley.Grip==1 ? "ball_socket_l" : "ball_socket_r";
                VisualBall=FMath::Lerp(Base,Body->GetSocketLocation(Socket)*.01,Weight);
            }
        }
    }
    if (!TimingClip && !Authored && (Dunk || P.Landing > 0 || Pullup))
    {
        const float U = PosterAttack && M.PosterLocked ? FMath::Lerp(.80f,1.f,M.PosterProgress()) :
            Dunk ? M.Elapsed / M.Duration : 1.f;
        const float Grip = Pullup ? 1-FMath::SmoothStep(HoldFraction,.75f,Beat.Age/1.16f)
                                : Dunk ? FMath::SmoothStep(PowerTake ? .83f : .69f, .98f, U)
                                : FMath::SmoothStep(.15f, 1.f-HoldFraction, P.Landing / LandingSpan);
        const FVector Palm = Pullup ? BothHands() : Body->GetSocketLocation(BallSocket);
        FVector Target(M.Rim(M.TeamOf(I)), M.T.RimHeight);
        // Keep the palm above the cylinder on approach, with downward velocity at release.
        Target.Z += 1.6 * (1. - U);
        if (!Dunk && GoalAge >= 0 && GoalSide == M.TeamOf(I) && Goals.IsValidIndex(GoalSide) && M.BrokenEnd < 0)
        {
            // Carry the grip with the sprung hinge. The ball has already separated.
            auto* Hoop = Goals[GoalSide].Get();
            const auto& Ref = Hoop->GetSkinnedAsset()->GetRefSkeleton();
            const int Hinge = Ref.FindBoneIndex("Rim_Hinge");
            if (Hinge != INDEX_NONE)
            {
                FTransform Bind = FTransform::Identity;
                for (int B=Hinge; B!=INDEX_NONE; B=Ref.GetParentIndex(B))
                    Bind *= Ref.GetRefBonePose()[B];
                const FVector Local = (Bind * Hoop->GetComponentTransform()).InverseTransformPosition(Target*100);
                Target = .01 * Hoop->GetSocketTransform("Rim_Hinge").TransformPosition(Local);
            }
        }
        if (!Dunk && Clip == "Ult_Landslide" && HoldFraction > 0)
            Target.Z -= .45 * FMath::SmoothStep(0.f, HoldFraction, 1 - P.Landing / LandingSpan);
        // D22 recovers the arms immediately after the slam. Ease the last
        // held root offset to zero instead of dragging the body by a free wrist.
        if (Clip=="Dunk_Tomahawk" && !Dunk && P.Landing>0 && !RimApproach[I].IsNearlyZero())
            Body->AddWorldOffset(TomahawkReleaseCm[I]*Grip);
        else
            Body->AddWorldOffset((Target * 100 - Palm) * Grip);
        if (Dunk && Clip=="Dunk_Tomahawk")
            TomahawkReleaseCm[I]=Body->GetComponentLocation()-
                FVector(M.Rim(M.TeamOf(I)),M.T.RimHeight-M.T.Hand+.015)*100;
        if (Dunk) VisualBall = Body->GetSocketLocation(BallSocket) * .01;
    }
    // Align the evaluated catch socket before the backboard safety pass.
    if (FinishingFeed || ReceivingLay || (Dunk && M.Alley.RimFeed()))
    {
        const auto& Feed=!Dunk ? M.LayFeed : M.Alley;
        const double FeedAge=FinishingFeed ? 1. : ReceivingLay ? FeedU : M.Elapsed;
        const double Blend=FMath::SmoothStep(double(Feed.PlantS),double(Feed.Apex),FeedAge);
        const FName Palm=!Dunk ? (P.P.Y>Feed.Hoop.Y ? "ball_socket_r" : "ball_socket_l") :
            (Feed.Grip==1 ? "ball_socket_l" : "ball_socket_r");
        FVector Hand=Body->GetSocketLocation(Palm);
        if (!ReceivingLay && FeedAge>Feed.Apex)
        {
            float Seconds,Weight;
            Feed.Layer(FeedAge,M.AlleyRules.LayerRate,Seconds,Weight);
            Hand=FMath::Lerp(Body->GetSocketLocation(BallSocket),Hand,double(Weight));
        }
        const FVector Correction=(Feed.Reach(FeedAge)*100-Hand)*Blend;
        if (FinishingFeed)
        {
            const auto& Timing=M.MoveTiming(P.MoveClip);
            const double Fade=1.-FMath::SmoothStep(double(FMath::Lerp(Timing.LaneOpenS,Timing.LayTime,.55f)),double(Timing.LayTime),double(P.Lay));
            Body->AddWorldOffset(Correction*Fade);
            VisualBall=FMath::Lerp(VisualBall,Feed.Catch,Fade);
        }
        else Body->AddWorldOffset(Correction);
        if (Dunk && M.AlleyCaught) VisualBall=(Hand+Correction)*.01;
    }
    if (Dunk || P.Landing>0)
    {
        const V2 Hoop=M.Rim(M.TeamOf(I));
        if (Dunk)
        {
            const V2 Start=M.Ultimate && M.Caller!=I ? M.FeedSpot : M.Origin;
            RimApproach[I]=RimPlane::Approach(Start,Hoop);
        }
        const V2 In=RimApproach[I];
        if (!In.IsNearlyZero())
        {
            const V2 Hip=V2(Body->GetSocketLocation("pelvis"))*.01-Hoop;
            const FVector Location=Body->GetComponentLocation();
            const V2 Root=V2(Location)*.01-Hoop;
            auto Fix=RimPlane::Solve(In,V2(Hoop.X<0 ? -1 : 1,0),Hip,Root);
            if (!Dunk)
            {
                const double Weight=FMath::SmoothStep(0.f,.5f,P.Landing/LandingSpan);
                Fix.Degrees*=Weight;
                Fix.Shift*=Weight;
            }
            if (Fix.Degrees!=0 || !Fix.Shift.IsNearlyZero())
            {
                const FQuat Turn(FVector::UpVector,FMath::DegreesToRadians(Fix.Degrees));
                Body->SetWorldLocationAndRotation(FVector((Hoop+Fix.Apply(Root))*100,Location.Z),
                    Turn*Body->GetComponentQuat());
                if (Dunk && (!M.Alley.Valid() || M.AlleyCaught))
                    VisualBall=FVector(Hoop+Fix.Apply(V2(VisualBall)-Hoop),VisualBall.Z);
            }
        }
    }
    else RimApproach[I]=V2::ZeroVector;
    if (Dunk)
    {
        const auto Flight=DunkFlight::Path(M);
        const bool Held=(!M.Alley.Valid() || M.AlleyCaught) &&
            (!M.Ultimate || M.Caller==I || M.Elapsed>=M.Data[M.Caller].UltimateCatchS);
        // Compensate after the authored grip and plane solves. Only the
        // receiver moves during the lob. Leave room for full extension.
        double Highest=Body->GetSocketLocation("head").Z;
        for (FName Bone : {FName("hand_l"),FName("hand_r"),FName("ik_hand_gun"),
            FName("ball_socket_l"),FName("ball_socket_r")})
            Highest=FMath::Max(Highest,Body->GetSocketLocation(Bone).Z);
        double Reference=Held ? VisualBall.Z*100 : Highest;
        if (M.Alley.Valid() && !M.AlleyCaught)
        {
            // Use the same reaching arm on both sides of the catch.
            float Seconds,WeightAtCatch;
            M.Alley.Layer(M.Elapsed,M.AlleyRules.LayerRate,Seconds,WeightAtCatch);
            const FName Socket=M.Alley.Grip==1 ? "ball_socket_l" : "ball_socket_r";
            Reference=FMath::Lerp(Body->GetSocketLocation(BallSocket).Z,
                Body->GetSocketLocation(Socket).Z,double(WeightAtCatch));
        }
        else if (!Held) Reference=VisualBall.Z*100;
        const double Alpha=Flight.Progress(M.Elapsed);
        // A crouched hand can be a metre below nominal reach at plant.
        // Blend over the whole ascent, reaching the exact grip at the
        // vertex without hauling the hips up in the first few frames.
        const double Weight=FMath::SmoothStep(0.,Flight.Vertex(),Alpha);
        const double Aim=M.Alley.RimFeed() ? Reference : Flight.Height(M.Elapsed)*100;
        const double Ceiling=Flight.RimFeed ? DunkFlight::BoardTopM : DunkFlight::DunkCeilingM;
        const double Shift=FMath::Min((Aim-Reference)*Weight,
            Ceiling*100-FMath::Max(Highest,Reference));
        Body->AddWorldOffset(FVector(0,0,Shift));
        if (Held) VisualBall.Z+=Shift*.01;
        if (Clip=="Dunk_Tomahawk") TomahawkReleaseCm[I].Z+=Shift;
    }
#if WITH_EDITOR
    // Read evaluated world sockets after all visual root and grip offsets.
    // The motor velocity can be cleared on X, so retain court coordinates.
    if (Own && M.Harness && !M.Ultimate && (Carry || Dunk) &&
        FParse::Param(FCommandLine::Get(),TEXT("StrideAudit")))
    {
        const FVector L=Body->GetSocketLocation("foot_l"), R=Body->GetSocketLocation("foot_r");
        const FVector LT=Body->GetSocketLocation("ball_l"), RT=Body->GetSocketLocation("ball_r");
        if (LayVisual && P.Lay && OffenseView::DriveTrace(Clip))
        {
            const FVector Palm=Body->GetSocketLocation(P.LayLeft?"ball_socket_l":"ball_socket_r");
            UE_LOG(LogTemp,Display,TEXT("LONG_GRIP seed=%d slot=%d live=%.4f clip=%s bind=%s left=%d frame=%.3f gapCm=%.3f ballCm=%.3f,%.3f,%.3f"),
                int32(M.Audit.Seed),I,M.Live,*Clip.ToString(),*ClipFolder[I],int(P.LayLeft),Position*30,
                FVector::Dist(VisualBall*100,Palm),VisualBall.X*100,VisualBall.Y*100,VisualBall.Z*100);
        }
        const float FinishClock=Dunk ? M.Elapsed : P.Lay;
        double Up=AttackTrack ? Track->Takeoff : -1.;
        if (!AttackTrack && VisualLaunch>=0) Up=VisualLaunch;
        else if (!AttackTrack && (P.Lay || Dunk) && Seq)
            for (const auto& Event:Seq->Notifies)
                if (const auto* LaunchCue=Cast<UCourtMarker>(Event.Notify); LaunchCue && (LaunchCue->Cue=="launch" || LaunchCue->Cue=="takeoff"))
                    Up=Event.GetTime();
        UE_LOG(LogTemp,Display,TEXT("FINISHSTRIDE %d %.6f %s %s %.5f %.5f %.5f %.5f %.5f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),
            I,M.Live,Dunk ? TEXT("dunk") : P.Lay ? TEXT("lay") : P.Hold ? TEXT("hold") : TEXT("drive"),
            *Clip.ToString(),P.P.X,P.P.Y,FinishClock,AttackTrack ? double(FinishClock) : double(Position),Up,
            L.X,L.Y,L.Z,R.X,R.Y,R.Z,LT.X,LT.Y,LT.Z,RT.X,RT.Y,RT.Z);
    }
#endif
    SpringPose(I,Dt);
    const FVector Forward = Body->GetSocketQuaternion("head").RotateVector(HeadLocal[I]);
    if (Key.IsValid())
    {
        const FVector Light = (Key->GetComponentLocation() - Body->GetSocketLocation("spine_05")).GetSafeNormal();
        const float Shadow = 1.f - FMath::SmoothStep(-.55f, .35f, float(Forward | Light));
        for (int Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
        {
            auto *MID = CastChecked<UMaterialInstanceDynamic>(Body->GetMaterial(Slot));
            MID->SetVectorParameterValue("KeyDir", FLinearColor(Light));
            // Fill shadow-facing portraits without changing the venue or blowing out lit faces.
            const bool Face = Body->GetSkeletalMeshAsset()->GetMaterials()[Slot].MaterialSlotName.ToString().Contains(TEXT("_Face"));
            MID->SetVectorParameterValue("KeyColor", Key->GetLightColor()*1.14f +
                FLinearColor(.10f,.12f,.16f) * (Face ? 1.f + 1.8f * Shadow : 1.f));
            MID->SetVectorParameterValue("HairRim", FLinearColor(.10f,.15f,.23f));
            if (Face)
                MID->SetVectorParameterValue("HeadForward", FLinearColor(Forward));
        }
    }
    // Home handles swap in a solo match without recreating the court's components.
    // The bound arc set, not the temporary match size, determines availability.
    if (!Arcs[I][0]) return;
    for (int J = 0; J < 24; J++)
    {
        auto *Arc = Arcs[I][J];
        if (!Arc) continue;
        if (TimingClip || (Own && Super && !Relay && !M.Data[I].UltimateTiming.Clip.IsNone())) { Arc->SetVisibility(false); continue; }
        const bool Launch=M.Ultimate && I==M.Owner && M.Caller>=0;
        const bool Answer=M.StopLeft>0 && I==M.Stopper;
        if(Launch || Answer)
        {
            const auto& Kit=M.Data[Answer?M.Stopper:M.Caller];
            const double T=Answer?1.-M.StopLeft/Kit.CinemaBeatWallS:M.Elapsed/M.Duration;
            const bool Orbit=Kit.UltimatePrimary=="ApexThree";
            const bool Laser=Kit.UltimatePrimary=="SplitLaser" || Kit.UltimatePrimary=="BlindGlassLob";
            const FVector Center=Body->GetSocketLocation("spine_03")*.01;
            const FVector Along((M.Goal-M.Origin).GetSafeNormal(),0);
            auto Vertex=[&](int Sample)
            {
                const double A=Sample*PI/12.+T*PI*2.;
                if(Answer)
                {
                    double Size=.25+1.25*T;
                    return Center+FVector(cos(A),0,sin(A))*Size;
                }
                if(Orbit)
                    return Center+FVector(cos(A),sin(A),.39*sin(A+T*PI))*(.72+.44*T);
                if(Laser)
                    return VisualBall-Along*(.04*Sample)+FVector(0,.19*cos(A*2),.19*sin(A*2));
                const double H=Sample/24.;
                return Center-Along*(.3+1.2*H)+FVector(0,.42*cos(A*2),.53*sin(A*2));
            };
            FVector V0=Vertex(J), V1=Vertex(J+1);
            Arc->SetVisibility(T<.95 && (Orbit || Laser || J%4!=0));
            Arc->SetWorldLocationAndRotation((V0+V1)*50,(V1-V0).Rotation());
            Arc->SetWorldScale3D(FVector((V1-V0).Size(),.023,.023));
            continue;
        }
        // These meshes belong to Ultimate launches and counters only.
        Arc->SetVisibility(false);
    }
}

void ACourtHUD::Pose(float Dt)
{
#if WITH_EDITOR
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("HandsAudit")))
    {
        FString Positions;
        for (int I:M.Players())
        {
            const auto& A=M.A[I];
            Positions+=FString::Printf(TEXT(" %.17g %.17g %.17g %.17g"),A.P.X,A.P.Y,A.Velocity.X,A.Velocity.Y);
        }
        UE_LOG(LogTemp,Display,TEXT("HANDS_STATE %d %d %d %d %d%s"),Regulation.Frame,M.Score[0],M.Score[1],
            M.Owner,int(M.Phase),*Positions);
    }
#endif
    if (!StealPulse::Active(M)) StealPulse::Hide(Suction);
    if (M.LegendaryFrozen())
    {
        // Frozen presentations hold the last evaluated mesh on screen.
        if (FParse::Param(FCommandLine::Get(),TEXT("ArmAudit")))
            for (int I=0;I<M.PlayerCount();++I)
                ArmAudit[I].Sample(Players[I].Get(),M,I,Dt,Playing[I],NAME_None);
        return;
    }

    static const bool EnableHands=!FParse::Param(FCommandLine::Get(),TEXT("NoOffBallHands"));
    if (EnableHands) HandsLayer.Update(M);
    static const bool EnablePair=!FParse::Param(FCommandLine::Get(),TEXT("NoPaintPair")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("OldStride"));
    if (EnablePair)
    {
        PaintPair.Update(M);
        if (PaintPair.Attack.Alpha>0)
        {
            // Both meshes and sequences must be ready on the same frame.
            for (int Slot:{PaintPair.H,PaintPair.D})
            {
                auto& Take=Slot==PaintPair.H ? PaintPair.Attack : PaintPair.Guard;
                const FString Path=ClipFolder[Slot]/Take.Clip.ToString();
                const FName PairClipKey(*Path);
                if (!Clips.Contains(PairClipKey))
                    Clips.Add(PairClipKey,LoadObject<UAnimSequence>(nullptr,*(Path+TEXT(".")+Take.Clip.ToString())));
                Take.Sequence=Clips.FindRef(PairClipKey).Get();
                if (!Take.Sequence || !Players[Slot] || !Cast<URimStride>(Players[Slot]->GetPostProcessInstance()))
                { PaintPair.Attack.Alpha=PaintPair.Guard.Alpha=0; break; }
            }
        }
    }
    AnimateGoal(Dt);
    const FVector PreviousBall=VisualBall;
    const double LastZ = VisualBall.Z;
    VisualBall = FVector(M.Ball, M.Z);
    for (int I = 0; I < M.PlayerCount(); I++)
    {
        Animate(I, Dt);
        auto &P = M.A[I];
        auto *Mesh = Players[I].Get();
        if (M.Owner == I && M.Phase == EPlay::Carry && P.Lay && P.Finish==EFinish::Putback)
        {
            const FVector To = Mesh->GetSocketLocation(P.Left ? "ball_socket_l" : "ball_socket_r") * .01;
            VisualBall=To;
        }
    }
    if (M.PosterLocked && M.PosterVariant>=0)
    {
        // Both meshes have evaluated. Warp the selected bind pair at the marked thigh target.
        auto* Attack=Players[M.PosterDunker].Get();
        auto* Block=Players[M.PosterDefender].Get();
        // Posterizers_v1 body_target_cm is 15 cm forward and 5 below the joint.
        // Source -Y maps to component +Y on both imported binds.
        const FVector Target=Attack->GetSocketLocation(M.PosterVariant==3?"thigh_l":"thigh_r")
            + Attack->GetComponentQuat().RotateVector(FVector(0,15,-5));
        const FVector Palm=Block->GetSocketLocation("ball_socket_r");
        const float Grip=1-FMath::SmoothStep(0.f,.85f,M.PosterProgress());
        Block->AddWorldOffset((Target-Palm)*Grip);
    }
    PossessionFlash = FMath::Max(0.f, PossessionFlash - Dt);
    for (float &Time : Impact)
        Time = FMath::Max(0.f, Time - Dt);
    if (PossessionFlash)
    {
        BallTrail.Add(VisualBall);
        if (BallTrail.Num() > 7)
            BallTrail.RemoveAt(0);
    }
    auto Hand=[&](int I,bool Left=false){return Players[I]->GetSocketLocation(Left?"ball_socket_l":"ball_socket_r")*.01;};
    if(M.StopLeft)
    {
        const auto& D=M.Data[M.Stopper];
        float U=1-M.StopLeft/D.CinemaBeatWallS;
        FVector Palm=Hand(M.Stopper);
        if (StealPulse::Active(M))
            StealPulse::Present(Suction,M,Palm,FLinearColor(RingTheme.TeamPalette(M.TeamOf(M.Stopper))));
        VisualBall=FMath::Lerp(FVector(M.StopBall,M.StopZ),Palm,FMath::SmoothStep(0.f,.53f,U));
        if(D.UltimatePrimary=="LaneCutOutlet" && U>.6f)
            VisualBall=FMath::Lerp(Palm,Hand(M.Owner),(U-.6f)/.4f);
        if(D.UltimatePrimary=="GateSwat" && U>.55f)
            VisualBall=FMath::Lerp(Palm,FVector(Palm.X,Palm.Y>0?10:-10,4),(U-.55f)/.45f);
    }
    if(M.Ultimate && M.Caller>=0)
    {
        auto& D=M.Data[M.Caller];
        float At=M.Elapsed;
        if(M.Phase==EPlay::Dunk && (D.UltimatePrimary=="PartnerMonsterDunk" || M.Caller!=M.Owner) && At<D.UltimateCatchS)
        {
            FVector Feed=Hand(M.IsTeammate(M.Caller,M.RelayReceiver) ? M.RelayReceiver : M.Teammates(M.Caller)[0]);
            if(D.UltimatePrimary=="PartnerMonsterDunk")
            {
                float F=(At-D.UltimateRelayS)/(D.UltimateCatchS-D.UltimateRelayS);
                VisualBall=F<0?FMath::Lerp(FVector(M.Origin,2),Feed,At/D.UltimateRelayS):
                    DunkFlight::Relay(Feed,Hand(M.Owner),F);
            }
            else if(D.UltimatePrimary=="BlindGlassLob")
            {
                FVector Corner(M.Goal+V2(M.Team?-.39:.39,0),3.78);
                float F=At/D.UltimateGlassS;
                VisualBall=F<1?DunkFlight::Relay(FVector(M.Origin,1.7),Corner,F):
                    FMath::Lerp(Corner,Feed,(At-D.UltimateGlassS)/(D.UltimateCatchS-D.UltimateGlassS));
            }
            else VisualBall=FMath::Lerp(FVector(M.Origin,1.6),Feed,At/D.UltimateCatchS);
        }
    }
    if(auto* Echo=Arena->FindComponentByClass<UCourtEcho>()) Echo->Present(M,Players,ClipFolder);
    if (M.Phase==EPlay::Dunk && M.Ultimate)
        VisualBall.Z=FMath::Min(VisualBall.Z,DunkFlight::DunkCeilingM);
    if (Dt > 0 && !M.Paused && FMath::Abs(VisualBall.Z - LastZ) > .0001) Descending = VisualBall.Z < LastZ;
    const bool Swatted=M.Swat.Active(M);
    const float Squash=Swatted ? 1-FMath::SmoothStep(0.f,.065f,M.Elapsed) : 0.f;
    if (Swatted) VisualBall=M.Swat.Counter ? M.Swat.Point : FVector(M.Ball,M.Z);
    Ball->SetWorldScale3D(FVector(1+.045*Squash,1+.045*Squash,1-.085*Squash)*.27);
    // Resolve the grip after post-process IK and every other ball override.
    // On release retain the sampled offset briefly, never tracking a moving
    // wrist once the shared arc owns the flight.
    using AbilityGrip::EHand;
    const EHand ShotHand=Swatted ? EHand::None : AbilityGrip::Hand(M);
    if (ShotHand!=EHand::None)
    {
        const auto* Shooter=Players[M.Owner].Get();
        const FVector R=Shooter->GetSocketLocation("ball_socket_r");
        const FVector L=Shooter->GetSocketLocation("ball_socket_l");
        const bool Helper=ShotHand==EHand::Helper;
        const FVector Guide=Helper ? VisualBall*100 : FVector::ZeroVector;
        const bool Left=Helper ? FVector::DistSquared(Guide,L)<FVector::DistSquared(Guide,R) : ShotHand==EHand::Left;
        const FVector Palm=Left ? L : R;
        const FVector Wrist=Shooter->GetSocketLocation(Left ? "hand_l" : "hand_r");
        VisualBall=AbilityGrip::Center(Palm,Helper ? Guide : Palm+(Palm-Wrist))*.01;
        GripOwner=M.Owner;
        GripReleaseAge=-1;
    }
    else if (!Swatted && M.Phase==EPlay::Shot && GripOwner==M.Owner && M.IsPlayer(M.Owner))
    {
        if (GripReleaseAge<0)
        {
            GripReleaseAge=0;
            FVector Released=PreviousBall;
            if (!M.Ultimate && !M.ReleasedSkill.IsNone() && Playing[M.Owner]==M.ReleasedSkill)
            {
                const auto* Shooter=Players[M.Owner].Get();
                const FVector Palm=Shooter->GetSocketLocation("ball_socket_r");
                Released=AbilityGrip::Center(Palm,Palm+(Palm-Shooter->GetSocketLocation("hand_r")))*.01;
            }
            GripReleaseOffset=Released-VisualBall;
        }
        VisualBall+=GripReleaseOffset*(1-FMath::SmoothStep(0.f,.10f,GripReleaseAge));
        GripReleaseAge+=Dt;
        if (GripReleaseAge>=.10f) GripOwner=INDEX_NONE;
    }
    else GripOwner=INDEX_NONE;
#if WITH_EDITOR
    if (M.IsPlayer(M.Owner) && FParse::Param(FCommandLine::Get(),TEXT("AbilityGripProof")))
    {
        const auto* Shooter=Players[M.Owner].Get();
        const double R=FVector::Dist(VisualBall*100,Shooter->GetSocketLocation("ball_socket_r"));
        const double L=FVector::Dist(VisualBall*100,Shooter->GetSocketLocation("ball_socket_l"));
        UE_LOG(LogTemp,Display,TEXT("GRIP14 frame=%d hero=%s clip=%s held=%d phase=%d age=%.5f right=%.3f left=%.3f gap=%.3f arc=%.3f"),
            Regulation.Frame,*M.Data[M.Owner].Id.ToString(),*Playing[M.Owner].ToString(),int(ShotHand),int(M.Phase),M.Elapsed,
            R,L,FMath::Min(FMath::Abs(R-CarryBounce::RadiusCm),FMath::Abs(L-CarryBounce::RadiusCm)),
            100*FVector::Dist(VisualBall,FVector(M.Ball,M.Z)));
    }
#endif
    Ball->SetWorldLocation(VisualBall * 100);
    if (!PressureMeshes.IsEmpty())
        TakeoffRipple::Present(PressureMeshes,M,VisualBall,FLinearColor(RingTheme.TeamPalette(M.Team)),
            OrbitalSwish,SwishPoint);
#if WITH_EDITOR
    if (PaintPair.Attack.Alpha>0 && FParse::Param(FCommandLine::Get(),TEXT("StrideAudit")))
    {
        const auto* HMesh=Players[PaintPair.H].Get();
        const auto* DMesh=Players[PaintPair.D].Get();
        for (int Slot:{PaintPair.H,PaintPair.D})
        {
            const auto* Mesh=Players[Slot].Get();
            const FVector FL=Mesh->GetSocketLocation("foot_l"), FR=Mesh->GetSocketLocation("foot_r");
            const FVector TL=Mesh->GetSocketLocation("ball_l"), TR=Mesh->GetSocketLocation("ball_r");
            UE_LOG(LogTemp,Display,TEXT("PAIR_FEET %d %.6f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),
                Slot,M.Live,FL.X,FL.Y,FL.Z,FR.X,FR.Y,FR.Z,TL.X,TL.Y,TL.Z,TR.X,TR.Y,TR.Z);
        }
        FVector HP,DP;
        FMath::SegmentDistToSegmentSafe(HMesh->GetSocketLocation("pelvis"),HMesh->GetSocketLocation("spine_05"),
            DMesh->GetSocketLocation("pelvis"),DMesh->GetSocketLocation("spine_05"),HP,DP);
        const double Grip=FMath::Min(FVector::Dist(VisualBall*100,HMesh->GetSocketLocation("ball_socket_l")),
            FVector::Dist(VisualBall*100,HMesh->GetSocketLocation("ball_socket_r")));
        UE_LOG(LogTemp,Display,TEXT("PAINT_PAIR live=%.6f h=%d d=%d a=%s b=%s frame=%.3f alpha=%.4f torsoCm=%.3f gripCm=%.3f zCm=%.3f held=%d"),
            M.Live,PaintPair.H,PaintPair.D,*PaintPair.Attack.Clip.ToString(),*PaintPair.Guard.Clip.ToString(),
            PaintPair.Attack.Frame,PaintPair.Attack.Alpha,FVector::Dist(HP,DP),Grip,VisualBall.Z*100,
            int(M.A[PaintPair.H].Lay>0 && URimStride::LayGripWeight(Players[PaintPair.H].Get())>=.99f));
    }
#endif
#if WITH_EDITOR
    if (Swatted && M.Elapsed==0 && M.HoldFrame==M.T.ImpactHold)
    {
        const FVector BlockPalm=Players[M.Swat.Player]->GetSocketLocation(M.Swat.Left?"ball_socket_l":"ball_socket_r");
        const double GapCm=FVector::Distance(BlockPalm,Ball->GetComponentLocation());
        UE_LOG(LogTemp,Display,TEXT("BLOCK RESOLVE player=%d palmGapCm=%.4f"),M.Swat.Player,GapCm);
        ensureMsgf(GapCm<=8.,TEXT("Resolved block missed the ball by %.3f cm"),GapCm);
    }
#endif
    // Resolve the normal camera every frame, including during the close-up.
    if (CourtView.Highlight.Visible && !CourtView.IsBehindPlay())
        Cam->GetCameraComponent()->SetFieldOfView(FovDeg);
    TrackCamera(Dt);
    ApplyDunkHighlight(Dt);
}

void ACourtHUD::TrackCamera(float Dt)
{
    CastChecked<UCourtCameraComponent>(Cam->GetCameraComponent())->CourtNearCm=-1;
#if WITH_EDITOR
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("HandsProof")))
    {
        int A=0,B=0;
        float Angle=0;
        FParse::Value(FCommandLine::Get(),TEXT("HandsA="),A);
        FParse::Value(FCommandLine::Get(),TEXT("HandsB="),B);
        FParse::Value(FCommandLine::Get(),TEXT("HandsYaw="),Angle);
        if (M.IsPlayer(A) && M.IsPlayer(B))
        {
            const FVector Aim((M.A[A].P+M.A[B].P)*50,113);
            const FVector Eye=Aim+FVector(390,0,56).RotateAngleAxis(Angle,FVector::UpVector);
            Cam->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(52);
            return;
        }
    }
    if (M.Harness && (FParse::Param(FCommandLine::Get(),TEXT("DribbleClose")) || FParse::Param(FCommandLine::Get(),TEXT("DribbleFollow"))))
    {
        // Fixed side view for QA. Keep the airborne handoff and cylinder
        // in frame without tracking the sudden change of grip.
        if (FParse::Param(FCommandLine::Get(),TEXT("TalaFlight")) ||
            FParse::Param(FCommandLine::Get(),TEXT("SignatureFinish")))
        {
            const FVector FlightAim(M.Rim(0)*100-V2(100,0),345);
            const FVector Tripod=FlightAim+FVector(180,735,12);
            Cam->SetActorLocationAndRotation(Tripod,(FlightAim-Tripod).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(52);
            return;
        }
        // Keep the entire containment lane and both pairs of feet in shot.
        const bool GuardDrill=FParse::Param(FCommandLine::Get(),TEXT("LockdownProof"));
        const bool WalkDrill=FParse::Param(FCommandLine::Get(),TEXT("WalkProof"));
        const bool LayDrill=((Seed>=1500 && Seed<=1556) || Seed==154 || Seed==174) && FParse::Param(FCommandLine::Get(),TEXT("GatherProof"));
        const FVector Aim=LayDrill ? FVector((M.A[0].P+M.Rim(0))*50,145) : WalkDrill ? FVector((M.A[0].P+M.A[1].P)*50,94) :
            FVector(M.A[M.Owner].P*100,GuardDrill?88:102);
        // Read stance width and both palms without the pressure defender
        // crossing the lens between takes.
        const bool CarryReel=FParse::Param(FCommandLine::Get(),TEXT("SignatureProof")) &&
            (FParse::Param(FCommandLine::Get(),TEXT("CarryStudyProof")) || FParse::Param(FCommandLine::Get(),TEXT("DribbleClose")));
        const FVector Eye=Aim+(CarryReel ? FVector(505,-40,50) : LayDrill ? FVector(-465,Seed%10<3 ? -492 : 492,175) : WalkDrill ? FVector(-130,615,102) : GuardDrill ? FVector(104,636,174) : FVector(245,395,49));
        Cam->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(53);
        return;
    }
#endif
    if (Showcase && ReviewIndex >= 1 && ReviewIndex != 2)
    {
        auto Frame = [&](FVector Eye, FVector Target, float Lens) {
            Cam->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(Lens);
        };
        switch (ReviewIndex)
        {
        case 1: Frame({670, 680, 215}, {948, 30, 287}, 48); break;
        case 3: Frame({541, 312, 102}, {530, 130, 134}, 54); break;
        case 4: Frame({718, 522, 160}, {888, 36, 100}, 46); break;
        case 5: Frame({-620, 1810, 920}, {0, 0, 195}, 83); break;
        }
        return;
    }
    if (CourtView.IsBehindPlay())
    {
        TrackBehindPlay(Dt);
        return;
    }
    CourtView.Basis.Yaw=-90;
    if (Showcase || Dt<=0)
    {
        for (auto& Goal:Goals) Goal->SetHiddenInGame(false);
        Cam->GetCameraComponent()->SetFieldOfView(FovDeg);
    }
    // Only simulation roots and free ball XY drive the rail. No sockets, dribble offsets or jump height.
    const bool Attached = M.Phase == EPlay::Carry || M.Phase == EPlay::Tell || M.Phase == EPlay::Dunk;
    const V2 Ground = Attached ? M.A[M.Owner].P : M.Ball;
    const V2 Rim = M.Rim(M.Team);
    V2 Aim(Ground.X + FMath::Clamp((Rim.X - Ground.X) * .18, -1.35, 1.35), Ground.Y * .55);
    if (M.Phase == EPlay::Shot || M.Phase == EPlay::Dunk)
    {
        // Lead the rail by flight progress only. Retain space for the near touchline.
        const double Lead = .58 * FMath::SmoothStep(0.f, .55f, M.Elapsed / M.Duration);
        Aim.X += FMath::Clamp((M.Goal.X - Aim.X) * Lead, -3.2, 3.2);
        Aim.Y = FMath::Lerp(Ground.Y * .72, M.Goal.Y * .55, Lead);
    }
    if (M.Resetting)
    {
        double Blend=FMath::SmoothStep(0.f,M.ResetS,M.ResetAge);
        Aim.X=FMath::Lerp(Ground.X,Aim.X,Blend);
    }
    if (Dt <= 0)
    {
        Focus = FollowTarget = FilteredGround = Aim;
        CameraVelocity = {};
    }
    else
    {
        FilteredGround += (Aim - FilteredGround) * (1. - FMath::Exp(-Dt / FMath::Max(.01f, GroundFilterS)));
        const V2 Offset = FilteredGround - FollowTarget;
        FollowTarget += Offset - Offset.GetClampedToMaxSize(DeadZoneM);
        // Closed form critical damping (omega in radians/sec).
        const double W = 1.25 / FMath::Max(.05f, DampingS);
        const double Decay = FMath::Exp(-W * Dt);
        const V2 X = Focus - FollowTarget;
        const V2 Temp = (CameraVelocity + X * W) * Dt;
        Focus = FollowTarget + (X + Temp) * Decay;
        CameraVelocity = (CameraVelocity - Temp * W) * Decay;
    }
    const double Distance = (HeightM - 1.15) / FMath::Tan(FMath::DegreesToRadians(PitchDeg));
    const FVector Eye = AirCameraEye(FVector(Focus.X, Focus.Y + Distance, HeightM), Dt);
    Cam->SetActorLocationAndRotation(Eye * 100,
                                    FRotator(-PitchDeg, -90, 0));
    if(GoalAge>=0)
        CameraOffset=FMath::Max(CameraOffset,FVector::Distance(Cam->GetActorLocation(),Eye*100));
    if (TraceCamera)
        UE_LOG(LogTemp, Display, TEXT("CAM t=%.5f dt=%.6f aim=%.6f,%.6f xy=%.8f,%.8f height=%.3f"),
               M.Live, Dt, Aim.X, Aim.Y, Eye.X, Eye.Y, Eye.Z);
}
