#pragma once
#include "Match.h"

#if WITH_EDITOR
namespace PostProof
{
// Isolated 3v3 harness. Use the live command path, never set a clip or force an outcome.
inline void Drive(FMatch& M,int Seed,int Frame)
{
    const V2 In=V2(1,.5).GetSafeNormal();
    auto& P=M.A[0];
    if (Frame==60)
    {
        M.Gain(0);
        M.LocalTeams=true;
        M.Selected=0;
        for (int J:M.Players())
        {
            M.Cpu[J]=false;
            M.Script[J]={};
            M.A[J].Velocity={};
            M.A[J].P=V2(-6+J*2,5);
        }
        // A stationary shot outside Under is correctly a pull-up, not a step-through.
        const double Distance=Seed==2123 ? .9*M.T.Under : Seed<=2122 ? 2.1 : 3.4;
        P.P=M.Rim(0)-In*Distance;
        P.Face=-In;
        P.Fuel=0;
        UE_LOG(LogTemp,Display,TEXT("POST_CASE %d %d"),Seed,int(P.ForwardRig));
    }
    auto& C=M.Script[0];
    C={};
    if (M.Owner!=0 || M.Phase!=EPlay::Carry) return;
    using SigMoves::EFamily;
    if (Frame<110)
    {
        C.Post=true;
        C.ContextFamily=EFamily::PostUp;
    }
    else if (Frame==110)
    {
        C.Post=true;
        C.Shoot=Seed<=2123;
        switch (Seed)
        {
            case 2121: C.ContextFamily=EFamily::ShoulderBump; break;
            case 2122: C.ContextFamily=EFamily::PowerDribble; break;
            case 2123: C.ContextFamily=EFamily::PumpFake; break;
            case 2124: case 2125:
                C.ContextFamily=EFamily::Dribble;
                C.Move=In.GetRotated(Seed==2124 ? -90. : 90.);
                break;
            case 2126: case 2127:
                C.ContextFamily=EFamily::DropStep;
                C.Move=In.GetRotated(Seed==2126 ? -10. : 10.);
                break;
        }
    }
    else if (Seed==2123 && P.DeadDribble && P.Lock<=0 && !P.Lay && !P.Hold && !P.RimPress)
    {
        auto& Mark=M.A[M.First(1)];
        Mark.P=P.P+In*1.25;
        Mark.Face=In;
        C.Shoot=true;
        C.ContextFamily=EFamily::UpAndUnder;
    }
}
}
#endif
