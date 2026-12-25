#pragma once
#include "PlayerRing.h"
#include "CardState.h"
#include "CourtSeats.h"

struct FChipLayout
{
    float Scale=1,Pitch=0,Left=0,Top=0,Width=0,Height=0;
    FChipLayout(const FPlayerRingTheme& T,int Count);
    V2 Corner(int Team,int Index) const;
    float BarTop=0,HintTop=0,HintHeight=0;
    float HintSpace(bool Ready) const { return HintHeight*(Ready ? 1.f : 1.5f); }
    float Bottom() const { return HintTop+HintSpace(false)+2*Scale; }
};

struct FPowerBurst
{
    int Segment=INDEX_NONE;
    float Start=-100;
};

struct FCompactHUD
{
    TSharedPtr<struct FThirdRailImage> Fire;
    struct FHeat
    {
        float Level=0, Last=-1;
        float Update(bool Hot,float Now)
        {
            const float Dt=Last<0 ? 0.f : FMath::Max(0.f,Now-Last);
            Last=Now;
            Level=FMath::Clamp(Level+Dt*(Hot ? 6.f : -4.f),0.f,1.f);
            return FMath::SmoothStep(0.f,1.f,Level);
        }
    } Heat[FMatch::MaxPlayers];
    static bool ShowsPower(const FMatch& Game) { return Game.TeamSize!=3; }
    FPowerBurst Burst[2];
    // Preserve the scorer and finish before Basket resets ownership and poster state.
    struct FTauntRead
    {
        int Player=INDEX_NONE, Count=0;
        bool Poster=false;
        int Blocks[FMatch::MaxPlayers]{};
        explicit FTauntRead(const FMatch& M)
        {
            if (M.TeamSize!=3) return;
            for (int I:M.Players()) Blocks[I]=M.BoxScore[I].Blocks;
            if (M.Phase!=EPlay::Dunk || !M.IsPlayer(M.Owner)) return;
            Player=M.Owner;
            Count=M.BoxScore[Player].Dunks;
            Poster=M.PosterLocked;
        }
    };
    struct FScreenBubble
    {
        int Handler=INDEX_NONE;
        float Start=-100;
        int Side=0, Icon=INDEX_NONE;
        int NextIcon=0;
        static constexpr const TCHAR* Art[]={
            TEXT("Taunt_Skull"),TEXT("Taunt_Crown"),TEXT("Taunt_Boom"),TEXT("Taunt_Flex"),
            TEXT("Taunt_Shhh"),TEXT("Taunt_Shades"),TEXT("Taunt_Yawn"),TEXT("Taunt_Peace")};
        static FString Asset(const TCHAR* Name)
        {
            return FString::Printf(TEXT("/Game/Hoops/Banners/%s.%s"),Name,Name);
        }
        void Finish(const FTauntRead& Before,const FMatch& M,float Now)
        {
            if (M.TeamSize!=3) return;
            // A paid block replaces REJECTED with a payoff, but both credit the actual blocker.
            for (int I:M.Players())
                if (M.BoxScore[I].Blocks>Before.Blocks[I]) return Taunt(I,Now);
            if (Before.Player==INDEX_NONE || M.BoxScore[Before.Player].Dunks<=Before.Count) return;
            // A contact and score can share a step. Basket preserves the poster
            // call in that case, while every ordinary made dunk replaces it with Slam.
            if (!Before.Poster && !(M.Action.Kind==EActionBanner::Poster && M.Action.Hero==Before.Player)) return;
            Taunt(Before.Player,Now);
        }
        void Taunt(int I,float Now)
        {
            Handler=I; Start=Now; Side=0;
            Icon=NextIcon;
            NextIcon=(NextIcon+1)%UE_ARRAY_COUNT(Art);
        }
        void BeforeStep(const FMatch& M,const FCommands& Input)
        {
            if (Icon!=INDEX_NONE || Handler==INDEX_NONE || M.TeamSize!=3 || !M.IsPlayer(M.Owner)) return;
            // A new RB gesture supersedes any lingering screen bubble. Keep taunts.
            const auto& C=M.LocalTeams ? M.Script[M.Owner] : Input;
            if (C.ScreenEdge || (C.Pass && C.OopHeld)) Handler=INDEX_NONE;
        }
        void Show(int I,float Now)
        {
            if (Icon==INDEX_NONE && I==Handler && Now-Start<FComicPulse::Debounce) return;
            Handler=I; Start=Now; Side=0; Icon=INDEX_NONE;
        }
        float Opacity(float Now) const
        {
            return Handler==INDEX_NONE ? 0.f : FComicPulse::Opacity(Now-Start);
        }
        static V2 Place(V2 Head,V2 Ball,V2 Screen,float Top,int Preferred=0);
        void Draw(class UCanvas* Canvas,V2 Head,V2 Ball,V2 Screen,float Top,float Now,class UTexture2D* Emoji);
    } Call;
    FCardState Cards[FMatch::MaxPlayers];
    // One slot per physical device, independent of the number of athletes.
    struct FSwitchName
    {
        int Athlete=INDEX_NONE;
        float Started=-100;
        float Read(int Next,float Now,const FPlayerRingTheme& Theme)
        {
            if (Next!=Athlete)
            {
                Started=Athlete>=0 && Next>=0 ? Now : -100;
                Athlete=Next;
            }
            if (Athlete<0 || Started<0) return 0;
            return 1.f-FMath::SmoothStep(Theme.NameSeconds-Theme.FadeSeconds,Theme.NameSeconds,Now-Started);
        }
    } Names[FCourtSeats::DeviceCount];
    struct FControlMarker
    {
        int Device=INDEX_NONE;
        float Changed=-100;
        float Scale(int Driver,float Now);
        static void ClearContact(V2& At,V2& Aim,V2 Head,V2 Extent,V2 Ball,V2 Palm);
        static V2 Anchor(V2 Head,V2 Extent,float Top,const FPlayerRingTheme& Theme,V2& Direction);
    } Markers[FMatch::MaxPlayers];
    void Arrow(class UCanvas* Canvas,const FPlayerRingTheme& Theme,int Team,V2 Center,V2 Direction,
        const FString& Label,float Scale) const;
    void Chip(class UCanvas* Canvas,const FPlayerRingTheme& Theme,const FMatch& M,
        int I,class UTexture2D* Art,bool Local,bool Target,bool HumanTeam,const struct FCourtGlyphs& Glyphs,float Age,float Denied);
    void Power(class UCanvas* Canvas,const FPlayerRingTheme& Theme,const FMatch& M,
        int Team,int Athlete,const struct FCourtGlyphs& Glyphs,float Age,float Denied) const;
};
