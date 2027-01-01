#pragma once
#include "AICourt.h"
#include "CourtReport.h"

// Keep the target, the hands and the projected lead inside the same
// playable rectangle the mover uses. Do not constrain live ball physics.
namespace PassBoundary
{
inline V2 Target(const FMatch& M,V2 At)
{
    return HoopsAI::CourtTarget(M,At);
}

// Count from possession, not from the pass button. A direct return needs
// time for the hands to absorb the delivery even when already facing the
// target. Caught includes this step, which the turn is about to consume.
inline float TransferS(const FMatch& M,int I,float Step)
{
    if (M.Phase!=EPlay::Carry || M.Owner!=I || !M.IsTeammate(I,M.Passer)) return 0;
    const float Left=M.PassFacing.SecureS-M.A[I].Caught;
    return Left>UE_KINDA_SMALL_NUMBER ? Left+Step : 0.f;
}

// A passer already on the move needs a braking step during the turn.
// Planted outlets and authored jumps keep their own release point.
inline bool MovingPass(const FMatch& M,int I,V2 Velocity)
{
    const auto& P=M.A[I];
    return !M.Basics && !M.HumanControlled(I) &&
        !P.Post.Active && !P.Hold && !P.Lay && !P.Air && P.JumpPassAge<0 &&
        (P.Throw.Left>0 ? !Velocity.IsNearlyZero() : Velocity.SizeSquared()>FMath::Square(M.T.PlantSpeed));
}

inline V2 BrakePass(const FMatch& M,int I,V2 Velocity,float Dt)
{
    return HoopsAI::CourtVelocity(M,I,M.Motor(I,Velocity,{},Dt,false),Dt);
}

// Pressure still costs accuracy. Bias ordinary errors toward a reachable
// catch and protect the lead inset. Only the worst 4% of errors can sail
// directly over the line. An actual loose ball is never clamped.
inline V2 PressureTarget(const FMatch& M,V2 Lead,V2 Direction,float Severity)
{
    constexpr float Wild=.96f;
    const double Offset=M.T.Pass.CatchReachM*FMath::Lerp(.45f,1.25f,Severity);
    const V2 Aim=Lead+Direction*Offset;
    return Severity<Wild ? Target(M,Aim) : Aim;
}

inline bool Recording(const FMatch& M)
{
    static const bool Proof=FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof"));
    return Proof && !M.Harness;
}

inline const TCHAR* Control(const FMatch& M,int I)
{
    const bool Bot=(M.LocalTeams || M.Basics) ? M.Cpu[I] : I!=M.Selected;
    return Bot ? TEXT("cpu") : TEXT("pad");
}

inline void Throw(const FMatch& M,int I,int J,V2 From,V2 To,const TCHAR* Kind)
{
    if (!Recording(M)) return;
    COURT_REPORT(TEXT("PASS BOUNDS id=%d live=%.3f from=%d hero=%s control=%s selected=%d to=%d kind=%s origin=%.3f,%.3f receiver=%.3f,%.3f target=%.3f,%.3f outside=%d"),
        M.Id,M.Live,I,*M.Data[I].Id.ToString(),Control(M,I),M.Selected,J,Kind,
        From.X,From.Y,M.A[J].P.X,M.A[J].P.Y,To.X,To.Y,int(To!=M.Bound(To)));
}
}
