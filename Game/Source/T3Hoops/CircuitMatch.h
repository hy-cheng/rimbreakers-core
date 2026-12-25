#pragma once
#include "CircuitRun.h"
#include "Match.h"

// Optional mechanics adapter. Sources are athlete table keys. Never change the wielder's Id.
struct FCircuitKit
{
    FName Skills[2],Techniques[2],Trait;
    int Empowered=INDEX_NONE;
    TArray<FString> Modifiers;
};

struct FCircuitMatch
{
    DECLARE_DELEGATE_ThreeParams(FApplyKit,FMatch&,int,const FCircuitKit&);
    static FApplyKit ApplyKit;
    FCircuitKit Kits[4];
    TArray<FString> Rules;
    FString Court;
    bool Riptide=false, SavedRail[4]{};
    float Extra[4]{}, HotUntil[4]{};
    int BaseCost[4]{}, First[2]{}, ExtraUse[4]{}, LastUse[4]{};
    bool Has(int I,const FString& Id) const { return Kits[I].Modifiers.Contains(Id); }
    void Start(FMatch& M,const FCircuitRun& Run,bool Cpu);
    void Step(FMatch& M,float Dt,FCommands Input);
    static void Rate(FAthleteRow& D,int Tier,int Offset,FName Stat=NAME_None);
};
