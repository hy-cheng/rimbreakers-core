#pragma once
#include "CoreMinimal.h"

#include "FinishPicker.h"

namespace PowerDunks
{
struct FLimits
{
    bool Enabled=true;
    float PowerM=3.5f,FreeBigM=2.2f,FreeSmallM=1.45f,ExpandedM=0;
    // Turbo drive rule: inside this rim distance a rim attack finishes with a dunk or layup.
    float RimAttackM=4.75f, MidDriveM=7.f, EuroTravelM=2.4f, FrontGuardM=1.6f;
    int LongRating=82;
    TArray<FString> LongClips;
    TArray<FString> GroundClips; // Never an alley-oop finish.
    void Load(float Radius);
};

struct FTake
{
    const TCHAR* Clip;
    double Angle, Tolerance, Slow, Fast, Weight, NearM, FarM;
    // Authored frames in PowerDunks_v1.json, also used for seek playback.
    int Gather, Takeoff, Apex, Release;
};
// PowerDunks_v1 approach preferences. Runtime bands use simulated forward
// travel and the authored lateral curve, lift and hand-to-rim contact.
// The weight and distance columns are base draw weight, minimum and maximum launch metres.
inline constexpr FTake Takes[] = {
    {TEXT("Power_Split_Tomahawk"), 24, 25, 5.0, 10.5, 1, 2.85, 6.8, 2, 12, 24, 39},
    {TEXT("Power_High_Ball"), -26, 25, 4, 9, 4, 2.8, 5.6, 2, 13, 24, 37},
    {TEXT("Power_Crowd_Hammer"), 0, 25, 2.5, 7.8, 1, 2.9, 5.4, 2, 14, 25, 40},
    {TEXT("Power_Breakaway_Swing"), 38, 25, 6.3, 11, 1, 2.9, 7.6, 2, 12, 25, 41},
    {TEXT("Power_Inside_Clutch"), -15, 25, 3.8, 8.4, 4, 2.8, 5.5, 2, 13, 24, 39},
    {TEXT("Power_Off_Axis"), -40, 25, 4.6, 9.7, 1, 2.8, 6.3, 2, 14, 26, 40},
    {TEXT("Power_Long_Lever"), 5, 25, 6, 11, 1, 2.9, 7.8, 2, 12, 25, 42},
    {TEXT("Power_Drop_Step"), -33, 25, 2.2, 7.4, 1, 2.5, 5.2, 2, 15, 25, 39},
};
inline constexpr int Count = UE_ARRAY_COUNT(Takes);
inline constexpr int BreakawaySwing = 3; // Power_Breakaway_Swing in Takes

struct FBind
{
    const FVector *Attack, *Block, *Socket;
    FVector CatchM[3]; // Right, left, both. Masked ball socket at the dunk apex.
};
struct FTiming
{
    const TCHAR *Clip, *BlockClip;
    double NearM, FarM, Weight, RimM, Takeoff, Apex, Contact, Hang, Land, End, Impact, Sync, Yaw;
    int LastFrame;
    FVector PairOrigin;
    FBind Rig[2];

    // Start is rim-aligned. Preserve the planted stride, then remove the
    // remaining origin offset in the air before the two actors touch.
    double OriginWeight(double Time) const
    {
        return 1-FMath::SmoothStep(Takeoff,FMath::Min(Impact,Contact),Time);
    }
    FVector Root(bool Forward, double Time, bool Block=false) const
    {
        const auto& B=Rig[Forward];
        const auto* Track=Block ? B.Block : B.Attack;
        const double Frame=FMath::Clamp((Time+(Block?Sync:0))*30.,0.,double(LastFrame));
        const int K=int(Frame);
        return FMath::Lerp(Track[K],Track[FMath::Min(K+1,LastFrame)],Frame-K);
    }
    FVector World(FVector2D Start,FVector2D Dir,bool Forward,double Time,bool Block=false) const;
    FVector Ball(FVector2D Start,FVector2D Dir,bool Forward,double Time,FVector2D Origin) const;
};
const FTiming* Timing(int Index);
// The active track named Clip whose takeoff band holds Distance, or -1 (Signature dunks).
int TrackFor(FName Clip,double Distance);
float PowerRadius(float Base);
FName ClipName(int Index);
int Pick(double Angle,double Speed,double Distance,const FFinishHistory& History,FRandomStream& Stream,
         bool LegacyPair=false,bool Protected=false,const TFunction<bool(const FTiming&)>& Eligible={});
}
