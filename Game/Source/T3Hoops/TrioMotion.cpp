#include "TrioMotion.h"
#include "Match.h"
#include "Scouting.h"

namespace TrioMotion
{
const FName Set("Trio_ScreenSet"), Roll("Trio_ScreenRoll"), Pop("Trio_ScreenPop");
const FName Over("Trio_FightOver"), Under("Trio_GoUnder"), Bump("Trio_ScreenBump");
const FName Box("Trio_BoxOut"), Pinned("Trio_BoxPinned"), Spin("Trio_BoxSpinOff");
const FName Help("Trio_HelpStunt"), Rotate("Trio_RotateSlide"), Close("Trio_Closeout");
const FName Cut("Trio_VCut"), Back("Trio_Backdoor"), Jog("Trio_RelocateJog");

FName RouteClip(ERoute Route)
{
    switch (Route)
    {
    case ERoute::Set: return Set;
    case ERoute::Roll: return Roll;
    case ERoute::Pop: return Pop;
    case ERoute::Help: return Help;
    case ERoute::Recover: return Rotate;
    case ERoute::Closeout: return Close;
    case ERoute::Flash: return Cut;
    case ERoute::Backdoor: return Back;
    case ERoute::Space: case ERoute::Approach: case ERoute::Outlet: return Jog;
    default: return NAME_None;
    }
}

}


bool FTrioMotion::Enabled(const FMatch& M)
{
    return !M.T.Trio.IsEmpty();
}

uint8 FTrioTiming::PlantMaskAt(float Seconds,bool Mirror) const
{
    // Two rounded Live timestamps around the horn can differ by nearly
    // 0.00046 frames from the exact elapsed time. Keep inclusive plant
    // endpoints without pulling the adjacent half-frame into the span.
    constexpr float KeyTolerance=.001f;
    const float Frame=Seconds*Hz;
    if (!FMath::IsFinite(Frame) || Frame<0 || Frame>Plants.Num()-1+KeyTolerance) return 0;
    const int A=FMath::FloorToInt(Frame+KeyTolerance);
    const int B=FMath::CeilToInt(Frame-KeyTolerance);
    const uint8 Mask=Plants[A]&Plants[B];
    return Mirror ? ((Mask&1)<<1)|(Mask>>1) : Mask;
}

bool FTrioMotion::Available(int Slot) const
{
    if (!Match.IsPlayer(Slot) || Match.Phase==EPlay::Inbound || Match.Phase==EPlay::Final ||
        Match.Ultimate || Match.PosterLocked || Slot==Match.Owner ||
        (Match.Phase==EPlay::Pass && Slot==Match.PassReceiver)) return false;
    const auto& P=Match.A[Slot];
    // The impact itself owns this lock. Keep its paired cue available during recovery.
    if (P.Bowl.ScreenLeft>0 && P.Stun && P.Bowl.ScreenResult==EScreenResult::Caught) return true;
    return P.Free() && !P.Passing && !P.Stun && !P.Whiff && !P.Landing && !P.PoseTime && !P.Slide;
}

FTrioMotion::FCue FTrioMotion::RequestRoute(int Slot) const
{
    FCue Cue;
    if (Available(Slot))
    {
        Cue.Possession=Match.Id;
        Cue.Actor=Slot;
        const auto& P=Match.A[Slot];
        Cue.Forward=P.Face.GetSafeNormal();
        if (Cue.Forward.IsNearlyZero()) Cue.Forward=P.Velocity.GetSafeNormal();
        if (P.Route==ERoute::Recover) Cue.Mirror=(Cue.Forward^P.Velocity)>0;
    }
    return Cue;
}

FTrioMotion::FCue FTrioMotion::RequestScreen(int Screener,int Target,EScreen Response) const
{
    if (!Available(Screener) || !Available(Target) || Match.TeamOf(Screener)==Match.TeamOf(Target) ||
        Match.A[Screener].Route!=ERoute::Set || (Response==EScreen::Impact && !Match.ScreenHit)) return {};
    auto Cue=RequestRoute(Screener);
    Cue.Target=Target;
    Cue.Forward=(Match.A[Target].P-Match.A[Screener].P).GetSafeNormal();
    if (Cue.Forward.IsNearlyZero()) return {};
    Cue.Mirror=(-Cue.Forward^Match.A[Target].Velocity)>0;
    switch (Response)
    {
    case EScreen::Set: Cue.Action=EAction::Screen; break;
    case EScreen::Over: Cue.Action=EAction::Over; break;
    case EScreen::Under: Cue.Action=EAction::Under; break;
    case EScreen::Impact: Cue.Action=EAction::Impact; break;
    }
    return Cue;
}

FTrioMotion::FCue FTrioMotion::RequestBoxOut(int Inside,int Rival) const
{
    if (!Available(Inside) || !Available(Rival) || Match.TeamOf(Inside)==Match.TeamOf(Rival) ||
        !Match.A[Inside].Sealed || Match.A[Inside].Rival!=Rival ||
        (Match.Phase!=EPlay::Shot && Match.Phase!=EPlay::Dunk)) return {};
    auto Cue=RequestRoute(Inside);
    Cue.Target=Rival;
    Cue.Action=EAction::Seal;
    Cue.Forward=(Match.Rim(Match.Team)-Match.A[Inside].P).GetSafeNormal();
    return Cue;
}

bool FTrioMotion::ContinueSpinOff(int Slot,const FCue& Cue,float AgeS) const
{
    if (Cue.Action!=EAction::SpinOff || Match.TeamSize!=3 || Slot!=Cue.Target ||
        Cue.Possession!=Match.Id || Cue.Interrupted || !Available(Slot) || !Match.IsPlayer(Cue.Actor) ||
        (Match.Phase!=EPlay::Shot && Match.Phase!=EPlay::Dunk)) return false;
    const auto& Inside=Match.A[Cue.Actor];
    if (Inside.Sealed || Inside.Rival!=Slot || Match.A[Slot].Sealed) return false;
    const auto* Timing=Profiles.Find(TrioMotion::Spin);
    return Timing && AgeS>=0 && Timing->ContactS+AgeS<Timing->RecoverS();
}

FTrioMotion::FPose FTrioMotion::Sample(int Slot,ERoute Route,const FCue& Cue,float AgeS,bool ForwardRig) const
{
    using namespace TrioMotion;
    if (Cue.Interrupted || Cue.Possession!=Match.Id || !Available(Slot) ||
        !FMath::IsFinite(AgeS) || AgeS<0 || !FMath::IsFinite(Cue.ExitS) ||
        (Slot!=Cue.Actor && Slot!=Cue.Target)) return {};

    const bool Primary=Slot==Cue.Actor;
    const bool Board=Cue.Action==EAction::Seal || Cue.Action==EAction::SpinOff;
    bool Brace=false;
    FName Clip;
    V2 Axis=Cue.Forward;
    if (Cue.Action==EAction::Route)
    {
        if (!Primary || (Route!=Match.A[Slot].Route && Cue.ExitS<0)) return {};
        Clip=RouteClip(Route);
        Brace=Clip==Set;
    }
    else if (Cue.Action==EAction::SpinOff)
    {
        if (!ContinueSpinOff(Slot,Cue,AgeS)) return {};
        Clip=Spin;
    }
    else if (!Primary && Cue.Action==EAction::Impact)
    {
        // The defender owns the reaction once hit. A legal roll, switch or
        // pass to the screener must not erase it on the following frame.
        if (!Match.IsPlayer(Cue.Actor) || Match.TeamOf(Cue.Actor)==Match.TeamOf(Slot)) return {};
        Axis=-Axis;
        Clip=Bump;
    }
    else
    {
        if (!Available(Cue.Actor) || !Available(Cue.Target)) return {};
        const auto& Leader=Match.A[Cue.Actor];
        if (Cue.Action==EAction::Seal)
        {
            if (!Leader.Sealed || Leader.Rival!=Cue.Target ||
                (Match.Phase!=EPlay::Shot && Match.Phase!=EPlay::Dunk)) return {};
            Clip=Primary ? Box : Pinned;
            Brace=true;
        }
        else
        {
            if (Leader.Route!=ERoute::Set) return {};
            if (Primary) { Clip=Set; Brace=true; }
            else
            {
                Axis=-Axis;
                if (Cue.Action==EAction::Over) Clip=Over;
                else if (Cue.Action==EAction::Under) Clip=Under;
                else return {}; // An ordinary pick never implies a collision.
            }
        }
    }
    const auto* Timing=Profiles.Find(Clip);
    if (!Timing || !Match.T.MoveTiming.Contains(Clip)) return {};
    const auto& Track=Match.MoveTiming(Clip);
    const float End=Timing->RecoverS();
    if (End<=0 || Track.DurationS<=0 || Track.Root.Num()!=Timing->Plants.Num()) return {};

    // Late entries start on the confirmed contact frame. A clean navigation
    // request plays the full approach, aligning both cues on a common clock.
    const bool Hit=Board || Cue.Action==EAction::Impact;
    const float Start=Hit ? Timing->ContactS : 0;
    float At=Start+AgeS;
    if (Cue.Action==EAction::Over || Cue.Action==EAction::Under)
    {
        const auto* Other=Profiles.Find(Primary ? (Cue.Action==EAction::Over ? Over : Under) : Set);
        if (!Other) return {};
        At=FMath::Max(0.f,AgeS-FMath::Max(Other->ContactS-Timing->ContactS,0.f));
    }
    V2 Offset{};
    if (Timing->Loop)
    {
        const double Length=Track.Root.Last().Size();
        if (Length<=UE_SMALL_NUMBER || !FMath::IsFinite(Cue.DistanceM) || Cue.DistanceM<0 ||
            Match.A[Slot].Velocity.IsNearlyZero()) return {};
        const double Cycles=Cue.DistanceM/Length;
        Offset=Track.Root.Last()*FMath::FloorToDouble(Cycles);
        At=float(FMath::Frac(Cycles))*End;
    }
    else if (Brace)
    {
        At=FMath::Min(At,Timing->HoldS);
        if (Cue.ExitS>=0) At=Timing->ReleaseS+Cue.ExitS;
    }
    if (At>=End) return {};
    FPose Pose;
    Pose.Clip=Clip;
    Pose.ForwardRig=ForwardRig;
    Pose.Forward=Axis;
    Pose.NormalizedTime=At/End;
    Pose.Blend=FMath::SmoothStep(0.f,Timing->BlendInS,Timing->Loop ? AgeS : At);
    if (Timing->Loop)
    {
        const auto Velocity=Match.A[Slot].Velocity;
        const float Pace=Velocity.Size()*End/Track.Root.Last().Size();
        Pose.Blend*=FMath::SmoothStep(0.f,.5f,Pace)*(1-FMath::SmoothStep(1.f,1.5f,Pace));
        if (Pose.Blend<=0 && AgeS>0) return {};
        Pose.Forward=Velocity.GetSafeNormal();
    }
    if (!Timing->Loop) Pose.Blend*=FMath::SmoothStep(0.f,Timing->BlendOutS,End-At);
    if (!Brace && Cue.ExitS>=0)
    {
        if (Cue.ExitS>=Timing->BlendOutS) return {};
        Pose.Blend*=1-FMath::SmoothStep(0.f,Timing->BlendOutS,Cue.ExitS);
    }

    Pose.PlantMask=Timing->PlantMaskAt(At,Cue.Mirror);
    const V2 Root=Offset+Track.Travel(Pose.NormalizedTime*Track.DurationS)-
                  Track.Travel(Start/End*Track.DurationS);
    Pose.Mirror=Cue.Mirror;
    Pose.RootM=Axis*Root.Y+HoopsAI::Across(Axis)*(Cue.Mirror ? -Root.X : Root.X);
    return Pose;
}

FTrioMotion::FPose FTrioMotion::Sample(int Slot,FPlayback& Playback) const
{
    using namespace TrioMotion;
    if (!Enabled(Match) || !Available(Slot))
    {
        Playback={};
        return {};
    }
    const auto& Published=Match.Audit.TrioMotion.Slots[Slot];
    const auto& Cue=Published.Cue;
    if (Cue.Interrupted || Cue.Possession!=Match.Id || Match.Live<Published.Started)
    {
        Playback={};
        return {};
    }
    if (Playback.Slot!=Slot || Playback.Possession!=Match.Id || Playback.LastTime>Match.Live)
    {
        Playback={};
        Playback.Slot=Slot;
        Playback.Possession=Match.Id;
    }
    Playback.LastTime=Match.Live;
    const bool Rig=Match.A[Slot].ForwardRig;
    if (Cue.Action==EAction::Impact && Slot==Cue.Target)
    {
        Playback.Impact=Cue;
        Playback.ImpactAt=Published.Started;
    }
    else if (Cue.Action!=EAction::Route)
        Playback.Impact={}; // another paired event takes precedence

    if (Playback.Impact.Target==Slot)
    {
        const auto Hit=Sample(Slot,Published.Route,Playback.Impact,Match.Live-Playback.ImpactAt,Rig);
        if (!Hit.Clip.IsNone())
        {
            Playback.LastClip=Hit.Clip;
            Playback.LastPlants=0;
            return Hit;
        }
        Playback.Impact={};
    }

    auto Pose=Sample(Slot,Published.Route,Cue,Match.Live-Published.Started,Rig);
    if (Cue.Action==EAction::Route && !Pose.Clip.IsNone())
    {
        // If the live runner departs the cut or stunt, blend back to stride
        // before the trailing foot could pull the body off the simulated path.
        if (Playback.ReleasedAt==Published.Started) return {};
        for (int Foot=0;Foot<2;++Foot)
        {
            if (!Pose.Planted(Foot)) continue;
            const V2 Center=Match.A[Slot].P;
            if (Playback.LastClip!=Pose.Clip || !(Playback.LastPlants&(1<<Foot)))
                Playback.Touchdown[Foot]=Center;
            const float Travel=V2::Distance(Center,Playback.Touchdown[Foot]);
            // Leave the longest authored single support intact (under 0.70 m).
            Pose.Blend*=1-FMath::SmoothStep(.70f,.90f,Travel);
            if (Travel>=.90f)
            {
                Playback.ReleasedAt=Published.Started;
                Playback.JoinedAt=-1.f;
                Playback.LastClip=NAME_None;
                Playback.LastPlants=0;
                return {};
            }
        }
    }
    Playback.LastPlants=Pose.PlantMask;
    if (Pose.Clip!=Playback.LastClip)
    {
        // Both exits share the planted screen pose at frame zero. A slip
        // without a previous set still uses the normal stride blend.
        const bool Join=Playback.LastClip==Set && (Pose.Clip==Roll || Pose.Clip==Pop);
        Playback.JoinedAt=Join ? Published.Started : -1.f;
    }
    if (!Pose.Clip.IsNone() && Playback.JoinedAt>=0 && Playback.JoinedAt==Published.Started && Cue.ExitS<0 &&
        Match.Live-Published.Started<Profiles.FindChecked(Pose.Clip).BlendInS)
        Pose.Blend=1;
    Playback.LastClip=Pose.Clip;
    return Pose;
}
