#pragma once

#include "OffenseView.h"

// Visual samples at 30 Hz. Only read public, already visible match state.
// Never inspect the make roll or predict the winner of a loose ball.
namespace SecondaryMotion
{
struct FCue
{
    FName Clip;
    float Frame=0;
    float Weight=0;
};

inline FCue Span(FName Clip,float Age,float Duration,float First,float Last,float Strength)
{
    if (Age<=0 || Age>=Duration) return {};
    const float U=Age/Duration;
    return {Clip,FMath::Lerp(First,Last,U),Strength*FMath::SmoothStep(0.f,.22f,FMath::Min(U,1-U))};
}

inline FCue Select(const FMatch& M,int I,FName Base,bool Gathering)
{
    const auto& P=M.A[I];
    if (M.Ultimate || M.PosterLocked || M.Alley.Valid() || P.Stun || P.Down || P.Landing ||
        P.Post.Active || P.Whiff || P.Reach || P.Rush || P.Lay || P.Hold || P.CrossAge ||
        !P.FinishClip.IsNone() || !P.Response.Clip.IsNone() || !P.Bite.Clip.IsNone()) return {};
    const bool Own=M.Owner==I;
    const float Left=M.Duration-M.Elapsed;
    if (M.Phase==EPlay::Shot && !M.Scoop && !M.Floater)
    {
        if (Own && !M.Fading && (OffenseView::Shot(Base) || Base=="Idle_Ready" || Base=="Run"))
        {
            // The rim result is instantaneous. Use only the still-unresolved tail of a jumper.
            if (M.Contested)
                return Span("A12_RimSway",.40f-Left,.40f,0,30,.68f);
            return Span("A12_WristHold",M.Elapsed-.085f,M.Duration-.085f,10,26,.88f);
        }
        if (Base=="Block" && M.TeamOf(I)!=M.Team && P.NormalJump && P.Air>0 &&
            !P.Roof && !P.Chasing && !P.RearClaw && !P.JumpBlocked && M.PendingBlock.Player!=I &&
            M.Elapsed>=M.BlockClose[I] && V2::Distance(P.P,M.Origin)<2.8)
            return Span("A12_FlyBy",P.Air,M.AirTime(P),0,23,.84f);
    }
    if (P.Air || P.Throw.Left) return {};

    const bool Pass=M.Phase==EPlay::Pass;
    const bool Reset=M.Phase==EPlay::Carry && M.Passer==I;
    if ((Pass || Reset) && !M.PoweredPass && !M.LobFlight && !M.BounceFlight)
    {
        if (Pass && M.PassReceiver==I && P.Free() && P.Velocity.Size()>1.2)
        {
            // Yield the wrists before the catch socket starts blending.
            const float Lead=FMath::Min(.42f,M.Duration);
            return Span("A12_HopCatch",Lead-Left,Lead-FMath::Min(.105f,M.Duration*.4f),8,27,.78f);
        }
        if ((Own || Reset) && Base=="OB_Pass_Chest" && P.Pose=="Pass_Chest" && P.PoseTime>0 &&
            V2::Distance(M.Origin,M.Goal)<6)
            return Span("A12_PassReset",M.T.Recovery-P.PoseTime-.08f,M.T.Recovery-.08f,9,24,.90f);
    }

    if (M.Phase==EPlay::Loose && M.RimHit)
    {
        if (M.Reserved<0 && M.Z<1.9f && V2::Distance(P.P,M.Ball)<1.8)
        {
            bool Clear=true;
            for (int J:M.Players())
                if (J!=I && V2::Distance(M.A[J].P,M.Ball)<1.8) { Clear=false; break; }
            if (Clear)
            {
                const float U=FMath::Clamp(1.f-Left/.23f,0.f,1.f);
                return {"A12_ReturnPickup",19*U,.8f*FMath::SmoothStep(0.f,.55f,U)};
            }
        }
        if (Own && P.Pose=="Frustrated_Miss" && P.PoseTime>0 && (P.Velocity|(M.Goal-P.P))>=0)
            return Span("A12_MissStep",M.Elapsed,FMath::Min(M.Duration,M.T.Notice),0,25,.80f);
    }
    // Continue through the *actual* recovery only. A reserved board, normal
    // catch or automatic putback must never start a pickup turn by itself.
    if (Gathering && Own && M.Phase==EPlay::Carry && Base=="OB_Rebound" && P.Pose=="Rebound_Catch" &&
        P.PoseTime>0 && P.Caught<.45f && !M.Put && !M.Dribbling)
        return {"A12_ReturnPickup",19+25*P.Caught/.45f,.8f*(1-FMath::SmoothStep(.24f,.45f,P.Caught))};
    return {};
}
}
