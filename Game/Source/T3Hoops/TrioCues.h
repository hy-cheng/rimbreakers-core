#pragma once
#include "Match.h"

// Shared normalized portrait crop for player chips and result cards.
V2 WinnerUV(FName Id,V2 UV);

// One frame, in DrawHUD's logical coordinates. The host owns projection, input
// routing and collision checks for the temporary receiver and control names.
struct FTrioCues
{
    struct FFrame
    {
        FCommands Intent; // Owner's routed world-space command
        bool Controlled[FMatch::MaxPlayers]{};
        V2 Feet[FMatch::MaxPlayers]{};
        FBox2D Strip[FMatch::MaxPlayers]{};
        FBox2D FloorArea, Score;
        TArray<FBox2D>* Occupied=nullptr;
    };
    struct FSlot
    {
        FString CardLabel;
        int Mark=INDEX_NONE;
        int SignatureLeft=0, UltimateLeft=0;
        bool Controlled=false, OnScreen=false;
        bool Screen=false, Roll=false;
    };
    FSlot Slot[FMatch::MaxPlayers];
    int Target=INDEX_NONE;
    bool Committed=false,Oop=false;
    int Preview() const { return Committed ? INDEX_NONE : Target; }
    bool Highlight(int I) const { return Target!=INDEX_NONE && I==Target; }
    // World-space rings read the same targeting and assignments as DrawHUD
    // without projecting feet, formatting surnames or reserving screen space.
    static FTrioCues ReadPlay(const FMatch& M,const FCommands& Intent,bool OwnerControlled);
    static FTrioCues Layout(const FMatch& M,const FFrame& Frame);

    // Reuse Results.cpp's 1920 x 1080 coordinate system, palette and painters.
    // Portrait receives a slot, logical top left, square size and stroke colour.
    struct FPaint
    {
        TFunctionRef<void(float,float,float,float,FLinearColor)> Rect;
        TFunctionRef<void(FString,float,float,float,FLinearColor,bool)> Label;
        TFunctionRef<void(float,float,float,float,FLinearColor,FLinearColor)> Banner;
        TFunctionRef<void(int,V2,float,FLinearColor)> Portrait;
        FLinearColor Gold, White, Navy, Muted, Edge;
        FLinearColor Sides[2]{};
    };
    struct FSummary
    {
        using FLine=FMatch::FBoxLine;
        FLine Lines[FMatch::MaxPlayers]{};
        int Winner=INDEX_NONE, MVP=INDEX_NONE, Rows=0, Total[2]{};
        bool Reconciled=false;
        const TCHAR* Title() const
        {
            return Winner==INDEX_NONE ? TEXT("TIE") : Winner==0 ? TEXT("HOME WINS") : TEXT("AWAY WINS");
        }
    };

    // A single verdict for the full score sheet, hero art and fallback banner.
    // Equal point totals retain the first slot on the winning side.
    template<typename TLine>
    static FSummary Summarize(const FMatch& M,const TLine (&Lines)[FMatch::MaxPlayers])
    {
        FSummary Result;
        if (M.Phase!=EPlay::Final) return Result;
        if (M.Score[0]!=M.Score[1]) Result.Winner=M.Score[0]>M.Score[1] ? 0 : 1;
        for (int I:M.Players())
        {
            const auto& L=Lines[I];
            Result.Lines[I]={L.Points,L.Dunks,L.Steals,L.Ultimates,L.Blocks};
            ++Result.Rows;
            const int Side=M.TeamOf(I);
            Result.Total[Side]+=L.Points;
            if (Side==Result.Winner && (Result.MVP==INDEX_NONE || L.Points>Lines[Result.MVP].Points))
                Result.MVP=I;
        }
        Result.Reconciled=Result.Total[0]==M.Score[0] && Result.Total[1]==M.Score[1];
        return Result;
    }
    static void DrawSummary(const FMatch& M,const FSummary& Result,const FPaint& Paint);
};
