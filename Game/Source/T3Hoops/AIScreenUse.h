#pragma once
#include "CoreMinimal.h"

struct FMatch;
struct FIntent;
namespace HoopsAI
{
struct FPlanRead;
// One encounter per screener. Keep the original chaser through a switch.
struct FScreenUse
{
    int Trip=-1, User=-1, Guard=-1, Ball=-1, Result=-1;
    float At=-1, Passed=-1, Still=-1, Before=0, Clearance=0;
    FVector2D Axis{}, Side{};
    // A rolling player no longer occupies the gate the handler is turning through.
    FVector2D Plant{};
    float ReleaseAt=-1;
    bool Human=false, Rejected=false, Reported=false, Switched=false;
    bool Active(int Id) const { return Trip==Id && User>=0; }
};
namespace ScreenUse
{
inline constexpr float NearM=2.f, BurstS=.32f, PlantS=.10f;
inline constexpr float MaxHoldS=1.10f, ApproachCapS=1.75f, ChaseS=.22f;
inline constexpr float HipGapM=.40f, MaxGapM=.75f, ShowM=.4f, ExitM=2.2f;
void Track(FMatch& G);
bool PlantedPose(const FMatch& G,int Setter);
bool Planted(const FMatch& G,int Setter);
int HipChaser(const FMatch& G,const FIntent& Plan);
bool HasChaser(const FMatch& View,int Setter);
bool StillContested(const FMatch& G,const FMatch& View,int Setter);
bool Hold(const FMatch& G,const FMatch& View,int Setter);
void OpenPassWindow(FMatch& G,int Setter,int Guard);
bool Releasing(const FMatch& G,int Setter);
bool Sagging(const FMatch& M,const FScreenUse& Pick,FVector2D Plant);
bool Route(FMatch& G,const FPlanRead& Read);
bool Chasing(const FMatch& G,int Screen,int Guard);
}
}
