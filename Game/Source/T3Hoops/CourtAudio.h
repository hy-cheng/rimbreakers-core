#pragma once
#include "CoreMinimal.h"
#include "Match.h"
#include "FinalCrowd.h"
#include "MusicClock.h"

struct FMusicDirector
{
    float ContactDuck=0;
    struct FTrack
    {
        TWeakObjectPtr<class UAudioComponent> Component;
        bool Bed,Clock;
        float Age,Fade,Gain;
        bool Fading=false;
        bool Hook=false;
    };
    TArray<FTrack> Tracks;
    bool Started=false,Overtime=false;
    float IntroFade=0,Previous=0,TailSeconds=0,LastPop=0,Duck=0,Recover=0;
    FRegulationMusicClock BedClock;
    TSharedPtr<struct FMusicPlayback> Playback;
    double HitError=0,TailAge=0;
    int Restarts=0;
    FName ArenaTrack;
    float BuzzerAt=0;
    // r13 match structure ([MatchMusic]): a shared hook opener from tip-off, crossfading to another
    // hook as needed, until the arena's build-up track enters from its beginning so its crescendo
    // lands on the buzzer. Hook timing uses audio time; the build-up keeps the regulation clock.
    TArray<FName> HookPool;
    FName Hook;
    double HookStart=0, HookLength=0;
    float Crossfade=2.f;
    FName FromMenu; // The menu track sounding at match start, which the first hook crossfades out.
    static float TrackOffset(float Marker,float Duration,float Remaining)
    {
        return Marker>=Remaining && Marker<=Duration && Remaining>0 ? Marker-Remaining : -1.f;
    }
    bool Buzzer=false,WasTell=false;
    void Play(AActor* World,FName Key,float Offset,float Fade,bool Bed,bool Clock=false,float Gain=1.f,bool IsHook=false);
    // Picks the arena's build-up and the hook pool and sets the regulation clock (Regulation seconds).
    void Plan(const FString& Arena,float Regulation);
    // The hook to start now (None to carry on), given audio time Now and regulation seconds Live.
    FName NextHook(double Now,double Live,float& Duration);
    void FadeOut(float Seconds);
    void Update(AActor* World,const FMatch& M,float Dt,bool Menu=false);
    bool Report() const;
    void Stop();
};
struct FCourtMix
{
    struct FVoice
    {
        TWeakObjectPtr<class UAudioComponent> Component;
        FName Key, Group;
        int Actor;
        float Gain, Pitch;
        bool Loop, Core, Bed, FinalRoar;
    };
    DECLARE_MULTICAST_DELEGATE(FOnFinalTen);
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnRegulationSecond,int32);
    // Regulation only. Start precedes tick 10. Tick 0 marks the horn.
    FOnFinalTen OnFinalTen;
    FOnRegulationSecond OnRegulationSecond;
    FFinalCrowd Finale;
    FMusicDirector Music;
    static FName GreenCue(const FMatch& M,int Shooter);
    // The court's green-release handler: decides with GreenCue (never under Auto), logs every
    // decision as GREEN CUE, and plays the cue. Returns the key played, or None.
    FName GreenRelease(AActor* World,const FMatch& M,int Shooter,bool Auto);
    TMap<FName,TArray<int>> Recent[FMatch::MaxPlayers];
    TMap<FName,float> Next[FMatch::MaxPlayers];
    TArray<FVoice> Voices;
    float Hero = 0, Big = 0, AudioTime = 0;
    FVector At[FMatch::MaxPlayers]{};
    int VenueIndex=-1, BreakActor=0;
    float PreviousRepair=0;
    float StepDistance[FMatch::MaxPlayers]{}, ChantAt=-1;
    FName LastClip[FMatch::MaxPlayers];
    float LastPose[FMatch::MaxPlayers]{}, NextCreak[FMatch::MaxPlayers]{};
    bool Hanging[FMatch::MaxPlayers]{}, LandingPending[FMatch::MaxPlayers]{}, Fallen[FMatch::MaxPlayers]{}, Scuffed[FMatch::MaxPlayers]{};
    static bool MoveBounce(const FHooper& P,const class UAnimSequence& Seq,float Before,float Position);
    void PoseCues(AActor* World, const FMatch& M, int I, const class UAnimSequence* Seq,
                  float Position, bool Bump, bool Guard);
    void UltimateSting(AActor* World,int I);
    void Cue(AActor *World, FName Key, int I = 0, float Shift = 0, TOptional<float> FinalGain = {});
    // Tests only: records every key requested of Cue, before any world or bank lookup.
    TArray<FName>* Heard = nullptr;
    void Update(AActor *World, const FMatch &M, float Dt);
    void Reset();
};
