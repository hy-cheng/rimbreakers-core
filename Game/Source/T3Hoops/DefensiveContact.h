#pragma once
#include "CoreMinimal.h"

struct FMatch;
struct FCommands;

struct FDefensiveTouch
{
    FName Clip, HipSocket;
    FVector HipTarget{};
    int Other=-1, Guarded=-1, JammedBy=-1;
    bool Left=false, Driving=false;
    float Age=0, Weight=0, Eligible=0, CheckLeft=0, Rest=0, JoltLeft=0, Deflect=0;
    uint32 Checks=0, Jams=0;
    TArray<float,TInlineAllocator<6>> Cooldowns;

    bool Checking() const { return !HipSocket.IsNone(); }
    void Release();
};

namespace DefensiveContact
{
    void Tick(FMatch& M,float Dt);
    bool Attached(const FMatch& M,int H,int D);
    void DriveStart(FMatch& M,int H,FVector2D Intent);
    bool BlowBy(FMatch& M,int H,int D,bool Attached);
    void Cut(FMatch& M,int I,FVector2D Velocity);
    FVector2D Travel(const FMatch& M,int I,FVector2D Delta);
#if WITH_EDITOR
    void Proof(FMatch& M,int I,FCommands& C);
#endif
}
