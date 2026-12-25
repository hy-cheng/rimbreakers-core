#pragma once

#include "Match.h"

// The host owns travel, deadlines and outcome. Drops use traced legs under the existing plant solver.
namespace PostMotion
{
using EStyle=FPostState::EStyle;
inline constexpr const TCHAR* Assets[]={TEXT("OB_Post_Bump"),TEXT("OB_Post_Pound"),TEXT("OB_Post_Under"),TEXT("OB_Post_Baseline"),TEXT("OB_Post_Middle"),TEXT("OB_Post_Back"),TEXT("OB_Post_DropL"),TEXT("OB_Post_DropR")};

struct FTake
{
    FName Clip;
    float Frame=0, Weight=0;
    bool Mirror=false;
    float Bounce=-1; // 0 at floor, .5 at hand. Negative when gathered.
    float PowerBlend=0, PowerFrame=0;
};

inline FTake Select(const FMatch& M,int I,FName Host)
{
    const auto& P=M.A[I];
    const auto& S=P.Post;
    const auto& R=M.PostRules;
    if (M.Ultimate || M.PosterLocked || P.Down || P.Stun || !P.FinishClip.IsNone()) return {};
    const bool Held=M.Owner==I && M.Phase==EPlay::Carry;
    const bool Follow=M.Phase==EPlay::Shot && !M.BlockedAttempt && P.PoseTime>0;
    if (Held && S.Active && S.Drop && (Host=="TT_K17_B08" || Host=="Power_Drop_Step") &&
        (S.Style==EStyle::DropL || S.Style==EStyle::DropR))
    {
        const bool Left=S.Style==EStyle::DropL;
        const float T=FMath::Clamp(S.Age/FMath::Max(.001f,R.DropS),0.f,1.f);
        return {Left ? "OB_Post_DropL" : "OB_Post_DropR",T*(Left ? 22.f : 20.f),
            FMath::SmoothStep(0.f,.18f,T)*(1-FMath::SmoothStep(.8f,1.f,T)),false};
    }
    if (Held && S.Active && !S.Hook && !S.Drop && Host=="Dribble_Idle")
    {
        // A measured backdown beat. Ease through the wrap on the idle host.
        const float Frame=FMath::Fmod(S.Age*30.f,24.f);
        const float Weight=FMath::SmoothStep(0.f,3.f,Frame)*(1-FMath::SmoothStep(21.f,24.f,Frame));
        return {"OB_Post_Back",Frame,Weight,!P.Left,FMath::Frac(.5f+Frame/24.f)};
    }
    if (S.Style==EStyle::Pump && Held && P.Pose=="PumpFake" && P.PoseTime>0 &&
        (Host=="OB_Pump_Fake" || Host=="PumpFake"))
    {
        const float Span=M.Data[I].MoveReturnS>0 ? M.Data[I].MoveReturnS : M.T.FakeTime;
        const float T=1-FMath::Clamp(P.PoseTime/FMath::Max(.001f,Span),0.f,1.f);
        return {"OB_Post_Under",15+12*T,
            FMath::SmoothStep(0.f,.2f,T)*(1-FMath::SmoothStep(.8f,1.f,T)),P.Left};
    }
    if (S.Style==EStyle::Base) return {};
    if (Held && P.CrossAge>0 && Host==P.MoveClip &&
        (S.Style==EStyle::Baseline || S.Style==EStyle::Middle))
    {
        const auto& Profile=M.MoveTiming(Host);
        if (Profile.SpinExitM.IsNearlyZero()) return {};
        const float T=FMath::Clamp(P.CrossAge/FMath::Max(.001f,Profile.BreakResolveS),0.f,1.f);
        const bool BaseLine=S.Style==EStyle::Baseline;
        return {BaseLine ? "OB_Post_Baseline" : "OB_Post_Middle",BaseLine ? 23.f+38.f*T : 5.f+36.f*T,
            FMath::SmoothStep(0.f,.18f,T)*(1-FMath::SmoothStep(.78f,1.f,T)),P.Left};
    }
    if (S.Style==EStyle::Under && Host==P.LayTake && !Host.IsNone() &&
        ((Held && P.Lay>0) || (Follow && !P.Lay)))
    {
        // Post19 F291-354. Sell ends at 318, lift at 339, release at 348.
        // A graded defensive response takes over in flight when present.
        const auto& Timing=M.MoveTiming(P.MoveClip);
        const float Ground=P.Lay ? FMath::Clamp(P.Lay/FMath::Max(.001f,Timing.LaneOpenS),0.f,1.f) : 1.f;
        const float Flight=P.Lay ? FMath::Clamp((P.Lay-Timing.LaneOpenS)/
            FMath::Max(.001f,Timing.LayTime-Timing.LaneOpenS),0.f,1.f) : 1.f;
        const float After=P.Lay ? 0.f : M.Elapsed;
        const float End=P.LayContest==ContestedLayup::ETake::Base ?
            FMath::SmoothStep(0.f,.16f,After) : FMath::SmoothStep(.70f,1.f,Ground);
        return {"OB_Post_Under",27+21*Ground+9*Flight+30*After,
            FMath::SmoothStep(0.f,.15f,Ground)*(1-End),P.LayLeft};
    }
    const bool Hook=Held && S.Active && S.Hook && (Host=="TT_K17_B09" || Host=="Hook_Left");
    const bool Tail=Follow && Host=="Hook_Left" && P.Pose=="Hook_Left";
    if (!Hook && !Tail) return {};
    const float U=Hook ? FMath::Clamp(S.Age/FMath::Max(.001f,R.HookS),0.f,1.f) : 1.f;
    const float After=Tail ? FMath::Max(0.f,R.FollowS-P.PoseTime) : 0.f;
    const float Weight=FMath::SmoothStep(0.f,.15f,U)*(1-FMath::SmoothStep(0.f,.20f,After));
    if (S.Style==EStyle::Power)
    {
        // Post19 F169..196. Floor F177, hand F183. Blend through the
        // pickup into the existing Power Lay launch F19 / release F23.
        const float Frame=U<.25f ? 32.f*U : FMath::Min(27.f,8.f+40.f*(U-.25f));
        const float Beat=Frame<8 ? .5f+Frame/16 : Frame<14 ? (Frame-8)/12 : -1.f;
        const float Lift=FMath::Clamp((U-.4f)/.6f,0.f,1.f);
        return {"OB_Post_Pound",Frame,Weight,P.Left,Beat,FMath::SmoothStep(.40f,.60f,U),
            12.f+11.f*Lift+30.f*After};
    }
    // #023 F30..64. Shoulder contact F40 and extension F64.
    if (S.Style==EStyle::Bump) return {"OB_Post_Bump",34*U+FMath::Min(7.f,30*After),Weight,P.Left};
    return {};
}
}
