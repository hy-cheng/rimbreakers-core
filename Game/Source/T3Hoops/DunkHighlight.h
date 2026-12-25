#pragma once
#include "CoreMinimal.h"
struct FMatch;

// Presentation only. Kept per view, outside FMatch and its replay RNG streams.
struct FDunkHighlight
{
    bool Enabled=true, Visible=false, HoldSlamPose=false, Poster=false, Chosen=false, InDunk=false;
    float NearbyOpponentM=2.75f;
    float PowerChance=.32f, ShowpieceBonus=.18f, LongBonus=.12f, LongTakeoffM=4.5f;
    float CooldownS=20, FovDeg=45, ReturnS=.34f;
    int Actor=INDEX_NONE, Trip=INDEX_NONE, Sequence=0, SeenPosters=0;
    double LastStart=-1.e6, LastLive=0, Weight=0, Yaw=0, Radius=0;
    float TouchdownAge=-1;
    FVector Focus{};
    FRandomStream Draw;

    void Load();
    double Chance(const FMatch& M) const;
    bool Update(const FMatch& M,bool Local,bool Defender);
    void Stop() { Visible=HoldSlamPose=false; Weight=0; TouchdownAge=-1; Chosen=false; }
};
