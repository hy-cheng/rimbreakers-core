#pragma once
#include "Match.h"

// Charge stays visible independently of any temporary lock on inputs.
struct FCardState
{
    bool Locked=false, Telling=false, Recovering=false, Guarded=false, Busy=false;
    bool Full=false, CanFire=false, Energized=false, Skill=false;

    struct FTrack
    {
        int Amount=0, Cost=0, Left=0, TeamLeft=0, Limit=0;
        bool Affordable=false;
        float Fraction() const { return Cost>0 ? FMath::Clamp(float(Amount)/Cost,0.f,1.f) : 0.f; }
        void Read(const FMatch& M,int I,bool Super)
        {
            Amount=M.Charge(I,Super);
            Cost=M.ChargeCost(I,Super);
            Left=M.RemainingUses(I,Super);
            TeamLeft=M.TeamUsesLeft(I,Super);
            Limit=Super ? 0 : M.ChargeRules().PowerSegments;
            Affordable=M.CanAfford(I,Super);
        }
    };
    FTrack Signature, Ultimate;
    bool Earned=false;
    // Charged but not fireable now: the short reason for the dimmed hint. Empty unless Full && !CanFire.
    FString Blocker;
    FCardState() = default;
    // Move is the same aim gameplay passes to CanUltimate for this athlete; neutral otherwise.
    FCardState(const FMatch& M,int I,V2 Move=V2::ZeroVector)
    {
        const auto& P=M.A[I];
        const auto& D=M.Data[I];
        Locked=M.Phase==EPlay::Inbound || M.Phase==EPlay::Final || M.Live<=0 || (M.Time<=0);
        Telling=M.Phase==EPlay::Tell && M.Caller==I;
        Recovering=P.Down>0 || (M.Victims & (1<<I));
        Guarded=D.UltimatePoints && (M.Grace>0 || M.Victims);
        Busy=!P.Free() || M.Paused || Telling;
        Earned=M.EarnedSpecials();
        if (Earned)
        {
            Signature.Read(M,I,false);
            Ultimate.Read(M,I,true);
        }
        if (M.DunkOnly(I)) return;
        Full=Earned ? Ultimate.Affordable : P.Meter>=D.UltimateCost;
        Energized=Full && !Locked && !Busy && !Recovering && !Guarded;
        // Full: charged (solid fill). CanFire: the Ultimate button fires it this tick (pulse). In 3v3 that is
        // Commit's own gate (CanFireUltimate); other formats keep the earlier CanUltimate read.
        CanFire=Energized && (M.TeamSize==3 ? M.CanFireUltimate(I,Move) : M.CanUltimate(I,Move));
        if (Full && !CanFire)
        {
            Blocker=M.WaitingForInbound(I) ? M.UltimateBlocker(I,Move) : Locked ? TEXT("dead ball") : Recovering ? TEXT("down") : Guarded ? TEXT("wait") :
                Busy ? TEXT("busy") : M.UltimateBlocker(I,Move);
            if (Blocker.IsEmpty()) Blocker=TEXT("busy");
        }
        Skill=!Locked && !Recovering && !Busy && M.Ready(I);
    }
};
