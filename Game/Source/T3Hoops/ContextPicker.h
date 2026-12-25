#pragma once
#include "Match.h"
#include "Misc/Optional.h"
#include "Templates/Function.h"

// Gameplay 9 (r13, design DRIBBLE_FEEL.md "AI ball handler"): one context picker and move set for
// B, LT + B and the AI handler. Location and situation first (ESpot), then variety: a weighted
// random choice among the spot's valid options, weighted by ratings, signatures and what the
// defender gives, never the same option back to back when another fits, and no option above
// [ContextDribble] MaxShare of an athlete's committed moves in a game. Data: [ContextDribble]
// +Option rows; a spot's "never" moves simply have no row.
//
// Split (19 Dec): GP9 owns this file, ContextPicker.cpp, the rows and T3.Rules.ContextPicker.
// AI Advantage owns when the AI makes a move, FSpotRead overrides, the Feasible veto, flick and
// spin direction, executing non-dribble families (PostUp.h, pump fake and bite code), and calls
// Commit once with the final command (Strategy.cpp, actual handler only).
namespace SigMoves
{
struct FSpotRead
{
    ESpot Spot=ESpot::Perimeter;
    float RimM=0;               // Handler to her rim, metres.
    float Speed=0;              // Ground speed, m/s.
    float Gap=100;              // Handler to Mark, metres.
    int Mark=-1;                // Nearest defender (FMatch::NearestOpponent).
    bool BackToBasket=false;    // Facing away from her rim.
    bool Mismatch=false;        // Mark is smaller or weaker in Power (forward rig on a guard, or Power edge).
    bool Stationary=false;      // Below the walk band.
    bool OnHip=false;           // Mark beside or behind her while she drives.
    bool DefenderAhead=false;   // Mark between her and the rim.
    bool Transition=false;      // HoopsAI::Transition(M).
    bool PostCatch=false;       // Stationary post catch or feed (caller may set it).
};

struct FOption
{
    EFamily Family=EFamily::None;
    ETake Take=ETake::Auto;     // Family==Dribble only. Sig is the paid LT + B signature dribble.
    float Weight=0;
};

// Geometry read plus HoopsAI::Transition. Callers may override fields, then call SpotOf.
FSpotRead ReadSpot(const FMatch& M,int I);
// Spot from the fields: Transition > Drive > Rim (<=3 m, defender close) > Post (2-4.5 m, back to
// the basket or a mismatch, stationary catch) > Perimeter.
ESpot SpotOf(const FSpotRead& S);
// The spot's valid options with weights (0 weights dropped). Sig appears only when her LT + B
// signature dribble is equipped, qualified and affordable.
TArray<FOption> Valid(const FMatch& M,int I,const FSpotRead& S);
// Weighted random among Valid options that pass Feasible, applying no-repeat and MaxShare from
// A[I].MoveLedger. Unset when nothing is feasible.
TOptional<FOption> Choose(const FMatch& M,int I,const FSpotRead& S,FRandomStream& Rolls,
                          TFunctionRef<bool(const FOption&)> Feasible);
// Write a choice into a command: ContextFamily and Take; a dribble also sets Pick, and Sig sets
// SigHeld. Move, Flick and Spin are the caller's.
void Apply(const FOption& O,FCommands& C);
// Record the final decision once (C.ContextFamily != None): ledger, plus the harness line
// "AI MOVECTX live= id= actor= hero= spot= rimM= family= take= profile= share=" when
// M.Harness || M.Audit.CourtFilm. profile is the take with the carrying hand (e.g. Quick_L).
void Commit(FMatch& M,int I,const FCommands& C);
void Commit(FMatch& M,int I,const FCommands& C,const FSpotRead& S);
}
