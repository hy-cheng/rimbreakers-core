#include "MusicPlayer.h"
#include "CourtReport.h"
#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "AudioThread.h"
#include "ActiveSound.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "UObject/UObjectGlobals.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Async/TaskGraphInterfaces.h"
#endif

int FMusicDeck::Request(FName Key,const FMusicRequest& R)
{
    Prune();
    if (Playing(Key))
    {
        ++Repeats;
        return Current.Id;
    }
    const int Id=Backend.Start ? Backend.Start(Key,R) : -1;
    // A track that cannot play leaves the current one alone rather than leaving silence.
    if (Id<0) return -1;
    ++Starts;
    if (Live(Current))
    {
        // Only one track fades out at a time: an older outgoing track ends now.
        if (Live(Outgoing)) Backend.Stop(Outgoing.Id);
        Outgoing={};
        if (R.Fade>0)
        {
            Backend.FadeOut(Current.Id,R.Fade);
            Outgoing=Current;
        }
        else Backend.Stop(Current.Id);
    }
    Current={Id,Key};
    return Id;
}

int FMusicDeck::PlaySting(FName Key,const FMusicRequest& R)
{
    Prune();
    if (Live(Sting)) Backend.Stop(Sting.Id);
    Sting={};
    const int Id=Backend.Start ? Backend.Start(Key,R) : -1;
    if (Id>=0) Sting={Id,Key};
    return Id;
}

void FMusicDeck::Stop(float Fade)
{
    Prune();
    if (Live(Outgoing) && (Fade<=0 || Live(Current))) { Backend.Stop(Outgoing.Id); Outgoing={}; }
    if (Live(Current))
    {
        if (Fade>0)
        {
            Backend.FadeOut(Current.Id,Fade);
            Outgoing=Current;
        }
        else Backend.Stop(Current.Id);
    }
    Current={};
}

void FMusicDeck::Prune()
{
    if (!Live(Current)) Current={};
    if (!Live(Outgoing)) Outgoing={};
    if (!Live(Sting)) Sting={};
}

UMusicPlayer* UMusicPlayer::Get(const UObject* Context)
{
    const UWorld* World=Context ? Context->GetWorld() : nullptr;
    const UGameInstance* Game=World ? World->GetGameInstance() : nullptr;
    return Game ? Game->GetSubsystem<UMusicPlayer>() : nullptr;
}

void UMusicPlayer::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Bind();
}

void UMusicPlayer::Bind()
{
    Deck.Backend.Start=[this](FName Key,const FMusicRequest& R){ return Start(Key,R); };
    Deck.Backend.FadeOut=[this](int Id,float Seconds)
    {
        if (auto* C=Voice(Id)) C->FadeOut(Seconds,0.f,EAudioFaderCurve::Sin);
    };
    Deck.Backend.Stop=[this](int Id){ if (auto* C=Voice(Id)) C->Stop(); };
    Deck.Backend.Playing=[this](int Id){ const auto* C=Voice(Id); return C && C->IsPlaying(); };
}

void UMusicPlayer::Deinitialize()
{
    for (auto& Entry:Voices)
        if (UAudioComponent* C=Entry.Value) C->Stop();
    Voices.Empty();
    Deck=FMusicDeck{};
    Super::Deinitialize();
}

UAudioComponent* UMusicPlayer::Voice(int Id) const
{
    const TObjectPtr<UAudioComponent>* C=Voices.Find(Id);
    return C ? C->Get() : nullptr;
}

int UMusicPlayer::Start(FName Key,const FMusicRequest& R)
{
    const UObject* Context=R.Context ? R.Context : static_cast<const UObject*>(GetGameInstance());
    UWorld* World=Context ? Context->GetWorld() : nullptr;
    if (!World || !World->AllowAudioPlayback() || !Key.ToString().StartsWith(TEXT("MUS_"))) return -1;
    auto* Sound=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Hoops/Audio/%s.%s"),*Key.ToString(),*Key.ToString()));
    if (!Sound) return -1;
    UAudioComponent* C=UGameplayStatics::CreateSound2D(Context,Sound,R.Volume,1.f,0.f,nullptr,R.Persist,false);
    if (!C) return -1;
    // A court track follows game pause through its director, as the actor-owned bed did.
    if (!R.Persist) C->bIsUISound=false;
    if (R.Setup) R.Setup(*C);
    if (R.OwnFade && R.Fade>0) C->FadeIn(R.Fade,1.f,R.Offset,EAudioFaderCurve::Sin);
    else C->Play(R.Offset);
    const int Id=NextId++;
    Voices.Add(Id,C);
    return Id;
}

void UMusicPlayer::Release()
{
    for (auto It=Voices.CreateIterator();It;++It)
    {
        const int Id=It.Key();
        if (Id==Deck.Current.Id || Id==Deck.Outgoing.Id || Id==Deck.Sting.Id) continue;
        if (UAudioComponent* C=It.Value(); C && C->IsPlaying()) C->Stop();
        It.RemoveCurrent();
    }
}

UAudioComponent* UMusicPlayer::Play(FName Key,const FMusicRequest& R)
{
    const int Repeats=Deck.Repeats;
    const int Id=Deck.Request(Key,R);
    Release();
    Reported=ActiveTracks();
    COURT_REPORT(TEXT("MUSIC PLAYER %s track=%s fade=%.2f offset=%.3f active=%d"),
        Deck.Repeats>Repeats ? TEXT("same") : Id>=0 ? TEXT("start") : TEXT("unavailable"),
        *Key.ToString(),R.Fade,R.Offset,Reported);
    return Voice(Id);
}

UAudioComponent* UMusicPlayer::PlaySting(FName Key,const FMusicRequest& R)
{
    const int Id=Deck.PlaySting(Key,R);
    Release();
    return Voice(Id);
}

void UMusicPlayer::Stop(float Fade)
{
    Deck.Stop(Fade);
    Release();
    Reported=ActiveTracks();
    COURT_REPORT(TEXT("MUSIC PLAYER stop fade=%.2f active=%d"),Fade,Reported);
}

void UMusicPlayer::Settle()
{
    const int Active=ActiveTracks();
    if (Active<Reported)
    {
        Deck.Prune();
        Release();
        COURT_REPORT(TEXT("MUSIC PLAYER settled track=%s active=%d"),*Current().ToString(),Active);
    }
    Reported=Active;
}

#if WITH_DEV_AUTOMATION_TESTS
namespace MusicPlayerFix
{
// A fake mixer: voices fade linearly and end when their fade completes.
struct FFakeMixer
{
    struct FVoice { FName Key; float FadeLeft=-1; bool On=true; bool Sting=false; };
    TArray<FVoice> Voices;
    int MaxSounding=0, MaxSteady=0;
    void Bind(FMusicDeck& Deck)
    {
        Deck.Backend.Start=[this](FName Key,const FMusicRequest&){ Voices.Add({Key}); return Voices.Num()-1; };
        Deck.Backend.FadeOut=[this](int Id,float S){ Voices[Id].FadeLeft=S; };
        Deck.Backend.Stop=[this](int Id){ Voices[Id].On=false; };
        Deck.Backend.Playing=[this](int Id){ return Voices.IsValidIndex(Id) && Voices[Id].On; };
    }
    // Music tracks only: a sting is a separate single slot.
    int Sounding() const { int N=0; for (const auto& V:Voices) N+=V.On && !V.Sting; return N; }
    int Steady() const { int N=0; for (const auto& V:Voices) N+=V.On && !V.Sting && V.FadeLeft<0; return N; }
    int Stings() const { int N=0; for (const auto& V:Voices) N+=V.On && V.Sting; return N; }
    void Sting(int Id) { if (Voices.IsValidIndex(Id)) Voices[Id].Sting=true; }
    void Advance(float Dt)
    {
        for (auto& V:Voices)
            if (V.On && V.FadeLeft>=0 && (V.FadeLeft-=Dt)<=0) V.On=false;
        Note();
    }
    void Note() { MaxSounding=FMath::Max(MaxSounding,Sounding()); MaxSteady=FMath::Max(MaxSteady,Steady()); }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMusicPlayerTest,"T3.Audio.MusicPlayer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMusicPlayerTest::RunTest(const FString&)
{
    using MusicPlayerFix::FFakeMixer;
    const FMusicRequest Cross;
    // Requesting the playing track again, every frame of a menu, starts nothing.
    {
        FFakeMixer Mix; FMusicDeck Deck; Mix.Bind(Deck);
        for (int F=0;F<600;++F) { Deck.Request("MUS_MenuA_Lyria4",Cross); Mix.Advance(1.f/60); }
        TestEqual(TEXT("One start for a repeated request"),Deck.Starts,1);
        TestEqual(TEXT("One track for a repeated request"),Mix.Sounding(),1);
        TestEqual(TEXT("Repeats are no-ops"),Deck.Repeats,599);
    }
    // Switching screens faster than the crossfade never stacks tracks.
    {
        FFakeMixer Mix; FMusicDeck Deck; Mix.Bind(Deck);
        const FName Keys[]={"MUS_Match_Gemini_C","MUS_MenuA_Lyria4","MUS_Solstice_Lyria4","MUS_MenuA_Lyria4",
                            "MUS_Sting_SuddenDeath","MUS_MenuA_Lyria4"};
        for (int Round=0;Round<20;++Round)
            for (const FName& Key:Keys)
            {
                Deck.Request(Key,Cross);
                Mix.Note();
                TestTrue(TEXT("At most the current track and one fading out"),Deck.ActiveTracks()<=2);
                Mix.Advance(Round%2 ? .2f : .45f);
            }
        TestTrue(TEXT("Never more than two voices, even mid crossfade"),Mix.MaxSounding<=2);
        TestEqual(TEXT("Never more than one track at full volume"),Mix.MaxSteady,1);
        for (int F=0;F<90;++F) Mix.Advance(1.f/60);
        TestEqual(TEXT("One track once the crossfade completes"),Mix.Sounding(),1);
        TestEqual(TEXT("The last request is the track"),Deck.CurrentKey().ToString(),FString(TEXT("MUS_MenuA_Lyria4")));
        TestEqual(TEXT("The deck agrees with the mixer"),Deck.ActiveTracks(),1);
    }
    // Menu, Team Select back-out, match, results and menu re-entry, ten times over.
    {
        FFakeMixer Mix; FMusicDeck Deck; Mix.Bind(Deck);
        for (int Cycle=0;Cycle<10;++Cycle)
        {
            Deck.Request("MUS_MenuA_Lyria4",Cross);          // Menu.
            Mix.Advance(.3f);
            Deck.Request("MUS_MenuA_Lyria4",Cross);          // Team Select keeps the menu track.
            Mix.Advance(.3f);
            Deck.Request("MUS_MenuA_Lyria4",Cross);          // Back out to the menu.
            Deck.Stop(Cross.Fade);                           // Match start fades the menu out.
            Mix.Advance(.4f);
            Deck.Request("MUS_Solstice_Lyria4",Cross);       // Arena bed.
            Mix.Sting(Deck.PlaySting("MUS_Sting_Ultimate",Cross));
            Mix.Sting(Deck.PlaySting("MUS_Sting_Ultimate",Cross)); // A second Ultimate replaces the sting.
            TestTrue(TEXT("One sting at a time"),Mix.Stings()<=1);
            Mix.Advance(.5f);
            Deck.Request("MUS_Sting_SuddenDeath",Cross);     // Overtime.
            Mix.Advance(.3f);
            Deck.Request("MUS_MenuA_Lyria4",Cross);          // Results back to the menu.
            Mix.Advance(1.2f);
            TestEqual(FString::Printf(TEXT("Cycle %d settles on one track"),Cycle),Mix.Sounding(),1);
        }
        TestTrue(TEXT("Screen cycles never exceed one track plus its crossfade"),Mix.MaxSounding<=2);
        TestEqual(TEXT("Screen cycles never hold two tracks at full volume"),Mix.MaxSteady,1);
    }
    // Stop with a fade leaves nothing; a cut stops at once.
    {
        FFakeMixer Mix; FMusicDeck Deck; Mix.Bind(Deck);
        Deck.Request("MUS_MenuA_Lyria4",Cross);
        Deck.Stop(Cross.Fade);
        TestEqual(TEXT("Stop keeps one fading voice"),Mix.Sounding(),1);
        for (int F=0;F<70;++F) Mix.Advance(1.f/60);
        TestEqual(TEXT("Stop ends the track"),Mix.Sounding(),0);
        Deck.Request("MUS_MenuA_Lyria4",Cross);
        Deck.Stop(0);
        TestEqual(TEXT("A cut ends the track at once"),Mix.Sounding(),0);
        TestTrue(TEXT("Nothing is current after a stop"),Deck.CurrentKey().IsNone());
    }
    TestTrue(TEXT("The crossfade is 0.5 to 1 s"),FMusicDeck::Crossfade>=.5f && FMusicDeck::Crossfade<=1.f);
    return true;
}

namespace MusicPlayerFix
{
// Active sounds of MUS_ waves on the device, read on the audio thread.
int CountMusicSounds(FAudioDevice* Device)
{
    int Count=0;
    FAudioThread::RunCommandOnAudioThread([Device,&Count]()
    {
        for (const FActiveSound* Sound:Device->GetActiveSounds())
            if (Sound && Sound->GetSound() && Sound->GetSound()->GetName().StartsWith(TEXT("MUS_"))) ++Count;
    });
    FAudioCommandFence Fence;
    Fence.BeginFence();
    Fence.Wait();
    return Count;
}
// Stops are applied by the device update, and stopping sources finish over a few mixer buffers.
// Pump the device (game thread, as the engine tick does) until the count settles at Want or 2 s pass.
int SettleMusicSounds(FAudioDevice* Device,int Want)
{
    int Count=CountMusicSounds(Device);
    for (int Pump=0;Pump<200 && Count!=Want;++Pump)
    {
        GEngine->GetAudioDeviceManager()->UpdateActiveAudioDevices(true);
        FPlatformProcess::Sleep(.01f);
        Count=CountMusicSounds(Device);
    }
    return Count;
}
}

// The real engine path. Skipped when the process has no audio device (the units lane runs with
// -nosound). With a device: the persisted menu track survives garbage collection, a new track
// crossfades from it, and the device never holds more than the player tracks.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMusicPlayerLiveTest,"T3.Audio.MusicPlayerLive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMusicPlayerLiveTest::RunTest(const FString&)
{
    UWorld* World=nullptr;
    for (const FWorldContext& Context:GEngine->GetWorldContexts())
        if (Context.World()) { World=Context.World(); break; }
    FAudioDevice* Device=World ? World->GetAudioDeviceRaw() : nullptr;
    if (!World || !Device || !World->AllowAudioPlayback())
    {
        AddInfo(TEXT("MUSICLIVE skipped: no audio device in this process"));
        return true;
    }
    // The r12 pattern: a persisted 2D menu track held only by a weak pointer. Garbage collection
    // destroys the component, but a non-looping wave keeps sounding with nothing left to stop it.
    {
        auto* Wave=LoadObject<USoundWave>(nullptr,TEXT("/Game/Hoops/Audio/MUS_Match_Gemini_C.MUS_Match_Gemini_C"));
        const int Base=MusicPlayerFix::CountMusicSounds(Device);
        TWeakObjectPtr<UAudioComponent> Weak=Wave ? UGameplayStatics::CreateSound2D(World,Wave,.05f,1,0,nullptr,true,true) : nullptr;
        if (Weak.IsValid()) Weak->Play(0);
        CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS,true);
        const int Orphans=MusicPlayerFix::CountMusicSounds(Device)-Base;
        UE_LOG(LogTemp,Display,TEXT("MUSICLIVE old pattern: weak voice valid=%d, music sounds after GC=%d"),
               int(Weak.IsValid()),Orphans);
        AddInfo(FString::Printf(TEXT("Old weak-pointer menu voice after GC: valid=%d, still sounding=%d"),int(Weak.IsValid()),Orphans));
        if (Weak.IsValid()) Weak->Stop();
        else if (Orphans>0) Device->StopAllSounds(true);
        MusicPlayerFix::SettleMusicSounds(Device,Base);
    }
    // A subsystem lives inside a game instance (ClassWithin); the outer is kept alive through it.
    UMusicPlayer* Player=NewObject<UMusicPlayer>(NewObject<UGameInstance>(GetTransientPackage()));
    Player->AddToRoot();
    Player->Bind();
    const int Before=MusicPlayerFix::CountMusicSounds(Device);
    FMusicRequest Menu;
    Menu.Context=World;
    Menu.Persist=true;
    Menu.Fade=0;
    Menu.Volume=.05f;
    // The real menu order (studio head, 19 Dec): match_v1 (Gemini C) opens, HindiCourt crossfades in second.
    const FName Opening("MUS_Match_Gemini_C"), Second("MUS_Song_HindiCourt_Lyria4"), Hook("MUS_HookHotline_Lyria4");
    UAudioComponent* First=Player->Play(Opening,Menu);
    if (!TestNotNull(TEXT("Opening track plays"),First)) { Player->RemoveFromRoot(); return false; }
    CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS,true);
    TestTrue(TEXT("The menu track survives garbage collection"),IsValid(First) && First->IsPlaying());
    TestTrue(TEXT("The player still tracks it"),Player->Playing(Opening));
    Player->Play(Opening,Menu);
    Menu.Fade=FMusicDeck::Crossfade;
    Player->Play(Second,Menu);
    Player->Play(Second,Menu);
    CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS,true);
    const int During=MusicPlayerFix::CountMusicSounds(Device)-Before;
    UE_LOG(LogTemp,Display,TEXT("MUSICLIVE before=%d during=%d tracks=%d current=%s"),Before,During,
           Player->ActiveTracks(),*Player->Current().ToString());
    TestTrue(TEXT("The device holds the new track and at most the one fading out"),During>=1 && During<=2);
    TestEqual(TEXT("The player reports the same"),Player->ActiveTracks(),During);
    // Let the crossfade finish: the outgoing voice is released and the player logs it once.
    for (int Pump=0;Pump<600 && (Player->ActiveTracks()>1 || MusicPlayerFix::CountMusicSounds(Device)-Before>1);++Pump)
    {
        GEngine->GetAudioDeviceManager()->UpdateActiveAudioDevices(true);
        FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
        FPlatformProcess::Sleep(.01f);
    }
    Player->Settle();
    const int Settled=MusicPlayerFix::CountMusicSounds(Device)-Before;
    UE_LOG(LogTemp,Display,TEXT("MUSICLIVE settled=%d device=%d current=%s"),Player->ActiveTracks(),Settled,*Player->Current().ToString());
    TestEqual(TEXT("The crossfade settles on the new track"),Player->ActiveTracks(),1);
    TestTrue(TEXT("It is still the new track"),Player->Current()==Second);
    TestEqual(TEXT("The device holds only the new track"),Settled,1);
    // Menu to match: the director's first-hook request fades the menu into the hook over the 2 s match
    // crossfade; the director ramps the hook in itself. Both voices sound until the fade ends.
    FMusicRequest Match;
    Match.Context=World;
    Match.OwnFade=false;
    Match.Fade=2.f;
    Match.Volume=.05f;
    UE_LOG(LogTemp,Display,TEXT("MENU HANDOFF from=%s to=%s fade=%.2f curve=Sin"),*Second.ToString(),*Hook.ToString(),Match.Fade);
    TestNotNull(TEXT("The hook plays"),Player->Play(Hook,Match));
    TestEqual(TEXT("The menu fades rather than stopping"),Player->ActiveTracks(),2);
    for (int Pump=0;Pump<800 && (Player->ActiveTracks()>1 || MusicPlayerFix::CountMusicSounds(Device)-Before>1);++Pump)
    {
        GEngine->GetAudioDeviceManager()->UpdateActiveAudioDevices(true);
        FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
        FPlatformProcess::Sleep(.01f);
    }
    Player->Settle();
    const int Handed=MusicPlayerFix::CountMusicSounds(Device)-Before;
    UE_LOG(LogTemp,Display,TEXT("MUSICLIVE handoff settled=%d device=%d current=%s"),Player->ActiveTracks(),Handed,*Player->Current().ToString());
    TestEqual(TEXT("The handoff settles on the hook"),Player->ActiveTracks(),1);
    TestTrue(TEXT("The hook is current"),Player->Current()==Hook);
    TestEqual(TEXT("The device holds only the hook"),Handed,1);
    Player->Stop(0);
    const int After=MusicPlayerFix::SettleMusicSounds(Device,Before)-Before;
    UE_LOG(LogTemp,Display,TEXT("MUSICLIVE after stop=%d"),After);
    TestEqual(TEXT("Stop leaves no music on the device"),After,0);
    Player->RemoveFromRoot();
    return true;
}
#endif
