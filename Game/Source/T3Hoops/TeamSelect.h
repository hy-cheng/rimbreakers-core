#pragma once
#include "TrioFront.h"
#include "FrameMods.h"

// Picks stay in travel order. Only the occupied prefix of each side is committed.
struct FTeamSelect
{
    // Draft rows come directly from the roster. Match rows already include frame tuning.
    static int32 CardHandle(const FAthleteRow& D)
    {
        return D.Id=="james" ? D.Handle : EffectiveHandle(D.Handle,D.AppliesHandlePenalty(IsForwardHero(D.Id)));
    }

    // Keep roster indices stable for portraits, picks and match travel.
    static bool Visible(const FAthleteRow* Row) { return Row && Row->InPublicPool(); }

    template<class T,SIZE_T N>
    static int NextVisible(const T (&Roster)[N],int Index,int Direction)
    {
        for (int J=0;J<int(N);++J)
        {
            Index=(Index+Direction+int(N))%int(N);
            if (Visible(Roster[Index].Row)) return Index;
        }
        return INDEX_NONE;
    }

    template<class T,SIZE_T N>
    static TArray<int> CinematicPool(const T (&Roster)[N])
    {
        TArray<int> Result;
        for (int J=0;J<int(N);++J)
            if (Visible(Roster[J].Row)) Result.Add(J);
        return Result;
    }

    static constexpr int Size=FTrioFront::PerTeam;
    int Count[2]={};
    int Focus[2]={0,11},HomePad=0,AwayPad=INDEX_NONE;
    bool Both=false,Ready[2]={};
    int SoloSide=0,Steps=0;
    float Browse=0;
    FString Error[2];
    bool Complete() const { return Count[0]==Size && Count[1]==Size; }
    bool CPU() const { return AwayPad<0 && !Both; }
    int Picker(int Team) const { return Team && AwayPad>=0 ? AwayPad : HomePad; }
    void Confirm(int Team) { Ready[Team]=Count[Team]==Size; }
    bool Contains(const FTrioFront::FPicks& Picks,int Team,int Hero) const
    {
        return MakeArrayView(Picks+Team*Size,Count[Team]).Contains(Hero);
    }
    bool Undo(int Team)
    {
        if (Ready[Team]) { Ready[Team]=false; return true; }
        if (!Count[Team]) return false;
        --Count[Team];
        return true;
    }
    template<class T,SIZE_T N>
    bool CanPick(const FTrioFront::FPicks& Picks,const T (&Roster)[N],int Team,int Hero) const
    {
        const int First=Team*Size;
        if (Hero<0 || Hero>=int(N) || !Visible(Roster[Hero].Row)) return false;
        if (Count[Team]>=Size || Contains(Picks,Team,Hero)) return false;
        // A flex pick must leave a legal matchup under the existing match rules.
        if (Count[Team]<Size-1) return true;
        for (int K=0;K<Count[Team];++K)
            if (Roster[Picks[First+K]].Row->Archetype!=Roster[Hero].Row->Archetype) return true;
        return false;
    }
    template<class T,SIZE_T N>
    bool Pick(FTrioFront::FPicks& Picks,const T (&Roster)[N],int Team,bool Random)
    {
        if (Count[Team]>=Size) return false;
        int Chosen=Focus[Team];
        if (Random)
        {
            TArray<int,TInlineAllocator<N>> Choices;
            for (int J=0;J<int(N);++J)
                if (CanPick(Picks,Roster,Team,J)) Choices.Add(J);
            if (!Choices.Num()) return false;
            Chosen=Choices[FMath::RandHelper(Choices.Num())];
        }
        else if (!CanPick(Picks,Roster,Team,Chosen)) return false;
        Picks[Team*Size+Count[Team]++]=Chosen;
        Focus[Team]=Chosen;
        return true;
    }
    template<class T,SIZE_T N>
    void BrowseCPU(FTrioFront::FPicks& Picks,const T (&Roster)[N],float Dt)
    {
        if (!CPU() || Ready[1]) return;
        if (Count[1]==Size) { Confirm(1); return; }
        Browse-=Dt;
        if (Browse>0) return;
        Browse=.33f;
        if (Steps==0) Steps=FMath::RandRange(3,7);
        if (--Steps==0 && Pick(Picks,Roster,1,false))
        {
            Browse=.65f;
            Confirm(1);
        }
        else
        {
            if (Steps==0) Steps=1; // Advance to the next legal choice.
            Focus[1]=NextVisible(Roster,Focus[1],1);
        }
    }
};
