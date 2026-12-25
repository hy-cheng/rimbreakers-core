#include "CourtAudio.h"
#include "MusicPlayer.h"
#include "HAL/IConsoleManager.h"
#include "CourtReport.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Misc/PackageName.h"
#include "Kismet/GameplayStatics.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

// Native playback callbacks run on the game thread. Retain a separate
// observation per voice so a previous song cannot update the next match.
struct FMusicPlayback
{
    double Start=0, Position=0, LastAdvance=0, LongestGap=0, NextCheck=1;
    int Samples=0;
    float Rate=1;
    bool Proof=false;
};

namespace
{
// Every music track goes through the game instance's UMusicPlayer, which holds its voices
// strongly. The menu track used to live only in a weak pointer here, so a garbage collection
// (OpenLevel or the periodic purge) orphaned a still-playing, non-looping opening and the next
// tick started the menu loop on top of it (studio head, 18 Dec: overlapping menu music).
TWeakObjectPtr<UGameInstance> MenuSession;
constexpr float MenuFade=FMusicDeck::Crossfade;
const FName MenuOpening(TEXT("MUS_Match_Gemini_C"));
const FName MenuLoop(TEXT("MUS_MenuA_Lyria4"));
const FName MenuSong(TEXT("MUS_Song_HindiCourt_Lyria4"));

bool Installed(FName Key)
{
    return FPackageName::DoesPackageExist(TEXT("/Game/Hoops/Audio/")+Key.ToString());
}

// Installed SoundWaves listed under Section/Key in DefaultGame.ini, in file order.
TArray<FName> ConfigTracks(const TCHAR* Section,const TCHAR* Key)
{
    TArray<FString> Entries;
    GConfig->GetArray(Section,Key,Entries,GGameIni);
    TArray<FName> Tracks;
    for (const FString& Entry:Entries)
        if (!Entry.IsEmpty() && Installed(FName(*Entry))) Tracks.AddUnique(FName(*Entry));
    return Tracks;
}

// The menu rotation after the boot opening ([MenuMusic] +Rotation); Menu A alone if none is installed.
const TArray<FName>& MenuRotation()
{
    static const TArray<FName> Rotation=[]
    {
        TArray<FName> Tracks=ConfigTracks(TEXT("MenuMusic"),TEXT("Rotation"));
        if (Tracks.IsEmpty()) Tracks.Add(MenuLoop);
        return Tracks;
    }();
    return Rotation;
}

// The boot openings in order, each played once per session ([MenuMusic] +Opening; studio head,
// 19 Dec: the original title opener Gemini C, "match_v1", stays first and HindiCourt is second).
// Gemini C alone if none is installed.
const TArray<FName>& MenuOpenings()
{
    static const TArray<FName> Openings=[]
    {
        TArray<FName> Tracks=ConfigTracks(TEXT("MenuMusic"),TEXT("Opening"));
        if (Tracks.IsEmpty()) Tracks.Add(MenuOpening);
        return Tracks;
    }();
    return Openings;
}

// The openings once, then the rotation in shuffle order: each track plays through and hands over
// one crossfade before its end. A shuffle bag never repeats a track until all have played, and
// never plays the same track twice in a row across bags.
struct FMenuSequence
{
    int Opened=0; // Openings started so far.
    float HandoffAt=-1;
    TArray<FName> Bag;
    FName Last;

    bool Opening() const { return Opened<MenuOpenings().Num(); }
    FName NextTrack(float Now,bool Playing,const TArray<FName>& Rotation,FRandomStream& Random)
    {
        if (Playing && (HandoffAt<0 || Now<HandoffAt)) return NAME_None;
        if (Opening()) return MenuOpenings()[Opened];
        if (Rotation.IsEmpty()) return NAME_None;
        if (Bag.IsEmpty())
        {
            Bag=Rotation;
            for (int I=Bag.Num()-1;I>0;--I) Bag.Swap(I,Random.RandRange(0,I));
            if (Bag.Num()>1 && Bag.Last()==Last) Bag.Swap(Bag.Num()-1,0);
        }
        return Bag.Last();
    }
    void Started(FName Key,float Now,float Duration)
    {
        if (Opening() && MenuOpenings()[Opened]==Key) ++Opened;
        else if (!Bag.IsEmpty() && Bag.Last()==Key) Bag.Pop();
        Last=Key;
        HandoffAt=Now+Duration-MenuFade;
    }
};
FMenuSequence MenuSequence;
FRandomStream MenuRandom(FGuid::NewGuid().A);

USoundWave* MenuWave(FName Key)
{
    const FString Name=Key.ToString();
    return LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Hoops/Audio/%s.%s"),*Name,*Name));
}

bool MenuTrack(FName Key)
{
    return !Key.IsNone() && (Key==MenuOpening || MenuOpenings().Contains(Key) || MenuRotation().Contains(Key));
}

// The menu track the player is sounding now, or None.
FName MenuPlaying(const UMusicPlayer* Player)
{
    const FName Key=Player ? Player->Current() : NAME_None;
    return MenuTrack(Key) ? Key : NAME_None;
}

void UpdateMenu(AActor* W)
{
    UWorld* World=W->GetWorld();
    if (!World->AllowAudioPlayback()) return;
    auto* Player=UMusicPlayer::Get(W);
    if (!Player) return;
    if (MenuSession.Get()!=World->GetGameInstance())
    {
        MenuSession=World->GetGameInstance();
        MenuSequence={};
    }
    const float Now=World->GetAudioTimeSeconds();
    const FName Key=MenuSequence.NextTrack(Now,!MenuPlaying(Player).IsNone(),MenuRotation(),MenuRandom);
    if (Key.IsNone()) return;
    const int Order=MenuSequence.Opened;
    auto* Song=MenuWave(Key);
    if (!Song) return;
    FMusicRequest Request;
    Request.Context=W;
    Request.Persist=true;
    // The first opening starts at full volume; anything else crossfades from what is playing.
    Request.Fade=Order==0 && !Player->ActiveTracks() ? 0.f : MenuFade;
    if (!Player->Play(Key,Request)) return;
    MenuSequence.Started(Key,Now,Song->GetDuration());
    COURT_REPORT(TEXT("MENU MUSIC track=%s start=0 duration=%.3f fade=%.1f opening=%d rotation=%d"),*Key.ToString(),
        Song->GetDuration(),Request.Fade,Order<MenuOpenings().Num() ? Order+1 : 0,MenuRotation().Num());
}

// The player request for a director track. A bed crossfades the outgoing one over Fade (at least the
// menu crossfade) on the player's equal-power curve; the director ramps the new voice itself.
FMusicRequest DirectorRequest(const UObject* Context,float Offset,float Fade,bool Bed,float Gain)
{
    FMusicRequest Request;
    Request.Context=Context;
    Request.Offset=Offset;
    Request.OwnFade=false;
    Request.Fade=Bed ? FMath::Max(Fade,MenuFade) : 0.f;
    Request.Volume=Fade>0?.001f:.631f*Gain;
    return Request;
}

// FromStart: the song starts from its first sample whenever the match allows (hook mode), so any
// impact marker qualifies; otherwise the marker must cover the regulation lead-in.
bool PickSong(const FString& Section,float Length,FString& Asset,float& Marker,bool FromStart=false)
{
    TArray<FString> Entries;
    GConfig->GetArray(*Section,TEXT("Playlist"),Entries,GGameIni);
    FString Last;
    GConfig->GetString(TEXT("ArenaHistory"),*Section,Last,GGameUserSettingsIni);
    struct FSongChoice { FString Name; float At; };
    TArray<FSongChoice> Choices;
    for(const FString& Entry:Entries)
    {
        FString Name,Time;
        if(!Entry.Split(TEXT(","),&Name,&Time)) continue;
        float At=FCString::Atof(*Time);
        if(Name != TEXT("MUS_Match_Gemini_C") && At>0 && (FromStart || At>=Length) && FPackageName::DoesPackageExist(TEXT("/Game/Hoops/Audio/")+Name))
            Choices.Add(FSongChoice{Name,At});
    }
    if(Choices.IsEmpty()) return false;
    FString Names;
    for(const auto& Song:Choices) Names+=(Names.IsEmpty()?TEXT(""):TEXT(","))+Song.Name;
    COURT_REPORT(TEXT("MUSIC POOL %s tracks=%d [%s] last=%s"),*Section,Choices.Num(),*Names,*Last);
    if(Choices.ContainsByPredicate([&](const auto& Song){return Song.Name!=Last;}))
        Choices.RemoveAll([&](const auto& Song){return Song.Name==Last;});
    FRandomStream MusicRandom(FGuid::NewGuid().A);
    const auto& Selected=Choices[MusicRandom.RandRange(0,Choices.Num()-1)];
    Asset=Selected.Name;
    Marker=Selected.At;
    GConfig->SetString(TEXT("ArenaHistory"),*Section,*Asset,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
    return true;
}

}

void FMusicDirector::Stop()
{
    for(auto& V:Tracks)
        if(auto* C=V.Component.Get()) C->Stop();
    *this=FMusicDirector{};
}

void FMusicDirector::Play(AActor* World,FName Key,float Offset,float Fade,bool Bed,bool Clock,float Gain,bool IsHook)
{
    if (!World->GetWorld()->AllowAudioPlayback() || !Key.ToString().StartsWith(TEXT("MUS_"))) return;
    auto* Player=UMusicPlayer::Get(World);
    if (!Player) return;
    // The director ramps, ducks and filters its own voices every tick.
    FMusicRequest Request=DirectorRequest(World,Offset,Fade,Bed,Gain);
    const bool Proof=Clock && (BedClock.TimelineOffset<0 || FParse::Param(FCommandLine::Get(),TEXT("clockproof")));
    if (Proof)
    {
        Playback=MakeShared<FMusicPlayback>();
        Playback->Proof=FParse::Param(FCommandLine::Get(),TEXT("clockproof"));
        Playback->Start=Playback->LastAdvance=FPlatformTime::Seconds();
        Request.Setup=[P=Playback,Offset](UAudioComponent& C)
        {
            C.OnAudioPlaybackPercentNative.AddLambda([P,Offset](const UAudioComponent*,const USoundWave* Wave,float Fraction) {
                if (!Wave || Fraction<=0 || Fraction>=1) return;
                const double At=Fraction*Wave->GetDuration();
                const double Now=FPlatformTime::Seconds();
                // A recycled mixer source can initially report the previous voice's
                // near-end position. Never let that block the real progress stream.
                if (At<=P->Position || At>Offset+(Now-P->Start)*1.01+.5) return;
                P->LongestGap=FMath::Max(P->LongestGap,Now-P->LastAdvance);
                P->LastAdvance=Now;
                P->Position=At;
                ++P->Samples;
            });
            if (P->Proof)
                C.OnAudioFinishedNative.AddLambda([P](UAudioComponent*) {
                    COURT_REPORT(TEXT("TRACK END wall=%.3f position=%.3f"),FPlatformTime::Seconds()-P->Start,P->Position);
                });
        };
    }
    // A bed is the one music track; a non-bed cue is the single sting slot over it.
    UAudioComponent* C=Bed ? Player->Play(Key,Request) : Player->PlaySting(Key,Request);
    if (!C || Tracks.ContainsByPredicate([C](const FTrack& V){ return V.Component.Get()==C; })) return;
    // The player fades the outgoing hook out over the same equal-power crossfade the director uses
    // to bring this bed in, so the director stops driving that hook's volume.
    if (Bed) Tracks.RemoveAll([](const FTrack& V){ return V.Hook; });
    FTrack Track{C,Bed,Clock,0,Fade,Gain};
    Track.Hook=IsHook;
    Tracks.Add(Track);
}

void FMusicDirector::Plan(const FString& Arena,float Regulation)
{
    float Length=FMath::Min(Regulation,90.f);
    const FString Section=TEXT("ArenaMusic.")+Arena;
    // Hook mode: shared openers play from tip-off and the build-up starts from its beginning.
    HookPool=ConfigTracks(TEXT("MatchMusic"),TEXT("Hook"));
    GConfig->GetFloat(TEXT("MatchMusic"),TEXT("CrossfadeS"),Crossfade,GGameIni);
    const bool FromStart=!HookPool.IsEmpty();
    FString Asset;
    const bool Playlist=PickSong(Section,Length,Asset,BuzzerAt,FromStart);
    if(Playlist || (GConfig->GetString(*Section,TEXT("Track"),Asset,GGameIni) && !Asset.IsEmpty() && Asset != TEXT("MUS_Match_Gemini_C")))
    {
        FString Package=TEXT("/Game/Hoops/Audio/")+Asset;
        if(FPackageName::DoesPackageExist(Package))
        {
            auto* Song=LoadObject<USoundWave>(nullptr,*(Package+TEXT(".")+Asset));
            if(Song)
            {
                if(!Playlist)
                {
                    BuzzerAt=Song->GetDuration();
                    GConfig->GetFloat(*Section,TEXT("BuzzerAtS"),BuzzerAt,GGameIni);
                }
                TailSeconds=FMath::Max(0.f,Song->GetDuration()-BuzzerAt);
                if(FromStart) Length=float(FMatchMusicPlan::LeadIn(Regulation,BuzzerAt));
                const float Offset=TrackOffset(BuzzerAt,Song->GetDuration(),Length);
                if(Offset>=0)
                {
                    ArenaTrack=FName(Asset);
                    BedClock.TimelineOffset=double(Offset)-FMath::Max(0.,double(Regulation)-Length);
                }
            }
        }
        if(ArenaTrack.IsNone()) COURT_REPORT(TEXT("Arena track invalid or shorter than regulation, no music for %s"),*Arena);
    }
    // Hooks only open for a build-up that starts later; otherwise the build-up plays from tip-off.
    if(ArenaTrack.IsNone() || BedClock.TimelineOffset>=0) HookPool.Reset();
    if(!ArenaTrack.IsNone())
    {
        FString Names;
        for(const FName& Key:HookPool) Names+=(Names.IsEmpty()?TEXT(""):TEXT(","))+Key.ToString();
        COURT_REPORT(TEXT("MATCH MUSIC plan arena=%s buildup=%s marker=%.4f regulation=%.3f buildupAtLive=%.3f hooks=%d [%s] crossfade=%.2f"),
            *Arena,*ArenaTrack.ToString(),BuzzerAt,Regulation,
            FMath::Max(0.,-BedClock.TimelineOffset),HookPool.Num(),*Names,Crossfade);
    }
}

FName FMusicDirector::NextHook(double Now,double Live,float& Duration)
{
    if (BedClock.Playing || HookPool.IsEmpty()) return NAME_None;
    if (!FMatchMusicPlan::StartHook(!Hook.IsNone(),Now,HookStart,HookLength,-BedClock.TimelineOffset-Live,Crossfade))
        return NAME_None;
    TArray<FName> Choices=HookPool;
    if (Choices.Num()>1) Choices.Remove(Hook);
    FRandomStream HookRandom(FGuid::NewGuid().A);
    const FName Next=Choices[HookRandom.RandRange(0,Choices.Num()-1)];
    const USoundWave* Wave=MenuWave(Next);
    if (!Wave) return NAME_None;
    Hook=Next;
    HookStart=Now;
    HookLength=Duration=Wave->GetDuration();
    return Next;
}

void FMusicDirector::FadeOut(float Seconds)
{
    for (auto& V:Tracks)
        if (V.Bed && (!V.Fading || V.Fade-V.Age>Seconds))
        {
            V.Fading=true;
            V.Age=0;
            V.Fade=Seconds;
        }
}

void FMusicDirector::Update(AActor* W,const FMatch& M,float Dt,bool Menu)
{
    ContactDuck=FMath::Max(0.f,ContactDuck-Dt);
    // Log each crossfade once its outgoing voice has really been released.
    if (auto* Player=UMusicPlayer::Get(W)) Player->Settle();
    if(Menu)
    {
        // Only an explicit departure from results can transition back to menu audio.
        for (auto& V:Tracks)
            if (auto* C=V.Component.Get()) C->FadeOut(MenuFade,0,EAudioFaderCurve::Sin);
        Tracks.Reset();
        UpdateMenu(W);
        return;
    }
    bool End=M.Phase==EPlay::Final;
    bool Tell=M.Phase==EPlay::Tell;
    const float Before=Previous;
    Previous=M.Live;
    if(M.Paused)
    {
        for(auto& V:Tracks) if(auto* C=V.Component.Get()) C->SetPaused(true);
        return;
    }
    if(!Started)
    {
        auto* Player=UMusicPlayer::Get(W);
        FromMenu=MenuPlaying(Player);
        const bool MenuOn=!FromMenu.IsNone();
        if(MenuOn && M.Live<=Before) return;
        const float Fade=MenuOn?MenuFade:0.f;
        if(MenuOn) MenuSequence.HandoffAt=-1;
        Started=true;
        // The isolated paced review process records loopback even while its
        // window is unfocused. Leave player settings and system mute untouched.
        if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("clockproof")))
            if (auto* IgnoreFocus=IConsoleManager::Get().FindConsoleVariable(TEXT("au.DisableAppVolume")))
                IgnoreFocus->Set(1,ECVF_SetByCode);
        FString Map=W->GetWorld()->GetMapName();
        Map.RemoveFromStart(W->GetWorld()->StreamingLevelsPrefix);
        Plan(FPackageName::GetShortName(Map),M.Time+M.Live);
        // The first hook crossfades the menu out itself; without one, the menu fades as before.
        if(MenuOn && HookPool.IsEmpty()) Player->Stop(MenuFade);
        IntroFade=Fade;
    }
    float HookSeconds=0;
    const bool FirstHook=Hook.IsNone();
    const float HookFade=FMatchMusicPlan::HookFade(FirstHook,!FromMenu.IsNone(),Crossfade);
    const double UntilBuildUp=-BedClock.TimelineOffset-M.Live;
    const FName NextKey=Buzzer ? NAME_None : NextHook(W->GetWorld()->GetAudioTimeSeconds(),M.Live,HookSeconds);
    if (!NextKey.IsNone())
    {
        // Menu to match (studio head, 19 Dec): the menu fades into the first hook, no gap or cut.
        if (FirstHook && !FromMenu.IsNone())
            COURT_REPORT(TEXT("MENU HANDOFF from=%s to=%s fade=%.2f curve=Sin"),*FromMenu.ToString(),*NextKey.ToString(),
                DirectorRequest(W,0,HookFade,true,1.f).Fade);
        Play(W,NextKey,0,HookFade,true,false,1.f,true);
        COURT_REPORT(TEXT("MATCH MUSIC hook=%s live=%.3f remaining=%.3f untilBuildup=%.3f fade=%.2f duration=%.3f"),
            *NextKey.ToString(),M.Live,M.Time,UntilBuildUp,HookFade,HookSeconds);
    }
    if (!Buzzer && !ArenaTrack.IsNone() && BedClock.Advance(Before,M.Live))
    {
        const float Fade=Hook.IsNone() ? IntroFade : Crossfade;
        Play(W,ArenaTrack,float(BedClock.StartOffset),Fade,true,true);
        ++Restarts;
        // seek is the offset handed to the player: 0 for a normal crossing, partway only for a short match.
        COURT_REPORT(TEXT("MATCH MUSIC buildup=%s live=%.3f remaining=%.3f seek=%.3f late=%.4f marker=%.4f fade=%.2f from=%s"),
            *ArenaTrack.ToString(),M.Live,M.Time,BedClock.StartOffset,BedClock.Late,BuzzerAt,Fade,*Hook.ToString());
    }
    if(!Buzzer && (M.Time<=0 || M.OT || End))
    {
        Buzzer=true;
        HitError=BedClock.Position()-BuzzerAt;
        if (Playback && Playback->Proof)
            COURT_REPORT(TEXT("TRACK HORN wall=%.4f position=%.4f marker=%.4f samples=%d maxGap=%.4f"),
                FPlatformTime::Seconds()-Playback->Start,Playback->Position,BuzzerAt,Playback->Samples,Playback->LongestGap);
        // Never stop or fade the arena recording. A buzzer-beater can resolve
        // during its natural tail, including a late tie that opens overtime.
        COURT_REPORT(TEXT("REGULATION elapsed=%.5f markerError=%.5f starts=%d tail=%.3f seek=%.3f late=%.4f"),
            BedClock.BedElapsed,HitError,Restarts,TailSeconds,BedClock.StartOffset,BedClock.Late);
    }
    if (Buzzer) TailAge+=Dt;
    if (M.OT && !End && !Overtime && TailAge>=TailSeconds)
    {
        Overtime=true;
        Play(W,"MUS_Sting_SuddenDeath",0,.08f,true);
    }
    if(Tell){Duck=10; Recover=2;}
    else if(WasTell && !M.Ultimate && !M.SuperPop) Recover=.3f;
    if(M.Pop>LastPop && M.SuperPop)
    {
        Play(W,"MUS_Sting_Ultimate",0,0,false,false,.25f);
        Duck=10; Recover=2;
    }
    LastPop=M.Pop;
    WasTell=Tell;
    // Results stay silent once the natural tail completes. Only the sudden
    // death loop needs an explicit stop when the winning basket lands.
    if (End && Overtime) FadeOut(.20f);
    Tracks.RemoveAll([&](FTrack& V){
        auto* C=V.Component.Get();
        if(!C) return true;
        C->SetPaused(false);
        if (V.Clock && Playback && (Buzzer || BedClock.BedElapsed>=Playback->NextCheck))
        {
            Playback->NextCheck=BedClock.BedElapsed+1;
            const bool Fresh=Playback->Samples>1 && FPlatformTime::Seconds()-Playback->LastAdvance<.25;
            const float Rate=Fresh && !Buzzer ? BedClock.Rate(Playback->Position,M.Time) : 1.f;
            if (Rate!=Playback->Rate)
            {
                C->SetPitchMultiplier(Rate);
                Playback->Rate=Rate;
            }
        }
        V.Age+=Dt;
        float Blend=V.Fade>0 ? FMath::Min(1.f,V.Age/V.Fade) : 1;
        if(V.Fading && Blend>=1) {C->Stop();return true;}
        float Weight=FMath::Sin((V.Fading?1-Blend:Blend)*PI*.5f);
        // Raise only the regulation bed, leaving headroom for the horn.
        const bool Protect=V.Clock && (Buzzer || M.Time<=.5f);
        const float Lift = V.Clock ? 3.f * (Buzzer ? 1-FMath::SmoothStep(0.f,.75f,float(TailAge))
                                                  : FMath::SmoothStep(0.f,2.4f,2.4f-M.Time)) : 0.f;
        const float Reduction = Protect ? 0.f : FMath::Min(4.f, (V.Bed ? Duck : 0.f) + ContactDuck*32.f);
        C->SetVolumeMultiplier(V.Gain*Weight*FMath::Pow(10.f,(-4.f+Lift-Reduction)/20.f));
        C->SetLowPassFilterEnabled(!Protect && Tell && V.Bed);
        if(Tell && V.Bed) C->SetLowPassFilterFrequency(FMath::Lerp(18000.f,800.f,M.Elapsed/M.Duration));
        return false;
    });
    if(!Tell && Recover>0)
    {
        Duck*=FMath::Max(0.f,1-Dt/Recover);
        Recover=FMath::Max(0.f,Recover-Dt);
    }
}

bool FMusicDirector::Report() const
{
    if(!ArenaTrack.IsNone())
    {
        const bool Aligned=Buzzer && Restarts==1 && FMath::Abs(HitError)<.020;
        COURT_REPORT(TEXT("MUSIC %s track=%s offset=%.3f marker=%.3f live=%.3f"),
            Aligned?TEXT("PASS"):TEXT("FAIL"),*ArenaTrack.ToString(),BedClock.StartOffset,BuzzerAt,Previous);
        return Aligned;
    }
    COURT_REPORT(TEXT("MUSIC FAIL missing arena recording"));
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMusicClockTest,"T3.Audio.RegulationClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMusicClockTest::RunTest(const FString&)
{
    struct FCase { int Seconds; double Marker; };
    for (const FCase Fixture : {FCase{60,91.9922}, FCase{90,90.704}, FCase{120,90.398}, FCase{150,90.704}})
    {
        FRegulationMusicClock Clock;
        Clock.TimelineOffset=Fixture.Marker-Fixture.Seconds;
        int Starts=0;
        for (int TickIndex=0;TickIndex<Fixture.Seconds*60;++TickIndex)
            Starts+=Clock.Advance(TickIndex/60.,(TickIndex+1)/60.);
        TestEqual(TEXT("One start"),Starts,1);
        TestTrue(TEXT("Seek never includes negative wait"),Clock.StartOffset>=0);
        if (Clock.Crossing())
        {
            // A normal crossing plays the first sample; its sub-frame lateness is real buzzer error.
            TestEqual(TEXT("Normal crossing plays from sample 0"),Clock.StartOffset,0.);
            TestTrue(TEXT("Lateness under one frame"),Clock.Late>=0 && Clock.Late<1./60);
            TestTrue(TEXT("Buzzer error is the real lateness"),FMath::Abs(Clock.Position()-(Fixture.Marker-Clock.Late))<.00001);
            TestTrue(TEXT("Horn within the release tolerance"),FMath::Abs(Clock.Position()-Fixture.Marker)<.020);
        }
        else
        {
            TestEqual(TEXT("A short match seeks from tip-off"),Clock.StartOffset,Fixture.Marker-Fixture.Seconds);
            TestEqual(TEXT("A short-match seek is never late"),Clock.Late,0.);
            TestTrue(TEXT("Horn aligned"),FMath::Abs(Clock.Position()-Fixture.Marker)<.00001);
        }
        TestTrue(TEXT("No restart at overtime"),!Clock.Advance(Fixture.Seconds,Fixture.Seconds));
        TestEqual(TEXT("Natural tail at normal speed"),Clock.Rate(Clock.Position()-.3,0),1.f);
    }
    FRegulationMusicClock Delayed;
    Delayed.TimelineOffset=-29.602;
    double Mixer=0;
    for (int Second=30;Second<120;++Second)
    {
        Delayed.Advance(Second,Second+1);
        if (Second==30) Mixer=Delayed.StartOffset-.371;
        Mixer+=Delayed.Rate(Mixer+1,119-Second);
    }
    TestTrue(TEXT("Late mixer catches up without a restart"),FMath::Abs(Delayed.Position()-Mixer)<.08);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuSequenceTest,"T3.HUD.MenuMusic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMenuSequenceTest::RunTest(const FString&)
{
    const TArray<FName>& Rotation=MenuRotation();
    TestEqual(TEXT("Menu A plus ten hook and eight build-up takes"),Rotation.Num(),19);
    TestTrue(TEXT("Menu A stays in the rotation"),Rotation.Contains(MenuLoop));
    TestFalse(TEXT("Highlight is retired"),Rotation.ContainsByPredicate([](FName K){ return K.ToString().Contains(TEXT("Highlight")); }));
    // Studio head, 19 Dec: match_v1 (Gemini C, the original title opener) first, HindiCourt second, then the shuffle.
    const TArray<FName>& Openings=MenuOpenings();
    TestEqual(TEXT("Two openings"),Openings.Num(),2);
    TestFalse(TEXT("Openings are not in the shuffle"),Openings.ContainsByPredicate([&](FName K){ return Rotation.Contains(K); }));
    FMenuSequence Sequence;
    FRandomStream Random(7);
    const FName First=Sequence.NextTrack(0,false,Rotation,Random);
    TestEqual(TEXT("match_v1 (Gemini C) opens the menu"),First.ToString(),MenuOpening.ToString());
    auto* Intro=MenuWave(First);
    if (!TestNotNull(TEXT("Gemini C installed"),Intro)) return false;
    TestFalse(TEXT("Gemini C plays once"),bool(Intro->bLooping));
    TestTrue(TEXT("Full Gemini C"),Intro->GetDuration()>90 && Intro->GetDuration()<120);
    Sequence.Started(First,0,Intro->GetDuration());
    TestTrue(TEXT("Keep playing across screens"),Sequence.NextTrack(Intro->GetDuration()-MenuFade-.1f,true,Rotation,Random).IsNone());
    float Now=Intro->GetDuration()-MenuFade;
    const FName Second=Sequence.NextTrack(Now,true,Rotation,Random);
    TestEqual(TEXT("HindiCourt is second"),Second.ToString(),MenuSong.ToString());
    auto* Former=MenuWave(Second);
    if (!TestNotNull(TEXT("HindiCourt installed"),Former)) return false;
    TestFalse(TEXT("HindiCourt plays once"),bool(Former->bLooping));
    const float Duration=Former->GetDuration();
    TestTrue(TEXT("Full HindiCourt"),Duration>85 && Duration<95);
    Sequence.Started(Second,Now,Duration);
    TestTrue(TEXT("HindiCourt plays through"),Sequence.NextTrack(Now+Duration-MenuFade-.1f,true,Rotation,Random).IsNone());
    Now+=Duration-MenuFade;
    FName Previous=Second;
    int OpeningRepeats=0;
    TSet<FName> Bag;
    for (int Draw=0;Draw<3*Rotation.Num();++Draw)
    {
        if (Draw%Rotation.Num()==0) Bag.Reset();
        const FName Key=Sequence.NextTrack(Now,true,Rotation,Random);
        if (!TestFalse(TEXT("Hand over one crossfade early"),Key.IsNone())) return false;
        TestTrue(TEXT("Never the same track twice in a row"),Key!=Previous);
        TestTrue(TEXT("Every rotation track once per shuffle"),Rotation.Contains(Key) && !Bag.Contains(Key));
        OpeningRepeats+=Openings.Contains(Key);
        Bag.Add(Key);
        auto* Wave=MenuWave(Key);
        if (!TestNotNull(TEXT("Rotation track installed"),Wave)) return false;
        Sequence.Started(Key,Now,Wave->GetDuration());
        TestTrue(TEXT("Each track plays through"),
            Sequence.NextTrack(Now+Wave->GetDuration()-MenuFade-.1f,true,Rotation,Random).IsNone());
        Now+=Wave->GetDuration()-MenuFade;
        Previous=Key;
    }
    const FName Back=Sequence.NextTrack(1,false,Rotation,Random);
    TestTrue(TEXT("Return from a match picks up the rotation"),Rotation.Contains(Back) && Back!=Previous);
    OpeningRepeats+=Openings.Contains(Back);
    TestEqual(TEXT("The openings play once"),OpeningRepeats,0);
    UE_LOG(LogTemp,Display,TEXT("MENU ORDER first=%s second=%s rotation=%d once=%d"),*First.ToString(),*Second.ToString(),
        Rotation.Num(),int(OpeningRepeats==0 && !Intro->bLooping && !Former->bLooping));
    return true;
}

// Menu to match (studio head, 19 Dec): the menu track sounding at tip-off fades into the first hook
// through the single player, an equal-power crossfade of the match CrossfadeS. The menu voice is
// faded, never cut, and the deck holds exactly the two voices until the fade ends.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuToMatchTest,"T3.Audio.MenuToMatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMenuToMatchTest::RunTest(const FString&)
{
    float Crossfade=0;
    GConfig->GetFloat(TEXT("MatchMusic"),TEXT("CrossfadeS"),Crossfade,GGameIni);
    TestEqual(TEXT("Match crossfade is 2 s"),Crossfade,2.f);
    TestEqual(TEXT("A first hook with no menu starts at full volume"),FMatchMusicPlan::HookFade(true,false,Crossfade),0.f);
    TestEqual(TEXT("Later hooks crossfade"),FMatchMusicPlan::HookFade(false,false,Crossfade),Crossfade);
    const float Fade=FMatchMusicPlan::HookFade(true,true,Crossfade);
    TestEqual(TEXT("The first hook crossfades out the menu"),Fade,Crossfade);
    const FMusicRequest Hook=DirectorRequest(nullptr,0,Fade,true,1.f);
    TestEqual(TEXT("The player fades the menu over the match crossfade"),Hook.Fade,Crossfade);
    TestFalse(TEXT("The director ramps the hook in"),Hook.OwnFade);
    TestEqual(TEXT("The hook starts from its first sample"),Hook.Offset,0.f);
    struct FFakeVoice { FName Key; float FadeLeft=-1; bool On=true, Cut=false; };
    TArray<FFakeVoice> Voices;
    FMusicDeck Deck;
    Deck.Backend.Start=[&](FName Key,const FMusicRequest&){ return Voices.Add(FFakeVoice{Key}); };
    Deck.Backend.FadeOut=[&](int Id,float S){ Voices[Id].FadeLeft=S; };
    Deck.Backend.Stop=[&](int Id){ Voices[Id].On=false; Voices[Id].Cut=true; };
    Deck.Backend.Playing=[&](int Id){ return Voices.IsValidIndex(Id) && Voices[Id].On; };
    FMusicRequest Menu;
    Menu.Persist=true;
    Menu.Fade=0;
    const int MenuId=Deck.Request(MenuSong,Menu);
    const int HookId=Deck.Request(FName(TEXT("MUS_HookHotline_Lyria4")),Hook);
    TestTrue(TEXT("The hook starts"),HookId>=0 && HookId!=MenuId);
    TestEqual(TEXT("The menu voice fades over the crossfade"),Voices[MenuId].FadeLeft,Crossfade);
    TestFalse(TEXT("The menu voice is never cut"),Voices[MenuId].Cut);
    TestEqual(TEXT("Menu and hook overlap only during the fade"),Deck.ActiveTracks(),2);
    int Frames=0;
    for (;Deck.ActiveTracks()>1 && Frames<600;++Frames)
        for (auto& V:Voices)
            if (V.On && V.FadeLeft>=0 && (V.FadeLeft-=1.f/60)<=1e-4f) V.On=false;
    TestTrue(TEXT("The fade ends after the crossfade"),FMath::Abs(Frames/60.f-Crossfade)<=1.f/60+1e-4f);
    TestEqual(TEXT("Then only the hook sounds"),Deck.ActiveTracks(),1);
    TestEqual(TEXT("The hook is current"),Deck.CurrentKey().ToString(),FString(TEXT("MUS_HookHotline_Lyria4")));
    // Equal power: the director's sin ramp in and the player's Sin fade out keep constant power.
    float Worst=0;
    for (int Step=0;Step<=20;++Step)
    {
        const float Blend=Step/20.f, In=FMath::Sin(Blend*PI*.5f), Out=FMath::Sin((1-Blend)*PI*.5f);
        Worst=FMath::Max(Worst,FMath::Abs(In*In+Out*Out-1));
    }
    TestTrue(TEXT("Equal-power crossfade"),Worst<1e-5f);
    UE_LOG(LogTemp,Display,TEXT("MENU TO MATCH from=%s to=MUS_HookHotline_Lyria4 fade=%.2f overlap=%.3f power=%.6f cut=%d"),
        *MenuSong.ToString(),Hook.Fade,Frames/60.f,Worst,int(Voices[MenuId].Cut));
    return true;
}

// One 3-minute regulation per case through the director's own Plan and NextHook at 60 Hz, with
// the regulation clock that plays the build-up. Audio time equals game time here (no stoppages).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchMusicTest,"T3.Audio.MatchMusic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMatchMusicTest::RunTest(const FString&)
{
    constexpr double FrameS=1./60;
    const TArray<FName> Hooks=ConfigTracks(TEXT("MatchMusic"),TEXT("Hook"));
    TestEqual(TEXT("Ten shared hook takes installed"),Hooks.Num(),10);
    TestFalse(TEXT("Highlight is retired"),Hooks.ContainsByPredicate([](FName K){ return K.ToString().Contains(TEXT("Highlight")); }));
    for (const FName& Key:Hooks)
        if (const USoundWave* Wave=MenuWave(Key)) TestTrue(TEXT("Hooks loop"),bool(Wave->bLooping));
    TArray<FString> Street;
    GConfig->GetArray(TEXT("ArenaMusic.StreetCourt"),TEXT("Playlist"),Street,GGameIni);
    TestEqual(TEXT("Street Court build-up pool"),Street.Num(),8);
    for (const TCHAR* Arena:{TEXT("StreetCourt"),TEXT("Solstice"),TEXT("RetroGym"),TEXT("Boardwalk")})
    for (int Trial=0;Trial<4;++Trial)
    {
        FMusicDirector D;
        D.Plan(Arena,180);
        if (!TestFalse(TEXT("Build-up chosen"),D.ArenaTrack.IsNone())) return false;
        const USoundWave* Song=MenuWave(D.ArenaTrack);
        if (!TestNotNull(TEXT("Build-up installed"),Song)) return false;
        TestFalse(TEXT("Build-up plays once"),bool(Song->bLooping));
        if (FString(Arena)==TEXT("StreetCourt"))
            TestTrue(TEXT("Street Court draws its build-up pool"),Street.ContainsByPredicate(
                [&](const FString& E){ return E.StartsWith(D.ArenaTrack.ToString()+TEXT(",")); }));
        TestEqual(TEXT("Every arena opens on the shared hooks"),D.HookPool.Num(),10);
        FString Sequence;
        double BuildUpAt=-1, Position=-1, LastHookAt=-1;
        int HookStarts=0;
        FName PreviousHook;
        for (int TickNo=0;TickNo<180*60;++TickNo)
        {
            const double Before=TickNo*FrameS, Live=(TickNo+1)*FrameS;
            float Length=0;
            const double CurrentLength=D.HookLength;
            const FName Next=D.NextHook(Before,Before,Length);
            if (!Next.IsNone())
            {
                TestTrue(TEXT("Hooks open at tip-off"),HookStarts || TickNo==0);
                TestTrue(TEXT("A new hook differs from the last"),Next!=PreviousHook);
                if (HookStarts)
                    TestTrue(TEXT("Next hook crossfades in at the end of the current one"),
                        FMath::Abs(Before-(LastHookAt+CurrentLength-D.Crossfade))<=FrameS+1e-6);
                Sequence+=FString::Printf(TEXT(" hook %s @%.3f;"),*Next.ToString(),Before);
                LastHookAt=Before;
                PreviousHook=Next;
                ++HookStarts;
            }
            if (D.BedClock.Advance(Before,Live))
            {
                BuildUpAt=Before;
                Sequence+=FString::Printf(TEXT(" buildup %s @%.3f remaining=%.3f seek=%.3f late=%.4f;"),*D.ArenaTrack.ToString(),
                    Before,180-Before,D.BedClock.StartOffset,D.BedClock.Late);
                TestTrue(TEXT("No new hook within four crossfades of the build-up"),LastHookAt<Before-4*D.Crossfade+FrameS);
            }
        }
        Position=D.BedClock.Position();
        const double Error=Position-D.BuzzerAt;
        Sequence+=FString::Printf(TEXT(" buzzer @180.000 crescendo=%.4f error=%.5f"),Position,Error);
        UE_LOG(LogTemp,Display,TEXT("MATCH MUSIC TEST arena=%s marker=%.4f%s"),Arena,D.BuzzerAt,*Sequence);
        TestTrue(TEXT("Hook plays before the build-up"),HookStarts>=1);
        TestTrue(TEXT("Build-up starts"),BuildUpAt>=0 && D.BedClock.Crossing());
        // Release ruling (19 Dec): a normal build-up is handed offset 0, its first sample.
        TestEqual(TEXT("Build-up starts from its first sample"),D.BedClock.StartOffset,0.);
        TestTrue(TEXT("Build-up enters when the clock left equals its crescendo time"),
            FMath::Abs((180-BuildUpAt)-D.BuzzerAt)<=FrameS+1e-6);
        TestTrue(TEXT("Buzzer error counts the real tick lateness"),
            D.BedClock.Late>=0 && D.BedClock.Late<FrameS && FMath::Abs(Error+D.BedClock.Late)<1e-6);
        TestTrue(TEXT("Crescendo lands on the buzzer within the MUSIC PASS tolerance"),FMath::Abs(Error)<.020);
    }
    // A match shorter than the crescendo enters the build-up partway from tip-off with no hook.
    FMusicDirector Short;
    Short.Plan(TEXT("Solstice"),60);
    TestTrue(TEXT("Short match: no hook"),Short.HookPool.IsEmpty());
    TestTrue(TEXT("Short match: build-up from tip-off"),Short.BedClock.Advance(0,FrameS) && Short.BedClock.StartOffset>0);
    TestFalse(TEXT("Short match: an intentional seek, not a crossing"),Short.BedClock.Crossing());
    TestEqual(TEXT("Short match: seek is exact"),Short.BedClock.StartOffset,double(Short.BuzzerAt)-60);
    TestEqual(TEXT("Short match: never late"),Short.BedClock.Late,0.);
    UE_LOG(LogTemp,Display,TEXT("MATCH MUSIC TEST arena=Solstice short=60 buildup %s seek=%.3f late=%.4f"),
        *Short.ArenaTrack.ToString(),Short.BedClock.StartOffset,Short.BedClock.Late);
    return true;
}
#endif
