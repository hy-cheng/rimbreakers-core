#pragma once
#include "Match.h"

namespace OffenseView
{
inline FString Sequence(const FMatch& M,const FString& Folder,FName Clip)
{
    return (HandleRhythm::Find(Clip)==UE_ARRAY_COUNT(HandleRhythm::Takes)-1 || Clip=="OB_DoubleCross_L" || Clip=="OB_DoubleCross_R" || !M.MoveTiming(Clip).Root.IsEmpty() || M.T.HandleBranches.Contains(Clip) || M.T.StepBacks.Contains(Clip) || M.T.DefenderReads.Profiles.Contains(Clip)) ? Folder / TEXT("TimingV2") / Clip.ToString() : Folder / Clip.ToString();
}
inline bool Shot(FName Clip)
{
    return Clip=="OB_Catch_Shoot" || Clip=="OB_Pull_Up" || Clip=="OB_Fadeaway" || Clip=="OB_Three";
}
inline bool Lay(FName Clip)
{
    return Clip=="OB_Finger_Roll" || Clip=="OB_Euro_Step" || Clip=="OB_Reverse" || Clip=="OB_Floater";
}
inline bool Pass(FName Clip)
{
    return Clip=="OB_Pass_Lob" || Clip=="OB_Pass_Baseball" || Clip=="OB_Pass_Bounce" ||
           Clip=="OB_Pass_Chest" || Clip=="OB_Pass_Whip";
}
inline FName Cross(const FMatch& M, int I, FName Previous,SigMoves::ETake Requested=SigMoves::ETake::Auto)
{
    const auto& P=M.A[I];
    if (P.CrossAge && !P.MoveClip.IsNone()) return P.MoveClip;
    if (P.CrossAge>.025f && Previous.ToString().StartsWith(TEXT("OB_")) &&
        (Previous.ToString().EndsWith(TEXT("_L")) || Previous.ToString().EndsWith(TEXT("_R")) ||
         Previous.ToString().EndsWith(TEXT("_Repeat"))))
        return Previous;
    if (Requested==SigMoves::ETake::Sig)
        if (const auto* Sig=SigMoves::FindMove(P.SigId); Sig && !Sig->Clip.IsNone()) return Sig->Clip;
    const auto& Move=M.Data[I].ReplacesMove;
    const auto& D=M.A[P.TargetMark>=0 ? P.TargetMark : M.RivalOrder(I)[0]];
    const V2 In=(M.Rim(M.TeamOf(I))-P.P).GetSafeNormal();
    const double Along=P.Stride|In;
    const bool Pullback=Along < -FMath::Abs(P.Stride^In);
    const bool Skilled=M.Data[I].Handle>=M.T.Drive.EliteHandle;
    if (!Skilled && Requested==SigMoves::ETake::Between) Requested=SigMoves::ETake::Quick;
    const TCHAR* Take = Requested!=SigMoves::ETake::Auto ? SigMoves::TakeName(Requested) : M.Data[I].Id=="ji_yeon_park" ? (Pullback ? TEXT("Hesitation") : TEXT("Quick")) :
        Move=="Crossover:StepBack" ? TEXT("Step_Back") :
        D.Reach || D.Rush ? (Skilled ? TEXT("Between") : TEXT("Quick")) : D.Stance || D.Plant ? TEXT("Behind") :
        (D.Velocity | P.Face)>1 ? TEXT("Hesitation") : TEXT("Quick");
    // The stick's OB_DoubleCross take has no repeat variant; Repeat still sets its exposure.
    const bool RepeatClip=P.Repeat && Requested!=SigMoves::ETake::DoubleCross;
    return FName(*FString::Printf(TEXT("OB_%s_%s%s"),Take,P.Left?TEXT("L"):TEXT("R"),RepeatClip?TEXT("_Repeat"):TEXT("")));
}

// Call after resolving the defender and repeat state, with the entry hand intact.
// The suffix names the exit hand. Cache only after resolving the transfer.
inline FName BeginCross(FMatch& M,int I,SigMoves::ETake Take=SigMoves::ETake::Auto)
{
    auto& P=M.A[I];
    P.MoveClip=NAME_None;
    FName Clip=Cross(M,I,NAME_None,Take);
    if (M.MoveTiming(Clip).bSwitchesHand)
    {
        P.Left=!P.Left;
        // A directed Quick sells to the other side of the requested
        // drive. If the ball is already in the exit hand, the setup
        // pound changes hands before the low return. A straight or
        // neutral press keeps the ordinary opposite-hand exchange.
        if (M.TeamSize==3 && M.HumanControlled(I) && Take==SigMoves::ETake::Quick)
        {
            const V2 Toward=(M.Rim(M.TeamOf(I))-P.P).GetSafeNormal();
            const double Side=Toward^P.Stride;
            if (FMath::Abs(Side)>.26 && (Toward|P.Stride)>.06) P.Left=Side<0;
        }
        Clip=Cross(M,I,NAME_None,Take);
    }
    P.MoveClip=Clip;
    return Clip;
}

inline bool NativeLay(FName Name)
{
    return Name=="Layup_L" || Name=="Layup_R";
}

// Attack-relative angle makes the lane and the finishing hand rotate with
// the basket. Keep the selected take through the follow-through.
inline FName PreferredLayTake(FName Profile,double Angle,double Distance,float Speed)
{
    const double Degrees=FMath::Abs(Angle);
    // Keep the physical profile for timing, contest, travel and ball events.
    // A throttled drive can be moving very slowly even with RT down.
    // One planted step replaces the long gather, including in traffic.
    if (Lay(Profile) && Speed<3.f)
    {
        if (Speed>UE_KINDA_SMALL_NUMBER) return Angle>.01 ? "Layup_L" : "Layup_R";
        if (Profile=="OB_Floater" || Profile=="OB_Finger_Roll") return "OB_Rim_D06";
    }
    if (Profile=="OB_Euro_Step" && Degrees>=15 && Degrees<40) return "OB_Rim_D03";
    if (Profile=="OB_Floater" && Degrees<60) return "OB_Rim_D04";
    if (Profile!="OB_Finger_Roll") return Profile;
    if (Speed>4.2 && Speed<=5. && Degrees>=40 && Degrees<60 && Distance>=1.55) return "OB_Rim_D07";
    if (Speed>5. || Distance<1.55) return "OB_Power_Lay";
    if (Degrees<=15)
        return Angle>.01 ? "Layup_L" : "Layup_R";
    return Profile;
}

// A second host must fit the same drive and hand. Never change the
// physical finish, preselected contest layer or the release clock.
inline FName LayTake(FName Profile,double Angle,double Distance,float Speed,
                     const FFinishHistory& History,FRandomStream& Stream)
{
    const FName First=PreferredLayTake(Profile,Angle,Distance,Speed);
    if (Speed<3.f) return First;
    FName Other=Profile;
    if (First!="OB_Rim_D03" && First!="OB_Rim_D04")
    {
        if (Profile!="OB_Finger_Roll") return First;
        if (First==Profile) Other=Angle>.01 ? "Layup_L" : "Layup_R";
    }
    const FName Options[]={First,Other};
    double Weights[]={1.,1.};
    return Options[History.Pick(Weights,2,Stream,[&](int K){return Options[K];})];
}

inline bool LayFilmProof()
{
#if WITH_EDITOR
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof"));
    return Enabled;
#else
    return false;
#endif
}

// Source frames at 30 Hz. Power is
// the side-view trace cropped at frame 10, with takeoff 29 and release 33.
// MidDrive owns the motor profile, even when a different sequence is bound.
inline FName DriveHost(const FHooper& P)
{
    if (P.MidDrive==EMidDrive::Euro && P.LayTake=="OB_Euro_Step") return "OB_Rim_Euro";
    if ((P.MidDrive==EMidDrive::Running || P.MidDrive==EMidDrive::Contact) &&
        P.LayTake=="OB_Finger_Roll") return "OB_Rim_Running";
    return P.LayTake;
}
inline bool DriveTrace(FName Name)
{
    return Name=="OB_Rim_Euro" || Name=="OB_Rim_Running";
}
inline int LayLaunchFrame(FName Clip)
{
    if (Clip=="OB_Rim_Euro") return 33;
    if (Clip=="OB_Rim_Running") return 24;
    if (Clip=="OB_Rim_D03") return 24;
    if (Clip=="OB_Rim_D04") return 16;
    if (Clip=="OB_Rim_D06") return 11;
    if (Clip=="OB_Rim_D07") return 8;
    if (Clip=="OB_Power_Lay") return 19;
    // TimingV2 on both binds ends left support at 51. The imported
    // launch at 54 describes root rise, after the foot has departed.
    if (Clip=="OB_Euro_Step") return 52;
    return Clip=="OB_Reverse" ? 8 : 5;
}
// D10 source frames 4..7 are left support, 8..10 right support.
// Align the first unsupported frame with the ordinary host launch.
inline constexpr float TomahawkLaunchS=6.f/30.f;
inline float TomahawkFrame(float HostSeconds)
{
    return FMath::Clamp(4.f+7.f*HostSeconds/TomahawkLaunchS,4.f,13.f);
}
inline bool TomahawkSupport(float Frame,bool Left)
{
    return Left ? Frame>=4 && Frame<8 : Frame>=8 && Frame<11;
}
inline int LayReleaseFrame(FName Clip)
{
    if (NativeLay(Clip)) return 11;
    if (Clip=="OB_Rim_Euro") return 44;
    if (Clip=="OB_Rim_Running") return 35;
    if (Clip=="OB_Rim_D03") return 30;
    if (Clip=="OB_Rim_D04") return 19;
    if (Clip=="OB_Rim_D06") return 15;
    if (Clip=="OB_Rim_D07") return 12;
    if (Clip=="OB_Power_Lay") return 23;
    if (Clip=="OB_Euro_Step") return 60;
    if (Clip=="OB_Reverse") return 15;
    return Clip=="OB_Finger_Roll" ? 12 : 17;
}

// D06 ends three samples after release. Hand off to the matching
// one-step follow and then to the existing stride landing on the lift clock.
struct FD06Tail
{
    float HostS=0, Reach=0, ReachWeight=0, Settle=0, SettleWeight=0;
    bool Ground=false;

    // The host supplies the extension. Lower both arms once, over the
    // descent, independently of the two faster leg donor crossfades.
    float ArmRecovery() const { return FMath::SmoothStep(.15f,1.f,Reach); }
};
inline FD06Tail D06Tail(float Follow,float Remaining)
{
    const float Age=FMath::Clamp(Follow-Remaining,0.f,Follow);
    const float Land=FMath::Max(.001f,FHooper::LayLandingS(Follow));
    const float Join=FMath::Min(3.f/30,Land*.4f);
    const float Catch=Land*.7f;
    return {LayReleaseFrame("OB_Rim_D06")/30.f+FMath::Min(Age,Join),
        FMath::Min(Age/Land,1.f),FMath::SmoothStep(0.f,Join,Age),
        FMath::Clamp((Age-Catch)/FMath::Max(.001f,Follow-Catch),0.f,1.f),
        FMath::SmoothStep(Catch,Land,Age),Age>=Land};
}

inline float HookFollow(float Release,float End,float Remaining,float Span)
{
    return FMath::Lerp(Release,End,1.f-FMath::Clamp(Remaining/FMath::Max(Span,UE_SMALL_NUMBER),0.f,1.f));
}

inline FName LayClip(const FMatch& M,int I)
{
    const auto& P=M.A[I];
    const V2 Drive=M.Rim(M.TeamOf(I))-P.P;
    // Shoot retains the last flight shape across possession changes.
    // It describes only that shot, never the next gather or chain preview.
    if (P.FloatShot || (M.Phase==EPlay::Shot && M.Owner==I && M.Floater)) return "OB_Floater";
    if (FMath::Abs(Drive.Y)>.6 && (FMath::Abs(Drive.X)<.9 || FMath::Abs(Drive.Y)>2.75*FMath::Abs(Drive.X))) return "OB_Reverse";
    if (M.DownhillEuro(I))
        for (int J : M.RivalOrder(I))
            if (!M.A[J].Down && V2::Distance(M.A[J].P,P.P)<1.6 && ((M.A[J].P-P.P)|Drive)>0) return "OB_Euro_Step";
    return Drive.Size()>2.4 ? "OB_Floater" : "OB_Finger_Roll";
}

inline FName Pick(const FMatch& M,int I,FName Base,FName Previous)
{
    const auto& P=M.A[I];
    const bool Carry=M.Phase==EPlay::Carry && M.Owner==I;
    const bool Receiving=M.Phase==EPlay::Pass && M.PassReceiver==I && M.Duration-M.Elapsed<.165f;
    const V2 Drive=M.Rim(M.TeamOf(I))-P.P;
    if (M.T.StepBacks.Contains(P.MoveClip) && (P.Hold || P.CrossAge || P.PoseTime>0)) return P.MoveClip;
    if (Carry && !P.Link.Clip.IsNone()) return P.Link.Clip;
    if (P.CrossAge && !P.Down && Carry) return Cross(M,I,Previous);
    if (Base=="Jumper" || Base=="Fadeaway")
    {
        if (P.SigMove==SigMoves::EMove::Shot && Base=="Jumper") return SigMoves::ClipFor(P.SigId,"OB_Three");
        if (Base=="Jumper" && P.CatchJumper) return "OB_Catch_Shoot";
        if (Shot(Previous) && (!P.Hold || P.Hold>.025f)) return Previous;
        if (Base=="Fadeaway") return "OB_Fadeaway";

        return M.BeyondThree(Drive.Size(), Drive.Y) ? "OB_Three" : "OB_Pull_Up";
    }
    if (Base=="Layup_L" || Base=="Layup_R")
    {
        if ((P.Lay || P.PoseTime>0) && Lay(P.MoveClip)) return P.MoveClip;
        if (Lay(Previous)) return Previous;
        return LayClip(M,I);
    }
    if (Base=="PumpFake") return "OB_Pump_Fake";
    if (Base=="Pass_Lob") return "OB_Pass_Lob";
    if (Base=="Pass_Bounce") return "OB_Pass_Bounce";
    if (Base=="Pass_Chest")
    {
        if (P.SigMove==SigMoves::EMove::Pass) return SigMoves::ClipFor(P.SigId,"OB_Pass_Whip");
        if (Pass(Previous)) return Previous;
        const V2 To=P.Throw.Left && M.IsTeammate(I,M.PassReceiver) ? M.Lead(M.A[M.PassReceiver])-P.P : M.Goal-M.Origin;
        if (To.Size()>=6) return "OB_Pass_Baseball";
        return FMath::Abs(To.Y)>FMath::Abs(To.X) && To.Size()>=2 ? "OB_Pass_Whip" : "OB_Pass_Chest";
    }
    if (Base=="BoxOut_Seal") return "OB_Box_Out";
    if (Base=="BodyBlock_Brace") return "OB_Screen";
    if (Base=="Cut_Plant") return (P.Face^P.Velocity)>0 ? "OB_Cut_R" : "OB_Cut_L";
    if (Base=="Rebound_Catch" || (Base=="Block" && (P.SigMove==SigMoves::EMove::Board || (M.Phase==EPlay::Loose && M.RimHit)))) return "OB_Rebound";
    if ((Receiving || (Carry && M.IsTeammate(I,M.Passer) && P.Caught<.24f)) && P.Free() && !P.Hold && !P.Lay && !P.Down)
    {
        if (Previous=="OB_Catch_Move" || Previous=="OB_Catch_Set") return Previous;
        return P.Velocity.Size()>1.2 ? "OB_Catch_Move" : "OB_Catch_Set";
    }
    return Base;
}
}
