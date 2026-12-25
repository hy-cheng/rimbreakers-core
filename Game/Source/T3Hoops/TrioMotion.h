#pragma once

#include "CoreMinimal.h"
#include "TrioMotion.generated.h"

struct FCourtRules;
struct FMatch;
enum class ERoute;

// Companion to the same key in MoveTiming. The root and duration live there.
// Off-ball markers run at authored speed, independent of HandleMoveTimeScale.
USTRUCT()
struct FTrioTiming
{
    GENERATED_BODY()
    UPROPERTY() FName Pair;
    UPROPERTY() float ContactS=0;
    UPROPERTY() float HoldS=0;
    UPROPERTY() float ReleaseS=0;
    UPROPERTY() float BlendInS=0;
    UPROPERTY() float BlendOutS=0;
    UPROPERTY() bool Loop=false;
    UPROPERTY() TArray<uint8> Plants;
    static constexpr int Hz=30;
    float RecoverS() const { return float(Plants.Num()-1)/Hz; }
    uint8 PlantMaskAt(float Seconds,bool Mirror) const;
};

struct FTrioMotion
{
    using FProfiles=TMap<FName,FTrioTiming>;
    const FMatch& Match;
    const FProfiles& Profiles;
    static bool Enabled(const FMatch& M);
    FTrioMotion(const FMatch& Game,const FProfiles& Data) : Match(Game), Profiles(Data) {}

#if WITH_EDITOR
    static bool ReadProfiles(FCourtRules& Rules,FProfiles& Out);
    static bool ReadProfiles(FCourtRules& Rules,FProfiles& Out,const FString& Json,
                             TFunctionRef<bool(FName,bool)> HasBind);
#endif

    // Requests are issued by the play owner. Only pass Impact from a confirmed
    // sweep and only pass a seal while Glass still owns this pair.
    enum class EScreen { Set, Over, Under, Impact };
    enum class EAction { Route, Screen, Over, Under, Impact, Seal, SpinOff };
    struct FCue
    {
        EAction Action=EAction::Route;
        int Actor=INDEX_NONE, Target=INDEX_NONE, Possession=INDEX_NONE;
        FVector2D Forward{}; // frozen at entry, both box partners face the rim
        bool Interrupted=false, Mirror=false;
        float DistanceM=0; // distance since entering the jog
        float ExitS=-1; // elapsed since ordinary early exit, e.g. help reversal
    };
    struct FPose
    {
        FName Clip;
        float NormalizedTime=0, Blend=0;
        uint8 PlantMask=0;
        bool ForwardRig=false, Mirror=false;
        FVector2D RootM{}; // reference from entry, never add to the simulated actor
        FVector2D Forward{};
        bool Planted(int Foot) const { return (PlantMask & (1<<Foot))!=0; }
        // Profiles use l,r. FStrideProxy visits foot_r first, then foot_l.
        bool StridePlanted(int Side) const { return Planted(1-Side); }
    };
    // One per visual rig. The play owner may switch the defender's assignment
    // before a confirmed bump has recovered. This never enters the simulation.
    struct FPlayback
    {
        FCue Impact;
        float ImpactAt=0, LastTime=-1, JoinedAt=-1;
        int Slot=INDEX_NONE, Possession=INDEX_NONE;
        FName LastClip;
        FVector2D Touchdown[2]{};
        uint8 LastPlants=0;
        float ReleasedAt=-1;
    };

    FPose ScreenImpact(int Slot) const;
    FCue RequestScreen(int Screener,int Target,EScreen Response=EScreen::Set) const;
    FCue RequestBoxOut(int Inside,int Rival) const;
    bool ContinueSpinOff(int Slot,const FCue& Cue,float AgeS) const;
    FCue RequestRoute(int Slot) const;
    // AgeS is elapsed since the request (since impact for a hit or seal).
    // Consume an empty Clip as normal stride. Real input or a grip cuts immediately.
    FPose Sample(int Slot,ERoute Route,const FCue& Cue,float AgeS,bool ForwardRig) const;
    // Read the current AI / human-call publication. Pairs keep their old stride.
    FPose Sample(int Slot,FPlayback& Playback) const;

private:
    bool Available(int Slot) const;
};
