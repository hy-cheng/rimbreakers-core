#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MusicPlayer.generated.h"

class UAudioComponent;

// One music player for the whole game (studio head, 18 Dec: only one music track plays at a time).
// Menu, Team Select, match bed, overtime and results all request their track here. A request for
// the track already playing does nothing; a new track crossfades from the current one, and at most
// one outgoing track is still fading. A short sting (the Ultimate hit) is a separate single slot.
struct FMusicRequest
{
    float Offset=0;                 // Start position in seconds.
    float Fade=1.f;                 // Crossfade from the current track. 0 cuts it.
    float Volume=.631f;             // Initial volume multiplier.
    bool OwnFade=true;              // The player fades the new track in. False: the caller ramps it.
    bool Persist=false;             // Keeps playing across OpenLevel (boot and menu music).
    const UObject* Context=nullptr; // World context. A non-persistent track stops with this actor.
    TFunction<void(UAudioComponent&)> Setup; // Bind callbacks before playback starts.
};

// Bookkeeping for the current track, at most one outgoing track and one sting. Engine free, so the
// units lane (-nosound) can drive it with a fake backend.
struct FMusicDeck
{
    static constexpr float Crossfade=1.f;
    struct FBackend
    {
        TFunction<int(FName,const FMusicRequest&)> Start; // Voice id, or -1 when it cannot play.
        TFunction<void(int,float)> FadeOut;
        TFunction<void(int)> Stop;
        TFunction<bool(int)> Playing;
    };
    struct FVoice { int Id=-1; FName Key; };
    FBackend Backend;
    FVoice Current, Outgoing, Sting;
    int Starts=0, Repeats=0;

    // Returns the voice id now playing Key: the existing one when Key is already current.
    int Request(FName Key,const FMusicRequest& R);
    int PlaySting(FName Key,const FMusicRequest& R);
    void Stop(float Fade);
    void Prune();
    bool Live(const FVoice& V) const { return V.Id>=0 && Backend.Playing && Backend.Playing(V.Id); }
    bool Playing(FName Key) const { return !Key.IsNone() && Current.Key==Key && Live(Current); }
    FName CurrentKey() const { return Live(Current) ? Current.Key : NAME_None; }
    // Music tracks still sounding: the current one and the one fading out. Stings excluded.
    int ActiveTracks() const { return int(Live(Current))+int(Live(Outgoing)); }
};

UCLASS()
class UMusicPlayer : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    static UMusicPlayer* Get(const UObject* Context);
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    void Bind(); // Connects the deck to real audio components (Initialize calls it).
    UAudioComponent* Play(FName Key,const FMusicRequest& R);
    UAudioComponent* PlaySting(FName Key,const FMusicRequest& R);
    void Stop(float Fade);
    bool Playing(FName Key) const { return Deck.Playing(Key); }
    FName Current() const { return Deck.CurrentKey(); }
    int ActiveTracks() const { return Deck.ActiveTracks(); }
    // Call once a tick: logs "MUSIC PLAYER settled track=<current> active=<n>" once when a crossfade
    // or fade-out ends, i.e. when the device has physically released the outgoing voice.
    void Settle();
    UAudioComponent* Voice(int Id) const;
    FMusicDeck Deck;
private:
    // Strong references: a voice is never garbage collected while the deck still tracks it, so no
    // track can keep sounding after the player has lost it.
    UPROPERTY() TMap<int32,TObjectPtr<UAudioComponent>> Voices;
    int32 NextId=0;
    int Reported=0; // ActiveTracks() at the last request or settle log.
    int Start(FName Key,const FMusicRequest& R);
    void Release();
};
