#pragma once
#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"
#include "TravelBands.h"

// Gameplay 9 (r13). Two offense-only systems, both data in DefaultGame.ini:
//  * [ContextDribble] picks the B dribble move from speed band and stick direction.
//  * [SigMoves] is the LT + face button Signature Move catalogue, default loadouts and edges.
// Not the RB skill, which is FMatch::Signature.
namespace SigMoves
{
enum class EMove : uint8 { Empty, Shot, Dunk, Pass, Handle, Post, Board };
// InAndOut and PushCross are the kaka team's traced 12-frame handles, DropHesitation the
// KAKA #22 drop hesitation on Hesitation's beats (Animator 18, r13).
// DoubleCross is the optional right stick's crossover on Animator 14's OB_DoubleCross take:
// a single exits at its mid apex, a flick back returns it as one double crossover.
// DirectQuick requests the existing Quick clip without a kit or context substitution.
enum class ETake : uint8 { Auto, Quick, Between, Behind, Spin, Hesitation, Back, Sig, InAndOut, PushCross, DropHesitation, DoubleCross, DirectQuick };
// Speed bands from Animator 15's walk, jog, run and sprint profiles ([TravelAnimation]).
enum class EBand : uint8 { Stand, Walk, Jog, Run, Sprint };
// Shared context picker (ContextPicker.h, DRIBBLE_FEEL.md "AI ball handler"): where the handler
// is, and the family of a choice. None is "no context decision" on a command.
enum class ESpot : uint8 { Perimeter, Rim, Post, Drive, Transition, Count };
enum class EFamily : uint8 { None, Dribble, PostUp, PumpFake, UpAndUnder, DropStep, PowerDribble, Hook,
                             PowerLay, ShoulderBump, Fadeaway, Euro, Finish, Jab, Count };
// Per-athlete, per-game tally of committed context decisions, for no-repeat and MaxShare. Key is
// the dribble take or the non-dribble family. Plain data, so FHooper copies keep it.
struct FMoveLedger
{
    static constexpr int Keys=32;
    uint16 Count[Keys]{};
    uint16 Total=0;
    int8 Last=-1;
    static int Key(EFamily F,ETake T) { return F==EFamily::Dribble ? int(T) : 16+int(F); }
};
static_assert(int(ETake::DirectQuick)<16 && 16+int(EFamily::Count)<=FMoveLedger::Keys,"FMoveLedger keys");
inline const TCHAR* SpotName(ESpot S)
{
    switch (S)
    {
    case ESpot::Rim: return TEXT("rim");
    case ESpot::Post: return TEXT("post");
    case ESpot::Drive: return TEXT("drive");
    case ESpot::Transition: return TEXT("transition");
    default: return TEXT("perimeter");
    }
}
inline const TCHAR* FamilyName(EFamily F)
{
    switch (F)
    {
    case EFamily::Dribble: return TEXT("Dribble");
    case EFamily::PostUp: return TEXT("PostUp");
    case EFamily::PumpFake: return TEXT("PumpFake");
    case EFamily::UpAndUnder: return TEXT("UpAndUnder");
    case EFamily::DropStep: return TEXT("DropStep");
    case EFamily::PowerDribble: return TEXT("PowerDribble");
    case EFamily::Hook: return TEXT("Hook");
    case EFamily::PowerLay: return TEXT("PowerLay");
    case EFamily::ShoulderBump: return TEXT("ShoulderBump");
    case EFamily::Fadeaway: return TEXT("Fadeaway");
    case EFamily::Euro: return TEXT("Euro");
    case EFamily::Finish: return TEXT("Finish");
    case EFamily::Jab: return TEXT("Jab");
    default: return TEXT("None");
    }
}

namespace Detail
{
// "(Key=Value,Key=\"Text\")" to pairs. Values never contain commas.
inline TMap<FString,FString> Row(FString Line)
{
    TMap<FString,FString> Out;
    Line.TrimStartAndEndInline();
    Line.RemoveFromStart(TEXT("("));
    Line.RemoveFromEnd(TEXT(")"));
    TArray<FString> Parts;
    Line.ParseIntoArray(Parts,TEXT(","));
    for (FString& Part : Parts)
    {
        FString Key,Value;
        if (!Part.Split(TEXT("="),&Key,&Value)) continue;
        Key.TrimStartAndEndInline();
        Value.TrimStartAndEndInline();
        Value.RemoveFromStart(TEXT("\""));
        Value.RemoveFromEnd(TEXT("\""));
        Out.Add(Key,Value);
    }
    return Out;
}
inline TArray<FString> Lines(const TCHAR* Section,const TCHAR* Key)
{
    TArray<FString> Out;
    if (GConfig) GConfig->GetArray(Section,Key,Out,GGameIni);
    return Out;
}
inline float Number(const TMap<FString,FString>& R,const TCHAR* Key,float Default)
{
    const FString* V=R.Find(Key);
    return V && !V->IsEmpty() ? FCString::Atof(**V) : Default;
}
}

inline EMove ParseMove(const FString& S)
{
    using enum EMove;
    for (EMove M:{Shot,Dunk,Pass,Handle,Post,Board})
    {
        static const TCHAR* Names[]={TEXT("Empty"),TEXT("Shot"),TEXT("Dunk"),TEXT("Pass"),TEXT("Handle"),TEXT("Post"),TEXT("Board")};
        if (S==Names[int(M)]) return M;
    }
    return Empty;
}
inline ETake ParseTake(const FString& S)
{
    using enum ETake;
    if (S==TEXT("Quick") || S==TEXT("Crossover")) return Quick;
    if (S==TEXT("Between")) return Between;
    if (S==TEXT("Behind")) return Behind;
    if (S==TEXT("Spin")) return Spin;
    if (S==TEXT("Hesitation")) return Hesitation;
    if (S==TEXT("StepBack")) return Back;
    if (S==TEXT("InAndOut")) return InAndOut;
    if (S==TEXT("PushCross")) return PushCross;
    if (S==TEXT("DropHesitation")) return DropHesitation;
    if (S==TEXT("DoubleCross")) return DoubleCross;
    if (S==TEXT("Sig")) return Sig;
    return Auto;
}
inline EBand ParseBand(const FString& S,EBand Default)
{
    static const TCHAR* Names[]={TEXT("Stand"),TEXT("Walk"),TEXT("Jog"),TEXT("Run"),TEXT("Sprint")};
    for (int N=0;N<5;++N) if (S==Names[N]) return EBand(N);
    return Default;
}

// ---------------------------------------------------------------- B context dribble

// The band whose blend dominates at this ground speed. Same profile as the walk and jog clips.
inline EBand Band(double Speed)
{
    const auto& P=TravelBands::Get();
    const float S=float(Speed);
    if (S<.5f*(.25f+.8f)) return EBand::Stand;
    if (P.Walk(S)>=.5f || S<P.WalkEnd) return EBand::Walk;
    if (P.Run(S)<.5f) return EBand::Jog;
    if (P.Sprint(S)<.5f) return EBand::Run;
    return EBand::Sprint;
}

struct FRule
{
    ETake Take=ETake::Quick;
    FName Slot;            // Kit ReplacesMove "Slot:Kit" replaces this row's move.
    bool Stick=false;      // Needs a held left stick. A neutral B only matches rows without it.
    EBand MinBand=EBand::Stand, MaxBand=EBand::Sprint;
    float MinDot=-1, MaxDot=1;   // Stick direction toward the nearest defender. 1 = at her.
    float MaxGap=100;            // Metres to the nearest defender.
    float MinRetreat=-100;       // Her speed away from the handler, m/s.
};

inline const TArray<FRule>& Rules()
{
    static const TArray<FRule> Table=[]
    {
        TArray<FRule> Out;
        for (const FString& Line : Detail::Lines(TEXT("ContextDribble"),TEXT("Rule")))
        {
            const auto R=Detail::Row(Line);
            FRule Rule;
            Rule.Take=ParseTake(R.FindRef(TEXT("Take")));
            if (Rule.Take==ETake::Auto) continue;
            Rule.Slot=FName(*R.FindRef(TEXT("Slot")));
            Rule.Stick=R.FindRef(TEXT("Stick")).ToBool();
            Rule.MinBand=ParseBand(R.FindRef(TEXT("MinBand")),EBand::Stand);
            Rule.MaxBand=ParseBand(R.FindRef(TEXT("MaxBand")),EBand::Sprint);
            Rule.MinDot=Detail::Number(R,TEXT("MinDot"),-1);
            Rule.MaxDot=Detail::Number(R,TEXT("MaxDot"),1);
            Rule.MaxGap=Detail::Number(R,TEXT("MaxGap"),100);
            Rule.MinRetreat=Detail::Number(R,TEXT("MinRetreat"),-100);
            Out.Add(Rule);
        }
        if (Out.IsEmpty() || Out.Last().Stick)
        {
            // Shipped table, kept here only so a missing ini still has a crossover.
            using enum ETake;
            using enum EBand;
            Out={
                {Back,"StepBack",true,Stand,Sprint,-1,-.5f},
                {DropHesitation,"Hesitation",true,Run,Sprint,-.5f,1,100,.65f},
                {Spin,"Spin",true,Jog,Sprint,.7f,1},
                {Behind,"Behind",true,Jog,Jog,-.5f,.7f},
                {PushCross,"Crossover",true,Run,Sprint,-.5f,.7f,1.65f},
                {Between,"Crossover",false,Stand,Jog,-1,1,1.25f},
                {Quick,"Crossover"},
            };
        }
        return Out;
    }();
    return Table;
}

// First match wins. Speed in m/s, Dot is stick toward the nearest opponent,
// Gap in metres, Retreat is her speed away from the handler.
inline const FRule& PickRule(double Speed,double Dot,double Gap,double Retreat,bool Directed)
{
    const EBand B=Band(Speed);
    for (const auto& R:Rules())
        if ((Directed || !R.Stick) && B>=R.MinBand && B<=R.MaxBand && Dot>=R.MinDot && Dot<=R.MaxDot &&
            Gap<=R.MaxGap && Retreat>=R.MinRetreat) return R;
    return Rules().Last();
}
inline ETake Pick(double Speed,double Dot,double Gap,double Retreat,bool Directed)
{
    return PickRule(Speed,Dot,Gap,Retreat,Directed).Take;
}
// The slot a take fills, for kit replacement. Quick and Between are both the crossover.
inline FName Slot(ETake Take)
{
    for (const auto& R:Rules()) if (R.Take==Take) return R.Slot;
    return Take==ETake::Auto ? FName("Crossover") : NAME_None;
}
inline bool KitReplaces(const FString& ReplacesMove,ETake Take)
{
    const FName S=Slot(Take);
    return !S.IsNone() && ReplacesMove.StartsWith(S.ToString()+TEXT(":"));
}
inline const TCHAR* TakeName(ETake Take)
{
    using enum ETake;
    switch (Take)
    {
    case Between: return TEXT("Between");
    case Behind: return TEXT("Behind");
    case Hesitation: return TEXT("Hesitation");
    case Back: return TEXT("Step_Back");
    case InAndOut: return TEXT("InAndOut");
    case PushCross: return TEXT("PushCross");
    case DropHesitation: return TEXT("Hesitation_Drop");
    case DoubleCross: return TEXT("DoubleCross"); // OB_DoubleCross_L/R names the starting hand.
    default: return TEXT("Quick");
    }
}
// The move banner, which the input display also echoes.
inline const TCHAR* EventName(ETake Take)
{
    using enum ETake;
    switch (Take)
    {
    case Between: return TEXT("BETWEEN THE LEGS");
    case Behind: return TEXT("BEHIND THE BACK");
    case Back: return TEXT("STEP BACK");
    case InAndOut: return TEXT("IN AND OUT");
    case PushCross: return TEXT("PUSH CROSS");
    default: return nullptr;
    }
}

// Traced handles that share an existing 12-frame family's beats ([ContextDribble] +Alias).
// They take its profile clip for clip, with their own hand transfer, so no DT_Rules re-bake.
struct FAlias
{
    FString Family, Base;
    bool bSwitchesHand=true;
};
inline const TArray<FAlias>& Aliases()
{
    static const TArray<FAlias> Table=[]
    {
        TArray<FAlias> Out;
        for (const FString& Line : Detail::Lines(TEXT("ContextDribble"),TEXT("Alias")))
        {
            const auto R=Detail::Row(Line);
            FAlias A{R.FindRef(TEXT("Family")),R.FindRef(TEXT("Base")),!R.Contains(TEXT("Switch")) || R.FindRef(TEXT("Switch")).ToBool()};
            if (!A.Family.IsEmpty() && !A.Base.IsEmpty()) Out.Add(A);
        }
        if (Out.IsEmpty()) Out={{TEXT("InAndOut"),TEXT("Behind"),false},{TEXT("PushCross"),TEXT("Behind"),true},
            {TEXT("Hesitation_Drop"),TEXT("Hesitation"),false}};
        return Out;
    }();
    return Table;
}

// The optional right stick's crossover take (Animator 14's double-crossover timing contract).
inline bool StickTake(FName Clip)
{
    return Clip==FName(TEXT("OB_DoubleCross_L")) || Clip==FName(TEXT("OB_DoubleCross_R"));
}

inline const TCHAR* BandName(EBand B)
{
    static const TCHAR* Names[]={TEXT("Stand"),TEXT("Walk"),TEXT("Jog"),TEXT("Run"),TEXT("Sprint")};
    return Names[int(B)];
}

// ---------------------------------------------------------------- LT + face Signature Moves

// One equippable move. A loadout names moves by Id, so unlocks only add rows.
struct FMove
{
    FName Id;
    EMove Kind=EMove::Empty;
    FName Clip;            // Its own animation. None keeps the normal take with the edge.
    float MinHandle=0;     // Equip requirement, also checked at use.
    // Handle moves that play a whole authored dribble (Clip) from the right hand.
    int EndFrame=0, PushFrame=0, PullFrame=0;
    FName Base;            // Handle profile that lends fumble and exit data.
    bool AnkleBreaker=false; // A won read always plays the severe bite.
    ETake Take=ETake::Auto;  // Handle moves without a Clip: the traced take LT + B plays instead.
};
struct FSlots
{
    EMove X{}, A{}, B{}, Y{};
    FName XId, AId, BId, YId;
    float Cost=15.f;
    FName IdFor(EMove Kind) const
    {
        return Kind==EMove::Empty ? NAME_None : X==Kind ? XId : A==Kind ? AId : B==Kind ? BId : Y==Kind ? YId : NAME_None;
    }
};
// Modest edges, never POWER.
struct FEdges
{
    float Cost=15, ShotPct=4, PosterFuel=20, PassRate=1.1f, HandleOdds=5, PostPower=6;
    int BoardFrames=6;
};

struct FCatalogue
{
    FEdges Edges;
    TArray<FMove> Moves;
    TMap<FName,FSlots> Loadouts;
    const FMove* Find(FName Id) const { return Moves.FindByPredicate([Id](const FMove& M){ return M.Id==Id; }); }
};

inline const FCatalogue& Catalogue()
{
    static const FCatalogue Data=[]
    {
        FCatalogue C;
        if (GConfig)
        {
            const TCHAR* S=TEXT("SigMoves");
            GConfig->GetFloat(S,TEXT("Cost"),C.Edges.Cost,GGameIni);
            GConfig->GetFloat(S,TEXT("ShotPct"),C.Edges.ShotPct,GGameIni);
            GConfig->GetFloat(S,TEXT("PosterFuel"),C.Edges.PosterFuel,GGameIni);
            GConfig->GetFloat(S,TEXT("PassRate"),C.Edges.PassRate,GGameIni);
            GConfig->GetFloat(S,TEXT("HandleOdds"),C.Edges.HandleOdds,GGameIni);
            GConfig->GetFloat(S,TEXT("PostPower"),C.Edges.PostPower,GGameIni);
            GConfig->GetInt(S,TEXT("BoardFrames"),C.Edges.BoardFrames,GGameIni);
        }
        for (const FString& Line : Detail::Lines(TEXT("SigMoves"),TEXT("Move")))
        {
            const auto R=Detail::Row(Line);
            FMove M;
            M.Id=FName(*R.FindRef(TEXT("Id")));
            M.Kind=ParseMove(R.FindRef(TEXT("Kind")));
            M.Clip=FName(*R.FindRef(TEXT("Clip")));
            M.MinHandle=Detail::Number(R,TEXT("MinHandle"),0);
            M.EndFrame=int(Detail::Number(R,TEXT("EndFrame"),0));
            M.PushFrame=int(Detail::Number(R,TEXT("PushFrame"),0));
            M.PullFrame=int(Detail::Number(R,TEXT("PullFrame"),0));
            M.Base=FName(*R.FindRef(TEXT("Base")));
            M.AnkleBreaker=R.FindRef(TEXT("AnkleBreaker")).ToBool();
            M.Take=ParseTake(R.FindRef(TEXT("Take")));
            if (!M.Id.IsNone() && M.Kind!=EMove::Empty) C.Moves.Add(M);
        }
        for (const FString& Line : Detail::Lines(TEXT("SigMoves"),TEXT("Loadout")))
        {
            const auto R=Detail::Row(Line);
            FSlots L;
            L.Cost=C.Edges.Cost;
            auto Fill=[&](const TCHAR* Key,EMove& Kind,FName& Id)
            {
                const FMove* M=C.Find(FName(*R.FindRef(Key)));
                if (M) { Kind=M->Kind; Id=M->Id; }
            };
            Fill(TEXT("X"),L.X,L.XId);
            Fill(TEXT("A"),L.A,L.AId);
            Fill(TEXT("B"),L.B,L.BId);
            Fill(TEXT("Y"),L.Y,L.YId);
            const FName Hero(*R.FindRef(TEXT("Hero")));
            if (!Hero.IsNone()) C.Loadouts.Add(Hero,L);
        }
        return C;
    }();
    return Data;
}

inline const FEdges& Edges() { return Catalogue().Edges; }
inline const FMove* FindMove(FName Id) { return Catalogue().Find(Id); }
// The move's own animation, or the reused take its presentation branch already times.
inline FName ClipFor(FName Id,FName Fallback)
{
    const FMove* M=FindMove(Id);
    return M && !M->Clip.IsNone() ? M->Clip : Fallback;
}

// Each hero's default loadout. Equipping later overrides it per seat (FMatch::SigEquip).
inline FSlots Defaults(FName Id)
{
    if (const FSlots* L=Catalogue().Loadouts.Find(Id)) return *L;
    FSlots Empty;
    Empty.Cost=Edges().Cost;
    return Empty;
}
// A take only a Handle Signature Move requests (InAndOut): unpaid, it is the crossover.
inline bool SignatureOnly(ETake Take)
{
    if (!Slot(Take).IsNone()) return false;
    for (const FMove& M : Catalogue().Moves) if (M.Kind==EMove::Handle && M.Take==Take) return true;
    return false;
}
// Equip rule for a future loadout screen: the move exists, sits in its button and the hero qualifies.
inline bool CanEquip(FName Move,TCHAR Button,float Handle)
{
    const FMove* M=FindMove(Move);
    if (!M || Handle<M->MinHandle) return false;
    switch (Button)
    {
    case 'X': return M->Kind==EMove::Shot || M->Kind==EMove::Dunk;
    case 'A': return M->Kind==EMove::Pass;
    case 'B': return M->Kind==EMove::Handle;
    case 'Y': return M->Kind==EMove::Post || M->Kind==EMove::Board;
    default: return false;
    }
}
inline const TCHAR* Label(EMove Move)
{
    using enum EMove;
    switch (Move)
    {
    case Shot: return TEXT("SIGNATURE SHOT");
    case Dunk: return TEXT("SIGNATURE DUNK");
    case Pass: return TEXT("SIGNATURE PASS");
    case Handle: return TEXT("SIGNATURE DRIBBLE");
    case Post: return TEXT("SIGNATURE POST");
    case Board: return TEXT("SIGNATURE REBOUND");
    default: return TEXT("");
    }
}
}
