#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "CircuitRun.generated.h"

USTRUCT()
struct FCircuitNode
{
    GENERATED_BODY()
    UPROPERTY() FString Kind;
    UPROPERTY() FString Court;
    UPROPERTY() FString Boss;
    UPROPERTY() int32 Tier=0;
    UPROPERTY() int32 Offset=0;
    UPROPERTY() int32 Budget=0;
    UPROPERTY() int32 Mods=0;
    UPROPERTY() TArray<FString> Rivals;
    UPROPERTY() TArray<FString> Cards;
    UPROPERTY() TArray<FString> Relics;
    UPROPERTY() TArray<FString> Rules;
    FString Describe(bool Extra=true) const;
};

USTRUCT()
struct FCircuitRun
{
    GENERATED_BODY()
    UPROPERTY() int32 Seed=0;
    UPROPERTY() int32 Level=1;
    UPROPERTY() int32 Stop=0;
    UPROPERTY() int32 Wins=0;
    UPROPERTY() int32 Credits=0;
    UPROPERTY() int32 Stamps=0;
    UPROPERTY() int32 Packs=0;
    UPROPERTY() int32 Branch=0;
    UPROPERTY() int32 Hype=0;
    UPROPERTY() int32 Rerolls=0;
    UPROPERTY() int32 RestChoice=0;
    UPROPERTY() bool Redraft=false;
    UPROPERTY() bool Sponsor=false;
    UPROPERTY() bool Callout=false;
    UPROPERTY() bool Upgraded=false;
    UPROPERTY() bool Scouted=false;
    UPROPERTY() bool Conditions=true;
    UPROPERTY() FString Page="Hub";
    UPROPERTY() FString Back;
    UPROPERTY() FString Event;
    UPROPERTY() FString Practice;
    UPROPERTY() FString Stat;
    UPROPERTY() FString Result;
    UPROPERTY() TArray<FString> Deal;
    UPROPERTY() TArray<FString> Roster;
    UPROPERTY() TArray<FString> Bag;
    UPROPERTY() TArray<FString> Mods;
    UPROPERTY() TArray<FString> Offers;
    UPROPERTY() TArray<FString> Sold;
    UPROPERTY() TArray<FString> Bosses;
    UPROPERTY() TMap<FString,int32> Tier;
    UPROPERTY() TMap<FString,FString> Slots;
    UPROPERTY() TMap<FString,int32>  Revisions;
    int Leg() const { return Stop/5+1; }
    int Effect(const FString& Key) const;
    FRandomStream Random(int Salt) const;
    TArray<FCircuitNode> Map(int At) const;
    FCircuitNode Current() const {return Map(Stop)[Branch];}
    void Draft();
    void Sign(const FString& Id);
    bool Equip(const FString& Who,const FString& Card,int Side);
    void Advance();
    int Price(const FString& Id) const;
};

UCLASS()
class UCircuitSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() FCircuitRun Run;
    UPROPERTY() int32 Wins=0;
    UPROPERTY() int32 Stamps=0;
    UPROPERTY() int32 Highest=1;
    UPROPERTY() int32 Dry=0;
    UPROPERTY() int32 Opened=0;
    UPROPERTY() int32 Frames=0;
    UPROPERTY() int32 Level=1;
    UPROPERTY() bool Conditions=true;
    UPROPERTY() TArray<FString> Owned;
    UPROPERTY() TArray<FString> Queue;
    UPROPERTY() TArray<FString> Guarantees;
    UPROPERTY() TArray<FString> Defeated;
    UPROPERTY() TArray<FString> Locker;
    UPROPERTY() TArray<FString> Reveals;
    UPROPERTY() TArray<FString> Cleared;
    static UCircuitSave* Read();
    bool Write();
    void Initialize();
    void Begin(int Seed);
    void Deal();
    void Grant(const FString& Id);
    void OpenPack();
    void Finish(int Home,int Away);
    void Enter(int Branch);
    void Stock();
    void Picks(int Count,int Minimum,bool Mods);
    void Reward();
    FString Draw(FRandomStream& Random,TArray<FString> Pool,int Rank) const;
    TArray<FString> Pool(bool Mods) const;
    FString Odds() const;
};
