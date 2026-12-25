#include "FrontAudio.h"
#include "Hoops.h"
#include "GameFramework/PlayerController.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundWave.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace FrontAudio
{
const TCHAR* EventName(ECue Cue)
{
    static const TCHAR* Events[]={
        TEXT("UI.Navigate"),TEXT("UI.Confirm"),TEXT("UI.Back"),
        TEXT("UI.Controller.Join"),TEXT("UI.Controller.Leave"),
        TEXT("UI.Title.LogoAnim"),TEXT("UI.Title.PressStart"),
        TEXT("UI.Card.Flip"),TEXT("UI.Card.Draw"),TEXT("UI.Deck.Shuffle"),TEXT("UI.Pack.Open"),
        TEXT("UI.Card.Reveal.Common"),TEXT("UI.Card.Reveal.Rare"),TEXT("UI.Card.Reveal.Epic"),
        TEXT("UI.Card.Reveal.Legendary"),TEXT("UI.Card.Equip"),TEXT("UI.RunMap.NodeSelect"),TEXT("UI.RunMap.Travel"),
        TEXT("UI.Draft.CardReveal"),TEXT("UI.Upgrade.Acquired")
    };
    static_assert(UE_ARRAY_COUNT(Events)==int(ECue::Count));
    return Cue<ECue::Count ? Events[int(Cue)] : nullptr;
}

struct FRecording
{
    const TCHAR* Event;
    const TCHAR* Package;
    float GainDb, VarianceDb, PitchSemitones;
};
static const FRecording Bank[]={
#include "FrontBank.inl"
};

static const TCHAR* LibraryEvent(ECue Cue)
{
    // This library has no dedicated controller sounds. Explicit controller overrides still win.
    if (Cue==ECue::DraftReveal) return EventName(ECue::Flip);
    if (Cue==ECue::Upgrade) return EventName(ECue::Equip);
    return EventName(Cue==ECue::Join ? ECue::Select : Cue==ECue::Leave ? ECue::Back : Cue);
}

// Check before RecordedSFX overrides and library fallback. The title sting,
// confirm and focus pings are embedded in the recordings. Join/leave reuse
// confirm/back, while the last draft confirmation uses the equip ping.
static const TCHAR* PlaybackEvent(ECue Cue,bool Trio)
{
    // The shared title opens before OpenFront(Home) sets the trio size.
    // PressStart is also dispatched before that transition.
    if (Cue==ECue::ShardSnap || Cue==ECue::PressStart) return nullptr;
    if (Trio)
    {
        switch (Cue)
        {
        case ECue::Select:
        case ECue::Move:
        case ECue::Back:
        case ECue::Join:
        case ECue::Leave:
        case ECue::Equip:
        case ECue::NodeSelect:
            return nullptr;
        default: break;
        }
    }
    return EventName(Cue);
}

static TWeakObjectPtr<UAudioComponent> MoveVoice,LogoVoice;

void SkipLogo()
{
    if (LogoVoice.IsValid()) LogoVoice->FadeOut(.05f,0);
    LogoVoice.Reset();
}

void Play(UObject* Context,ECue Cue,float Offset)
{
    const auto* Court=Cast<ACourtHUD>(Context);
    if (auto* PC=Cast<APlayerController>(Context)) Court=Cast<ACourtHUD>(PC->GetHUD());
    const TCHAR* Event=PlaybackEvent(Cue,Court && Court->IsTrio());
    if (!Event || !Context || !Context->GetWorld() || !Context->GetWorld()->AllowAudioPlayback()) return;
    // The recorded library is the default. Per-event overrides can supply new takes.
    TArray<FString> Paths;
    GConfig->GetArray(TEXT("RecordedSFX"),Event,Paths,GGameIni);
    if (Paths.IsEmpty())
        for (const FRecording& Clip:Bank)
            if (FCString::Strcmp(Clip.Event,LibraryEvent(Cue))==0) Paths.Add(Clip.Package);
    if (Paths.IsEmpty()) return;
    static FRandomStream Variation(98121); // Keep menu navigation independent of match RNG.
    static TMap<FName,FString> Recent;
    const FString* Last=Recent.Find(FName(Event));
    if (Paths.Num()>1 && Last) Paths.Remove(*Last);
    while (!Paths.IsEmpty())
    {
        const int Index=Variation.RandHelper(Paths.Num());
        const FString Path=Paths[Index];
        Paths.RemoveAtSwap(Index);
        if (!Path.StartsWith(TEXT("/Game/Hoops/Audio/Recorded/")) ||
            !FPackageName::IsValidLongPackageName(Path) || !FPackageName::DoesPackageExist(Path))
            continue;
        auto* Wave=LoadObject<USoundWave>(nullptr,*(Path+"."+FPackageName::GetShortName(Path)),nullptr,LOAD_NoWarn|LOAD_Quiet);
        if (!Wave || Wave->bLooping || Wave->GetDuration()<=Offset) continue;
        if (Cue==ECue::Move && MoveVoice.IsValid()) MoveVoice->Stop();
        float Volume=1, Pitch=1;
        for (const FRecording& Clip:Bank)
            if (Path==Clip.Package)
            {
                const float Db=Clip.GainDb+Variation.FRandRange(-Clip.VarianceDb,Clip.VarianceDb);
                Volume=FMath::Pow(10.f,Db/20.f);
                Pitch=FMath::Pow(2.f,Variation.FRandRange(-Clip.PitchSemitones,Clip.PitchSemitones)/12.f);
                break;
            }
        auto* Voice=UGameplayStatics::SpawnSound2D(Context,Wave,Volume,Pitch,Offset);
        if (!Voice) return;
        Recent.Add(FName(Event),Path);
        if (Cue==ECue::Move) MoveVoice=Voice;
        if (Cue==ECue::ShardSnap) LogoVoice=Voice;
        return;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSilentTrioMenuTest,"T3.Audio.TrioMenuChimes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSilentTrioMenuTest::RunTest(const FString&)
{
    TestNull(TEXT("Boot logo before Home selects a format"),PlaybackEvent(ECue::ShardSnap,false));
    TestNull(TEXT("First A before Home selects a format"),PlaybackEvent(ECue::PressStart,false));
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    const bool Trio=M.TeamSize==FTrioFront::PerTeam;
    for (ECue Cue:{ECue::ShardSnap,ECue::PressStart,ECue::Move,ECue::Select,
                   ECue::Join,ECue::Leave,ECue::Equip,ECue::Back,ECue::NodeSelect})
        TestNull(EventName(Cue),PlaybackEvent(Cue,Trio));
    TestNotNull(TEXT("Court travel remains audible"),PlaybackEvent(ECue::Travel,Trio));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontEventTest,"T3.HUD.FrontEvents",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrontEventTest::RunTest(const FString&)
{
    TSet<FName> Events;
    for (int I=0; I<int(ECue::Count); ++I)
    {
        Events.Add(FName(EventName(ECue(I))));
        Play(nullptr,ECue(I));
        bool Mapped=false;
        for (const FRecording& Clip:Bank)
            if (FCString::Strcmp(Clip.Event,LibraryEvent(ECue(I)))==0) Mapped=true;
        TestTrue(EventName(ECue(I)),Mapped);
    }
    TestEqual(TEXT("Unique events"),Events.Num(),int(ECue::Count));
    TestTrue(TEXT("Unknown events are silent"),EventName(ECue::Count)==nullptr);
    return true;
}
#endif
}
