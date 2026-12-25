#pragma once

#include "Match.h"

struct FCourtCamera;
struct FURL;

struct FTrioFront
{
    static constexpr int PerTeam=FMatch::MaxPlayers/2;
    using FPicks=int[FMatch::MaxPlayers];

    // A direct exhibition has no lobby. CPU Watch still carries a full seat code.
    static bool IsExhibition(int TeamSize,bool HasLobby) { return TeamSize==PerTeam && !HasLobby; }
    static bool ChooseFormat(int& TeamSize,int Horizontal,FCourtCamera& Camera);
    static constexpr const TCHAR* HomeTitle=TEXT("RIMBREAKERS");
    static constexpr const TCHAR* HomeLabels[]={TEXT("QUICK PLAY"),TEXT("WATCH"),TEXT("CONTROLS"),TEXT("QUIT")};
    static constexpr int HomeRows=UE_ARRAY_COUNT(HomeLabels);
    static int HomeFocus(int Row,int Vertical) { return (Row+Vertical+HomeRows)%HomeRows; }
    static FString ModeLabel(bool Watch);
    static FString ValidateLineup(TConstArrayView<FName> Ids,int Size=PerTeam);

    struct FLayout
    {
        FPicks Defaults;
        float SeatTop,SeatStep;
        float CourtLeft,CourtStep,CourtWidth,NameOffset,NameSize;
        float LoadingOffset,LoadingSize,WinnerSize;
        bool CompactCards,ShuffleCPUOnly;
        const TCHAR* FormatSuffix;
        struct FHeader
        {
            float TitleY,ModeX,ModeSize,ModeWidth,ClockX,ClockSize;
            float Left,Step,Top,Width,Height,Edge,CaptionY,CaptionSize,CaptionWidth;
        } Header;
        struct FFooter
        {
            const TCHAR* Requirement;
            float IssueY,IssueSize,IssueWidth,HelpY,HelpSize,HelpWidth;
        } Footer;
        FString Help(const struct FCourtGlyphs& Glyphs,bool AllowShuffle,bool Exhibition) const;
    };
    static const FLayout& Layout(int TeamSize);
    static void Cycle(FPicks& Picks,int Count,int Slot,int Direction,int Cards);

    // Use the HUD's already loaded hero rows in their actual card order.
    template<class THero,SIZE_T N>
    static bool Shuffle(FPicks& Picks,const THero (&Heroes)[N],int Size=PerTeam,int TeamMask=3)
    {
        const FAthleteRow* Rows[N];
        for (SIZE_T I=0;I<N;++I) Rows[I]=Heroes[I].Row;
        return ShuffleRows(Picks,Rows,Size,TeamMask);
    }

    // The venue is the level itself (Arenas[Venue]). These are the options
    // for OpenLevel with absolute travel, including on restart and rematch.
    struct FTravel
    {
        TArray<FName> Lineup;
        FString Seats;
        int TeamSize=PerTeam, Seed=0, Side=0;
        bool IsExhibition() const { return FTrioFront::IsExhibition(TeamSize,!Seats.IsEmpty()); }
        bool ContinueWatch=false;
    };
    static bool BuildTravel(const FTravel& Game,FString& Options,FString& Error);
    static bool DecodeTravel(const FURL& URL,FTravel& Game,FString& Error);

private:
    static bool ShuffleRows(FPicks& Picks,TConstArrayView<const FAthleteRow*> Rows,int Size,int TeamMask);
};
