#pragma once
#include "AbilityGrip.h"
#include "PostMotion.h"

namespace UpperMotion
{
#include "UpperSamples.inl"
using FTrack=const int16 (*)[12];

struct FTake
{
    FTrack Track=nullptr;
    float Time=0; // normalized marker at .5
    bool Mirror=false;
    bool Grip=false;
    float GatherBlend=1;

    FVector Direction(int Side,int Segment) const
    {
        const float At=24*FMath::Clamp(Time,0.f,1.f);
        const int K=FMath::Min(23,int(At));
        const int Offset=(Side^int(Mirror))*6+Segment*3;
        auto Read=[&](int Row)
        {
            const auto* V=Track[Row]+Offset;
            return FVector(Mirror?-V[0]:V[0],V[1],V[2]);
        };
        if (Track==Contest && Side==int(Mirror))
            return FTake{Board,.5f*FMath::SmoothStep(0.f,.5f,Time),Mirror}.Direction(Side,Segment);
        auto Aim=FMath::Lerp(Read(K),Read(K+1),At-K).GetSafeNormal();
        if (Track==CrossGather && GatherBlend<1)
            Aim=FMath::Lerp(FTake{Jump,Time}.Direction(Side,Segment),Aim,GatherBlend).GetSafeNormal();
        // Pitch the captured push toward the bounce point.
        if (Track==Bounce) Aim=FQuat(FVector::ForwardVector,-.52*FMath::SmoothStep(0.f,.5f,Time)).RotateVector(Aim);
        return Aim;
    }
};

// Use the captured elbow and wrist excursion around the athlete's
// handle width. The shared floor clock still drives both hands on a switch.
inline FVector Dribble(const FTake& Take,int Side,double Spread,FVector& Pole)
{
    const int Native=Take.Track==LeftDrive ? 1 : 0;
    const FVector Flip(Side!=Native?-1.:1.,1.,1.);
    Pole=Take.Direction(Native,0)*Flip;
    const FVector Delta=Pole+Take.Direction(Native,1)*Flip;
    const FTake Apex{Take.Track,.5f};
    const FVector Top=(Apex.Direction(Native,0)+Apex.Direction(Native,1))*Flip;
    const double Height=Take.Track==LowPound ? 103. : 117.;
    return FVector(Side?Spread:-Spread,29,Height)+(Delta-Top)*23.;
}

// All cycles share floor and palm landmarks. On a second change mid-fade,
// start from the current mixture, sampling every donor at the same beat.
inline constexpr float FadeS=.18f;
inline constexpr FTrack Cycles[]={Drive,LeftDrive,GuardJog,ForwardJog,SprintDrive,SetBounce,LowPound,Corner};
struct FCycleMix
{
    float Weights[UE_ARRAY_COUNT(Cycles)]{}, Start[UE_ARRAY_COUNT(Cycles)]{};
    FTrack Target=nullptr;
    float Age=0;

    void Advance(FTrack Next,float Dt)
    {
        if (Target!=Next)
        {
            Age=Target ? 0.f : FadeS;
            Target=Next;
            for (int J=0;J<UE_ARRAY_COUNT(Cycles);++J) Start[J]=Weights[J];
        }
        Age=FMath::Min(FadeS,Age+Dt);
        const float Alpha=FMath::SmoothStep(0.f,FadeS,Age);
        for (int J=0;J<UE_ARRAY_COUNT(Cycles);++J)
            Weights[J]=FMath::Lerp(Start[J],Cycles[J]==Target ? 1.f : 0.f,Alpha);
    }
    FVector Sample(float Phase,int Side,double Spread,FVector& Pole) const
    {
        FVector Goal=FVector::ZeroVector;
        Pole=FVector::ZeroVector;
        for (int J=0;J<UE_ARRAY_COUNT(Cycles);++J)
            if (Weights[J]>0)
            {
                FVector Guide;
                Goal+=Dribble({Cycles[J],Phase},Side,Spread,Guide)*Weights[J];
                Pole+=Guide*Weights[J];
            }
        Pole.Normalize();
        return Goal;
    }
};

struct FDribbleStyle
{
    FCycleMix Arm[2];
    float CornerLeft=0, CrossLeft=0;
    bool Close=false, Carrying=false, LastLeft=false, PullUp=false;

    void Step(float Dt,bool Carry,bool Left,bool Forward,float Speed,float Range,bool Sharp,bool Shot)
    {
        if (Carrying && Carry && Left!=LastLeft) CrossLeft=.55f;
        else CrossLeft=FMath::Max(0.f,CrossLeft-Dt);
        if (!Shot) PullUp=false;
        else if (Carrying && CrossLeft>0) PullUp=true;
        if (!Carry && !Shot) CrossLeft=0;
        Carrying=Carry;
        LastLeft=Left;
        if (!Carry)
        {
            CornerLeft=0;
            Close=false;
            for (auto& Mix:Arm) Mix.Target=nullptr;
            return;
        }
        CornerLeft=Sharp ? .42f : FMath::Max(0.f,CornerLeft-Dt);
        Close=Range<(Close ? 1.85f : 1.55f);
        for (int Side=0;Side<2;++Side)
        {
            const auto Source=CornerLeft>0 ? Corner : Close ? LowPound : Side ? LeftDrive :
                Speed<.55f ? SetBounce : Speed<2.35f ? Drive : Speed>=5.85f ? SprintDrive :
                Forward ? ForwardJog : GuardJog;
            Arm[Side].Advance(Source,Dt);
        }
    }
    void GatherShot(FTake& Take,float Hold) const
    {
        if (PullUp && Take.Track==Jump)
        {
            Take.Track=CrossGather;
            Take.GatherBlend=Hold>0 ? FMath::SmoothStep(0.f,FadeS,Hold) : 1.f;
        }
    }
};

inline FTake Select(const FMatch& M,int I,FName Clip,float Phase,const PostMotion::FTake& Post)
{
    const auto& P=M.A[I];
    if (M.TeamSize!=3 || M.Ultimate || M.PosterLocked || M.Phase==EPlay::Tell ||
        P.JumpPassAge>=0 || AbilityGrip::Signature(P) || P.Margin || (!P.SigId.IsNone() && !Post.Weight)) return {};
    // Base-bank fallbacks share the same phase as their offense hosts.
    if (Clip=="Pass_Chest") Clip="OB_Pass_Chest";
    if (Clip=="Pass_Bounce") Clip="OB_Pass_Bounce";
    if (Clip=="Pass_Lob") Clip="OB_Pass_Lob";
    if (Clip=="Jumper") Clip="OB_Pull_Up";
    if (Clip=="Fadeaway") Clip="OB_Fadeaway";
    if (Clip=="PumpFake") Clip="OB_Pump_Fake";
    if (Clip=="Pass_Intercept") return {Receive,Phase,false,true};
    if (Post.Clip=="OB_Post_Back" || Post.Clip=="OB_Post_Pound")
        return {Back,FMath::Max(0.f,Post.Bounce),Post.Mirror};
    if (Post.Clip=="OB_Post_Bump" || Post.Clip=="OB_Post_DropL" || Post.Clip=="OB_Post_DropR")
        return {Turn,Post.Frame/30.f,Post.Mirror};
    if (Clip=="OB_Pass_Chest" || Clip=="OB_Pass_Bounce" || Clip=="OB_Pass_Lob" ||
        Clip=="OB_Pass_Whip" || Clip=="OB_Pass_Baseball")
    {
        const float T=P.Throw.Left>0 ? .5f*(1-P.Throw.Left/FMath::Max(.001f,P.Throw.Span)) :
            .5f+.5f*(1-P.PoseTime/FMath::Max(.001f,M.T.Recovery));
        const auto Source=Clip=="OB_Pass_Chest"?Chest:Clip=="OB_Pass_Bounce"?Bounce:
            Clip=="OB_Pass_Lob"?Overhead:Throw;
        return {Source,T,false,true};
    }
    if (Clip=="OB_Catch_Set" || Clip=="OB_Catch_Move")
        return {Receive,M.Phase==EPlay::Pass && M.PassReceiver==I ?
            .5f-(M.Duration-M.Elapsed)/.33f : .5f+P.Caught/.48f,false,true};
    if (Clip=="OB_Three" || Clip=="OB_Pull_Up" || Clip=="OB_Catch_Shoot" || Clip=="OB_Fadeaway")
        return {Clip=="OB_Catch_Shoot"?Gather:Jump,
            P.Hold>0 ? P.Hold/FMath::Max(.001f,M.ShotTarget(I)) : 1.f,false,true};
    if (Clip=="OB_Rebound" || Clip=="Rebound_Catch")
        return {Board,M.Owner==I && M.Phase==EPlay::Carry ? .5f+P.Caught/.5f : float(P.Air/M.T.Jump),false,true};
    if (Clip=="TT_Catch" || Clip=="TT_CatchMirror" || Clip=="TT_K17_B05" || Clip=="TT_K17_B07")
        return {Receive,.5f+.5f*Phase,Clip=="TT_CatchMirror",true};
    if (Clip=="TT_Go_L" || Clip=="TT_Go_R") return {Turn,Phase,Clip=="TT_Go_R",true};
    if (Clip=="TT_Hold" || Clip=="TT_HoldMirror" || Clip=="TT_Reset" || Clip=="TT_K17_C08")
        return {Pocket,Phase,Clip=="TT_HoldMirror",true};
    if (Clip=="TT_Jab_L" || Clip=="TT_Jab_R" || Clip=="TT_K17_B04" || Clip=="TT_K17_B10")
        return {Jab,Phase,Clip=="TT_Jab_R" || Clip=="TT_K17_B04",true};
    if (Clip=="TT_Pump" || Clip=="OB_Pump_Fake") return {Fake,Phase,false,true};
    if (Clip=="Steal_Lunge" || Clip=="Swipe") return {Swipe,Phase,P.Left};
    if (Clip=="HandUp_Contest") return {Contest,Phase,P.Left};
    return {};
}
}

namespace UpperMotion
{
// Retarget captured directions with the current bind lengths. Keep the wrist
// orientation from the action so authored release roll and sockets survive.
template<class TPose,class TSpace,class TLookup>
void Apply(const FTake& Take,TPose& Pose,TSpace& CS,TLookup Index)
{
    const auto& Bones=Pose.GetBoneContainer();
    const auto Right=Index("upperarm_r"), Left=Index("upperarm_l");
    if (!Right.IsValid() || !Left.IsValid()) return;
    const FVector Across=CS[Left.GetInt()].GetLocation()-CS[Right.GetInt()].GetLocation();
    const auto Basis=FRotationMatrix::MakeFromZX(FVector::UpVector,Across).ToQuat();
    FVector Goal[2], Pole[2], Offset[2];
    for (int Side=0;Side<2;++Side)
    {
        const auto Wrist=Index(Side?"hand_l":"hand_r"), Palm=Index(Side?"ball_socket_l":"ball_socket_r");
        if (!Wrist.IsValid() || !Palm.IsValid()) return;
        const auto Elbow=Bones.GetParentBoneIndex(Wrist);
        const FVector A=CS[(Side?Left:Right).GetInt()].GetLocation();
        const FVector B=CS[Elbow.GetInt()].GetLocation(), C=CS[Wrist.GetInt()].GetLocation();
        Offset[Side]=CS[Palm.GetInt()].GetLocation()-C;
        Pole[Side]=Basis.RotateVector(Take.Direction(Side,0));
        Goal[Side]=A+Pole[Side]*(B-A).Size()+Basis.RotateVector(Take.Direction(Side,1))*(C-B).Size();
    }
    if (Take.Grip && Take.Track!=Throw)
    {
        const FVector Centre=(Goal[0]+Goal[1]+Offset[0]+Offset[1])*.5;
        const FVector Half=Across.GetSafeNormal()*CarryBounce::RadiusCm;
        Goal[0]=Centre-Half-Offset[0];
        Goal[1]=Centre+Half-Offset[1];
    }
    for (int Side=0;Side<2;++Side)
    {
        const auto Wrist=Index(Side?"hand_l":"hand_r");
        const auto Elbow=Bones.GetParentBoneIndex(Wrist), Shoulder=Bones.GetParentBoneIndex(Elbow);
        auto U=CS[Shoulder.GetInt()], L=CS[Elbow.GetInt()], W=CS[Wrist.GetInt()];
        const auto WristRotation=W.GetRotation();
        CarryBounce::Reach(U,L,W,Goal[Side],Pole[Side],Offset[Side]);
        W.SetRotation(WristRotation);
        Pose[Shoulder]=U.GetRelativeTransform(CS[Bones.GetParentBoneIndex(Shoulder).GetInt()]);
        Pose[Elbow]=L.GetRelativeTransform(U);
        Pose[Wrist]=W.GetRelativeTransform(L);
    }
}
}
