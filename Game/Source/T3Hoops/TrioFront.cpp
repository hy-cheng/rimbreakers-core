#include "TrioFront.h"
#include "CourtGlyphs.h"
#include "CourtCamera.h"
#include "CourtSeats.h"
#include "Algo/RandomShuffle.h"
#include "Engine/EngineBaseTypes.h"

bool FTrioFront::ChooseFormat(int& TeamSize,int Horizontal,FCourtCamera& Camera)
{
    if (Horizontal) TeamSize=TeamSize==PerTeam ? 2 : PerTeam;
    if (Camera.TeamSize!=TeamSize) Camera.Load(TeamSize);
    return Horizontal!=0;
}

FString FTrioFront::ModeLabel(bool Watch)
{
    return Watch ? TEXT("WATCH    3v3") : TEXT("QUICK PLAY    3v3");
}

FString FTrioFront::FLayout::Help(const FCourtGlyphs& Glyphs,bool AllowShuffle,bool Exhibition) const
{
    const bool Pad=Glyphs.IsPad();
    FString Line=Pad ? TEXT("UP / DOWN   SLOT      LEFT / RIGHT   ATHLETE") : TEXT("W / S   SLOT      A / D   ATHLETE");
    if (AllowShuffle)
    {
        Line+=Pad ? Glyphs.Prompt(TEXT("      {Y}   ")) : TEXT("      Q   ");
        Line+=ShuffleCPUOnly ? TEXT("RANDOM CPU") : TEXT("SHUFFLE");
    }
    Line+=Pad ? Glyphs.Prompt(TEXT("      {A}   ")) : TEXT("      ENTER   ");
    Line+=Exhibition ? TEXT("PLAY") : TEXT("COURT");
    Line+=Pad ? Glyphs.Prompt(TEXT("      {B}   BACK")) : TEXT("      ESC   BACK");
    return Line;
}

const FTrioFront::FLayout& FTrioFront::Layout(int TeamSize)
{
    // Same slots, different card geometry. In 2v2 Q/Y only rolls CPU teams.
    static const FLayout Rows[]={
        {{0,8,1,9,-1,-1},363,173,178,318,290,180,26,295,32,49,false,true,TEXT(""),
            {32,65,32,260,1800,32, 62,928,62,870,34,3,79,24,387},
            {TEXT("ONE OFFENSE + ONE DEFENSE PER TEAM"),1015,22,1450,1050,24,1720}},
        {{5,8,4,3,9,6},334,122,46,254,238,151,21,370,25,32,true,false,TEXT("    /    3v3"),
            {52,64,36,570,1798,34, 64,920,110,872,52,4,138,26,600},
            {TEXT("EACH TEAM NEEDS OFFENSE AND DEFENSE. THE THIRD PICK IS OPEN."),876,27,1670,973,28,1700}}
    };
    return Rows[TeamSize==PerTeam ? 1 : 0];
}

void FTrioFront::Cycle(FPicks& Picks,int Count,int Slot,int Direction,int Cards)
{
    const auto Used=MakeArrayView(Picks,Count);
    int Candidate=Picks[Slot];
    for (int Attempt=0;Attempt<Cards;++Attempt)
    {
        Candidate=(Candidate+Direction+Cards)%Cards;
        if (!Used.Contains(Candidate)) { Picks[Slot]=Candidate; return; }
    }
}

FString FTrioFront::ValidateLineup(TConstArrayView<FName> Ids,int Size)
{
    FString Error;
    FMatch::ValidLineup(Ids,Size,&Error);
    return Error;
}

bool FTrioFront::ShuffleRows(FPicks& Picks,TConstArrayView<const FAthleteRow*> Rows,int Size,int TeamMask)
{
    if ((Size!=2 && Size!=PerTeam) || TeamMask<1 || TeamMask>3) return false;
    FPicks Next;
    for (int I=0;I<FMatch::MaxPlayers;++I) Next[I]=I<2*Size ? Picks[I] : INDEX_NONE;
    TArray<int> Available;
    for (int I=0;I<Rows.Num();++I)
        if (Rows[I] && Rows[I]->InPublicPool()) Available.Add(I);
    for (int Team=0;Team<2;++Team)
        if (!(TeamMask & (1<<Team)))
            for (int K=0;K<Size;++K) Available.Remove(Next[Team*Size+K]);
    Algo::RandomShuffle(Available);

    // Deal required roles on both sides before any open slot. Prefer fresh
    // faces, even when the previous team happened to roll first again.
    for (int K=0;K<Size;++K)
    {
        const FName Role=K==0 ? FName("Offense") : K==1 ? FName("Defense") : NAME_None;
        for (int Team=0;Team<2;++Team)
        {
            if (!(TeamMask & (1<<Team))) continue;
            const int First=Team*Size;
            const auto Previous=MakeArrayView(Picks+First,Size);
            int Index=INDEX_NONE;
            for (int J=0;J<Available.Num();++J)
            {
                const int Card=Available[J];
                if (!Role.IsNone() && Rows[Card]->Archetype!=Role) continue;
                Index=J;
                if (!Previous.Contains(Card)) break;
            }
            if (Index==INDEX_NONE) return false;
            Next[First+K]=Available[Index];
            Available.RemoveAt(Index);
        }
    }
    FName Ids[FMatch::MaxPlayers];
    for (int I=0;I<2*Size;++I)
    {
        if (!Rows.IsValidIndex(Next[I]) || !Rows[Next[I]]) return false;
        Ids[I]=Rows[Next[I]]->Id;
    }
    // Random CPU can run while a human is between two edits. Keep their
    // unfinished picks and let DraftIssue report the role they still need.
    if (TeamMask==3 && !FMatch::ValidLineup(MakeArrayView(Ids,2*Size),Size)) return false;
    for (int I=0;I<FMatch::MaxPlayers;++I) Picks[I]=Next[I];
    return true;
}

namespace TrioFrontTravel
{
FString Check(const FTrioFront::FTravel& Game,FCourtSeats& Seats)
{
    if (Game.Side!=0 && Game.Side!=1) return TEXT("CHOOSE HOME OR AWAY");
    if (Game.IsExhibition())
    {
        if (Game.ContinueWatch)
            return TEXT("CHECK THE EXHIBITION SETTINGS");
    }
    else if (!Seats.Decode(Game.Seats))
        return TEXT("CHECK THE CONTROLLER ASSIGNMENTS");
    if (Game.ContinueWatch && !Seats.Watching()) return TEXT("AUTO-CONTINUE IS ONLY AVAILABLE IN WATCH");
    return FTrioFront::ValidateLineup(Game.Lineup,Game.TeamSize);
}

bool ReadInt(const FURL& URL,const TCHAR* Key,int& Value)
{
    const TCHAR* Text=URL.GetOption(Key,nullptr);
    return Text && LexTryParseString(Value,Text) && FString::FromInt(Value)==Text;
}
}

bool FTrioFront::BuildTravel(const FTravel& Game,FString& Options,FString& Error)
{
    Options.Reset();
    if (Game.TeamSize!=2 && Game.TeamSize!=PerTeam)
    {
        Error=TEXT("CHOOSE A MATCH FORMAT");
        return false;
    }
    FCourtSeats Seats(Game.TeamSize);
    Error=TrioFrontTravel::Check(Game,Seats);
    if (!Error.IsEmpty()) return false;

    const FString Draft=FString::JoinBy(Game.Lineup,TEXT(","),[](FName Id){ return Id.ToString(); });
    if (Game.TeamSize==PerTeam && !Game.IsExhibition()) Options=TEXT("Trio?");
    Options+=FString::Printf(TEXT("Side=%d?GameSeed=%d?Draft=%s"),Game.Side,Game.Seed,*Draft);
    if (Game.IsExhibition()) Options+=TEXT("?Exhibition");
    else Options+=TEXT("?Seats=")+Seats.Encode();
    if (Game.ContinueWatch) Options+=TEXT("?ContinueWatch");
    return true;
}

bool FTrioFront::DecodeTravel(const FURL& URL,FTravel& Game,FString& Error)
{
    // Never overwrite a draft being edited with a partial decode.
    FTravel Next;
    // FURL::HasOption also accepts "Flag=value". Only a bare ContinueWatch
    // means the spectator opted in, so never treat ContinueWatch=0 as true.
    const bool Trio=URL.Op.Contains(TEXT("Trio"));
    const bool Direct=URL.Op.Contains(TEXT("Exhibition"));
    Next.TeamSize=(Trio || Direct) ? PerTeam : 2;
    Next.Seats=URL.GetOption(TEXT("Seats="),TEXT(""));
    if (!URL.Valid || (Trio && Direct) || URL.HasOption(TEXT("Trio=")) ||
        URL.HasOption(TEXT("Exhibition=")) || (Direct && URL.HasOption(TEXT("Seats"))) ||
        Direct!=Next.IsExhibition() ||
        URL.HasOption(TEXT("ContinueWatch=")) ||
        !TrioFrontTravel::ReadInt(URL,TEXT("Side="),Next.Side) ||
        !TrioFrontTravel::ReadInt(URL,TEXT("GameSeed="),Next.Seed))
    {
        Error=TEXT("CHECK THE MATCH SETTINGS");
        return false;
    }
    Next.ContinueWatch=URL.HasOption(TEXT("ContinueWatch"));
    TArray<FString> Tokens;
    FString(URL.GetOption(TEXT("Draft="),TEXT(""))).ParseIntoArray(Tokens,TEXT(","),false);
    for (const FString& Token:Tokens)
        Next.Lineup.Add(Token.Len()<NAME_SIZE ? FName(*Token) : NAME_None);

    FCourtSeats Seats(Next.TeamSize);
    Error=TrioFrontTravel::Check(Next,Seats);
    if (!Error.IsEmpty()) return false;
    if (!Next.IsExhibition()) Next.Seats=Seats.Encode();
    Game=MoveTemp(Next);
    return true;
}
