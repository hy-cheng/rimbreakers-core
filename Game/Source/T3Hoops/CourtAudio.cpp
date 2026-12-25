#include "CourtAudio.h"
#include "CourtReport.h"
#include "ShotOpenness.h"
#include "Animation/AnimSequence.h"
#include "CourtMarker.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "GameFramework/Actor.h"

namespace
{
struct FCourtSoundSet
{
    const TCHAR* Map;
    FName Crowd, Bed, Chant, Rise, Erupt, Ooh, Groan, Finish, Step, Bounce, Squeak;
    float Beat;
};
#include "CourtSets.inl"

struct FCourtWave
{
    FName Key;
    const TCHAR *Stem;
    float Db, Variance;
    bool Spatial, Loop;
    float VolumeRand;
    int Window;
    FName Group;
    int Max,PerOwner;
    float Retrigger;
    FName Rule, Tier;
    const TCHAR* Event;
};
const FCourtWave WaveBank[] = {
#include "SoundBank.inl"
};
} // namespace
FName FCourtMix::GreenCue(const FMatch& M,int Shooter)
{
    // OnGreen fires inside Shoot, before the transition to flight.
    if (!M.Perfect || M.Ultimate || !M.IsPlayer(Shooter) || M.Owner!=Shooter) return NAME_None;
    const bool Human=M.LocalTeams ? !M.Cpu[Shooter] : Shooter==M.Selected;
    return Human ? FName("UI_PerfectRelease") : NAME_None;
}

FName FCourtMix::GreenRelease(AActor* World,const FMatch& M,int Shooter,bool Auto)
{
    const FName Key=Auto ? NAME_None : GreenCue(M,Shooter);
    const bool Player=M.IsPlayer(Shooter);
    const bool Local=M.LocalTeams ? Player && !M.Cpu[Shooter] : Shooter==M.Selected;
    // One line per green release on this court, so a capture can match every ka-ching (or its
    // absence) to the shooter: local human vs CPU, seats or single player, Auto, Ultimate, layup.
    COURT_REPORT(TEXT("GREEN CUE actor=%d team=%d local=%d cpu=%d seats=%d selected=%d owner=%d auto=%d ultimate=%d lay=%d key=%s"),
        Shooter,M.TeamOf(Shooter),int(Local),int(Player && M.Cpu[Shooter]),int(M.LocalTeams),M.Selected,M.Owner,
        int(Auto),int(M.Ultimate),int(M.Scoop),Key.IsNone() ? TEXT("none") : *Key.ToString());
    if (!Key.IsNone() && World) Cue(World,Key,Shooter);
    return Key;
}

void FCourtMix::Reset()
{
    for (auto &V : Voices)
        if (auto *C = V.Component.Get())
            C->Stop();
    Voices.Reset();
    Music.Stop();
    Finale={};
    for(auto& List:Next) List.Reset();
    for(auto& List:Recent) List.Reset();
    Hero = Big = AudioTime = 0;
    VenueIndex=-1;
    ChantAt=-1;
    PreviousRepair=0;
    for (int I=0; I<FMatch::MaxPlayers; ++I)
    {
        StepDistance[I]=0;
        LastClip[I]=NAME_None;
        Hanging[I]=LandingPending[I]=Fallen[I]=Scuffed[I]=false;
    }
}
void FCourtMix::UltimateSting(AActor* World,int I)
{
    Cue(World,UltimateStingKey,I);
}
void FCourtMix::Cue(AActor *World, FName Key, int I, float Shift, TOptional<float> FinalGain)
{
    if (Heard) Heard->Add(Key);
    if (!World || !World->GetWorld() || I<0 || I>=FMatch::MaxPlayers || Key.IsNone()) return;
    if (VenueIndex<0)
    {
        VenueIndex=0;
        const FString MapName=World->GetWorld()->GetMapName();
        for (int J=0; J<UE_ARRAY_COUNT(CourtSets); ++J)
            if (MapName.EndsWith(CourtSets[J].Map)) { VenueIndex=J; break; }
    }
    const auto& Set=CourtSets[VenueIndex];
    if (!FinalGain.IsSet() && (Key=="AMB_Crowd_Clap" || Key=="AMB_Crowd_Stomp") &&
        Set.Chant!="AMB_Crowd_Chant_ArenaLoop" && Set.Chant!="AMB_Crowd_Chant_GymLoop") return;
    if (Key=="AMB_Crowd_Swell") Key=Set.Erupt;
    else if (Key=="AMB_Crowd_Groan") Key=Set.Groan;
    else if (Key=="CrowdRise") Key=Set.Rise;
    else if (Key=="CrowdOoh") Key=Set.Ooh;
    else if (Key=="CrowdFinish") Key=Set.Finish;
    else if (Key=="SFX_Shoe_Squeak") Key=Set.Squeak;
    else if (Key=="SFX_Ball_Bounce") Key=Set.Bounce;
    else if (Key=="FootPlant") Key=Set.Step;
    const bool FinalRoar=FinalGain.IsSet() && Key==Set.Finish;
    FString CueName=Key.ToString();
    if (!World->GetWorld()->AllowAudioPlayback() || IsRunningDedicatedServer()) return;
    // Never fall back to a generated filename. A recording can be assigned to
    // a specific variation, a manifest event, or a whole gameplay group.
    FString Recorded;
    int Mapped=0;
    const FCourtWave* Wave=nullptr;
    int Count=0,Index=-1;
    for (int J=0; J<UE_ARRAY_COUNT(WaveBank); ++J)
    {
        const auto& W=WaveBank[J];
        if (W.Key!=Key) continue;
        FString Path;
        if (!GConfig->GetString(TEXT("RecordedSFX"),W.Stem,Path,GGameIni) &&
            !GConfig->GetString(TEXT("RecordedSFX"),W.Event,Path,GGameIni) &&
            !GConfig->GetString(TEXT("RecordedSFX"),*CueName,Path,GGameIni))
            Path=FString(TEXT("/Game/Hoops/Audio/Recorded/REC_"))+W.Stem;
        if (!Path.StartsWith(TEXT("/Game/Hoops/Audio/Recorded/")) ||
            !FPackageName::IsValidLongPackageName(Path) || !FPackageName::DoesPackageExist(Path)) continue;
        const int Channel=W.Group=="BallBounce"?0:I;
        if (!FinalRoar && Next[Channel].FindRef(W.Group)>AudioTime) return;
        ++Mapped;
        if (!Recent[Channel].FindOrAdd(Key).Contains(J) && FMath::RandHelper(++Count)==0)
        {
            Wave=&W;
            Index=J;
            Recorded=Path;
        }
    }
    if (!Wave) return;
    auto* Sound=LoadObject<USoundWave>(nullptr,*(Recorded+"."+FPackageName::GetShortName(Recorded)),nullptr,LOAD_NoWarn|LOAD_Quiet);
    if (!Sound) return;
    if(CueName.Contains(TEXT("Rim")) || CueName.Contains(TEXT("Swish")) || CueName.Contains(TEXT("Dribble")) || CueName.Contains(TEXT("Slam")) || CueName.Contains(TEXT("Bounce")))
        Music.ContactDuck=.19f;
    const bool Heroic = Wave->Tier=="1_hero";
    const bool Loud = Wave->Tier=="2_big";
    if (Heroic)
        Hero = 2;
    if (Key=="SFX_Steal_Poke_Tell")
    {
        Hero=.3f;
        for(auto& V:Voices)
            if(V.Key=="SFX_Ult_OffenseTelegraph" && V.Component.IsValid()) V.Component->Stop();
    }
    if (Loud)
        Big = 1.5f;
    FName Group=FinalRoar?FName("FinalRoar"):Wave->Group;
    int Limit=Wave->Max?Wave->Max:Heroic || Key=="UI_Menu_Move"?1:4;
    if(Key=="AMB_Crowd_Swell" || Key=="AMB_Crowd_Groan") {Group="Reaction";Limit=2;}
    int Owner=Group=="BallBounce"?0:I;
    FVoice* Victim=nullptr;
    int Active=0;
    auto Level=[&](const FVoice& V) {
        if(Wave->Rule=="StopQuietest")
            if (auto* PC=World->GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
                return double(V.Gain)/FMath::Max(300.,FVector::Distance(At[V.Actor],PC->PlayerCameraManager->GetCameraLocation()));
        return Wave->Rule=="StopLowestPriority"?double(V.Gain):0.;
    };
    for(auto& V:Voices)
        if(V.Group==Group && V.Component.IsValid() && V.Component->IsPlaying())
        {
            if(Key==V.Key && I==V.Actor && Wave->Loop) return;
            if((Wave->PerOwner && (Owner==V.Actor || Group=="BallBounce")) ||
               (Key=="AMB_Crowd_Swell" && V.Key=="AMB_Crowd_Groan"))
            {
                V.Component->Stop();
                continue;
            }
            ++Active;
            if(!Victim || Level(V)<Level(*Victim)) Victim=&V;
        }
    if(Active>=Limit && Victim) Victim->Component->Stop();
    Next[Owner].Add(Group,AudioTime+Wave->Retrigger);
    auto& List=Recent[Owner].FindOrAdd(Key);
    List.Add(Index);
    while (List.Num()>FMath::Min(Wave->Window,Mapped-1)) List.RemoveAt(0);
    auto *C = NewObject<UAudioComponent>(World);
    C->bAutoActivate = false;
    C->bAutoDestroy = true;
    C->bAllowSpatialization = Wave->Spatial;
    C->SetSound(Sound);
    C->RegisterComponent();
    if (Wave->Spatial)
    {
        FSoundAttenuationSettings Att;
        Att.AttenuationShapeExtents = FVector(300, 0, 0);
        Att.FalloffDistance = 2500;
        Att.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
        Att.dBAttenuationAtMax = -9;
        C->AdjustAttenuation(Att);
        C->SetWorldLocation(At[I]);
    }
    float Gain = FMath::Pow(10.f, (Wave->Db+FMath::FRandRange(-Wave->VolumeRand,Wave->VolumeRand)) / 20),
          Pitch = FMath::Pow(2.f, (Shift + FMath::FRandRange(-Wave->Variance, Wave->Variance)) / 12);
    // Preserve relative library levels. Reserve 5 dB on the effects bus for
    // coincident score, impact and net transients without extra music ducking.
    Gain*=.5623413f;
    if (FinalGain.IsSet()) Gain*=FinalGain.GetValue();
    const bool Core = Wave->Tier=="3_core" || Wave->Tier=="4_loops";
    const float Volume=FinalRoar ? Gain*.01f : Gain * (Core && Hero > 0 ? .631f : 1);
    C->SetVolumeMultiplier(Volume);
    // CC0 drawer and bell takes are 727-754 ms. Brighten them to 393-407 ms.
    const bool Register=Key=="UI_PerfectRelease";
    if (Register) Pitch=1.85f;
    C->SetPitchMultiplier(Pitch);
    Voices.Add({C, Key, Group, I, Gain, Pitch, Wave->Loop, Core, Wave->Tier=="5_bed", FinalRoar});
    if (Key=="SFX_Dunk_RimHangCreak")
        NextCreak[I]=AudioTime+FMath::Max(.1f,Sound->GetDuration()/Pitch-.03f);
    if (Key==Set.Chant) C->FadeIn(4*60.f/144,1,Set.Beat);
    else C->Play();
    // FullMatchProof: one line per started voice so film audio maps to cues.
    static const bool CueProof=FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof"));
    if (CueProof)
        COURT_REPORT(TEXT("AUDIO CUE t=%.3f key=%s actor=%d wave=%s group=%s tier=%s pitch=%.3f gain=%.3f volume=%.3f playing=%d"),
            AudioTime,*Key.ToString(),I,*Recorded,*Group.ToString(),*Wave->Tier.ToString(),Pitch,Gain,Volume,int(C->IsPlaying()));
    if (Register)
        COURT_REPORT(TEXT("GREEN AUDIO actor=%d wave=%s pitch=%.2f seconds=%.3f playing=%d"),
            I,*Recorded,Pitch,Sound->GetDuration()/Pitch,int(C->IsPlaying()));
}

// Trigger on a marker crossing even when presentation seeks across multiple frames.
bool FCourtMix::MoveBounce(const FHooper& P,const UAnimSequence& Seq,float Before,float Position)
{
    if ((!P.CrossAge && !P.Lay && !(P.Hold && P.Finish==EFinish::StepBack)) || P.MoveClip!=Seq.GetFName()) return false;
    for (const auto& N : Seq.Notifies)
        if (Before<N.GetTime() && Position>=N.GetTime())
            if (const auto* E=Cast<UCourtMarker>(N.Notify); E && (E->Cue=="pound_bounce" || E->Cue=="bounce"))
                return true;
    return false;
}

void FCourtMix::PoseCues(AActor* World,const FMatch& M,int I,const UAnimSequence* Seq,
                          float Position,bool Bump,bool Guard)
{
    if (!Seq || M.Paused) return;
    const FName Clip=Seq->GetFName();
    const float Before=LastClip[I]==Clip && Position>=LastPose[I] ? LastPose[I] : -.001f;
    LastPose[I]=Position;
    LastClip[I]=Clip;
    auto Passed=[&](FName Tag) {
        for (const auto& N:Seq->Notifies)
            if (const auto* E=Cast<UCourtMarker>(N.Notify); E && E->Cue==Tag)
                return Before<N.GetTime() && Position>=N.GetTime();
        return false;
    };
    const auto& P=M.A[I];
    const bool Poster=M.PosterVariant>=0 && M.PosterDefender==I;
    // Both binds emit the same marker. Only the defender owns this shared attack.
    // Roster has no kilogram field. Use the bind class plus the power rating for heavy builds.
    const FName Fall=M.Data[I].Power>=75 ? "SFX_Body_FloorFall_Heavy" :
        Guard ? "SFX_Body_FloorFall_Light" : "SFX_Body_FloorFall_Medium";
    if (Poster && Passed("PosterContact"))
    {
        Cue(World,"SFX_Dunk_PowerSlam",M.PosterDunker);
        Cue(World,Fall,I);
        Cue(World,"AMB_Crowd_KnockdownOoh",I);
        Cue(World,"AMB_Crowd_Swell",M.PosterDunker);
        Fallen[I]=true;
    }
    const bool Pull=Clip=="Cel_Rim_Pullup";
    const bool Power=Clip.ToString().StartsWith(TEXT("Power_")) ||
        (M.PosterVariant>=0 && M.PosterDunker==I) || Pull || P.Landing || (M.Phase==EPlay::Dunk && M.Owner==I);
    if (Power && M.BrokenEnd<0 && !Hanging[I] && Passed("rim_hang_start"))
    {
        Hanging[I]=true;
        NextCreak[I]=AudioTime;
    }
    if (Hanging[I])
    {
        if (!Power || M.BrokenEnd>=0 || Passed("let_go") || (!P.Landing && !Pull && M.Phase!=EPlay::Dunk))
        {
            Hanging[I]=false;
            Cue(World,"SFX_Dunk_RimRelease",I);
        }
        else if (AudioTime>=NextCreak[I])
        {
            NextCreak[I]=AudioTime+2;
            Cue(World,"SFX_Dunk_RimHangCreak",I);
        }
    }
    if (Power && (Passed("rim_hang_start") || (P.Landing && Before<0))) LandingPending[I]=true;
    if (LandingPending[I] && (Passed("land") || (!P.Landing && !Pull)))
    {
        Cue(World,"SFX_Dunk_LandSkid",I);
        LandingPending[I]=false;
    }
    if (Passed("plant") && !P.Down && !M.HoldFrame)
    {
        Cue(World,"FootPlant",I);
        StepDistance[I]=0;
    }
    if (!(M.Owner==I && M.Phase==EPlay::Carry && M.HandleBeat.Valid()) && MoveBounce(P,*Seq,Before,Position))
        Cue(World,"SFX_Ball_Bounce",I);
    if (Clip=="Def_Dive_Poke" && Passed("land")) Cue(World,"SFX_Def_DiveSlide",I);
    if (Clip=="Cel_High_Five_A" && Passed("contact")) Cue(World,"SFX_Celeb_HighFive",I);
    if (Bump && !(I&1) && Passed("accent")) Cue(World,"SFX_Celeb_ChestBump",I);
    if (!P.Down) Fallen[I]=false;
    if (P.Down && !Fallen[I] && (Poster ? Passed("hit") : P.Fallen-P.Down>=FMath::Min(.35f,P.Fallen*.33f)))
    {
        Fallen[I]=true;
        Cue(World,Fall,I);
        Cue(World,"AMB_Crowd_KnockdownOoh",I);
    }
    if (Fallen[I] && !Scuffed[I] && (Poster ? Passed("get_up") : P.Down<=FMath::Min(.6f,P.Fallen*.45f)))
    {
        Cue(World,"SFX_Body_GetUpScuff",I);
        Scuffed[I]=true;
    }
    if (!P.Down) Scuffed[I]=false;
}
void FCourtMix::Update(AActor *World, const FMatch &M, float Dt)
{
    Hero = FMath::Max(0.f, Hero - Dt);
    Big = FMath::Max(0.f, Big - Dt);
    AudioTime+=Dt;
    if (!M.Paused && M.BrokenEnd>=0)
    {
        // Shards separate at 120 ms. The broken hoop lands after another 330 ms.
        if (PreviousRepair>1.68f && M.Repair<=1.68f) Cue(World,"SFX_Rim_Break",BreakActor);
        if (PreviousRepair>1.35f && M.Repair<=1.35f) Cue(World,"SFX_Hoop_Crash",BreakActor);
    }
    PreviousRepair=M.Repair;
    const bool WasBuzzer = Music.Buzzer;
    if (World) Music.Update(World,M,Dt);
    if (!Finale.Loaded) Finale.Load();
    const float Left=Music.Buzzer ? 0.f : M.Time;
    const float Rise=WasBuzzer ? 1-FMath::SmoothStep(0.f,.65f,float(Music.TailAge)) : Finale.Progress(Left);
    if (!M.Paused && !WasBuzzer)
    {
        Finale.TickSeconds(Left,[this](int Second)
        {
            if (Second==10) OnFinalTen.Broadcast();
            OnRegulationSecond.Broadcast(Second);
        });
    }
    if (!WasBuzzer && Music.Buzzer)
    {
        // Use the regulation clock edge even when a live shot delays the result.
        Cue(World, "SFX_Game_Buzzer");
        Cue(World,"SFX_Ult_ReleaseImpact");
    }
    for (int I = 0; I < M.PlayerCount(); I++)
    {
        At[I] = FVector(M.A[I].P, 1) * 100;
    }
    if (VenueIndex<0 && World)
    {
        const FString Name=World->GetWorld()->GetMapName();
        VenueIndex=0;
        for (int J=0; J<UE_ARRAY_COUNT(CourtSets); ++J)
            if (Name.EndsWith(CourtSets[J].Map)) { VenueIndex=J; break; }
    }
    const auto& Set=CourtSets[FMath::Max(0,VenueIndex)];
    if (!M.Paused && !Music.Buzzer && Rise>0)
    {
        const int Pulse=Finale.Pulse(Left);
        if (Pulse>Finale.LastPulse)
        {
            Finale.LastPulse=Pulse;
            Cue(World,Pulse%2?"AMB_Crowd_Clap":"AMB_Crowd_Stomp",0,0,
                FMath::Pow(10.f,(Finale.PulseDb-10*(1-Rise))/20.f));
        }
        if (!Finale.Roaring && Left<Finale.RoarS)
        {
            Finale.Roaring=true;
            Cue(World,Set.Finish,0,0,FMath::Pow(10.f,Finale.RoarDb/20.f));
        }
    }
    bool Rail=false;
    for (const auto& P:M.ActiveAthletes()) Rail|=P.Hot;
    const float Bar=4*60.f/144;
    if (Rail && ChantAt<0)
    {
        ChantAt=AudioTime+Bar-FMath::Fmod(Music.Previous+float(Music.BedClock.TimelineOffset),Bar);
        Cue(World,"AMB_Crowd_Stomp");
    }
    if (!Rail) ChantAt=-1;
    auto Running = [&](int I) {
        return M.Phase != EPlay::Inbound && M.A[I].Velocity.Size() > 2 && !M.A[I].Lock;
    };
    Voices.RemoveAll([&](FVoice &V) {
        auto *C = V.Component.Get();
        if (!C)
            return true;
        if (!V.Loop && !C->IsPlaying())
            return true;
        if (M.Paused)
        {
            C->SetPaused(true);
            return false;
        }
        C->SetPaused(false);
        if (V.FinalRoar)
        {
            C->SetVolumeMultiplier(V.Gain*FMath::Max(.01f,Finale.Roar(Left)));
            if (Music.Buzzer) C->FadeOut(.65f,0);
            return Music.Buzzer;
        }
        if (V.Key==Set.Crowd && M.Phase==EPlay::Final && Rise>0)
        {
            C->SetVolumeMultiplier(V.Gain*FMath::Pow(10.f,Finale.BedDb*Rise/20.f));
            C->FadeOut(.65f,0);
            return true;
        }
        if (V.Loop && (M.Phase == EPlay::Final ||
                       (V.Key == "SFX_Foot_RunLoop" && !Running(V.Actor)) ||
                       (V.Key == "SFX_ThirdRail_ActiveLoop" && !M.A[V.Actor].Hot)))
        {
            C->Stop();
            return true;
        }
        if (V.Key==Set.Chant && !Rail)
        {
            C->FadeOut(60.f/144,0);
            return true;
        }
        bool Crowd = V.Key == Set.Crowd;
        if (Crowd)
        {
            C->SetLowPassFilterEnabled(Rise<=0 && M.Phase == EPlay::Tell);
            C->SetLowPassFilterFrequency(2000);
        }
        if (V.Core && V.Loop)
        {
            C->SetWorldLocation(At[V.Actor]);
            if (V.Key == "SFX_Foot_RunLoop")
                C->SetPitchMultiplier(V.Pitch * (M.A[V.Actor].Sprinting ? 1.15f : 1));
        }
        if (Crowd && Rise>0)
        {
            C->SetVolumeMultiplier(V.Gain*FMath::Pow(10.f,Finale.BedDb*Rise/20.f));
            return false;
        }
        C->SetVolumeMultiplier(V.Gain * ((Crowd || V.Bed)     ? (Hero > 0  ? .355f
                                                                 : Big > 0 ? .631f
                                                                           : 1)
                                         : V.Core && Hero > 0 ? .631f
                                                              : 1));
        return false;
    });
    if (M.Paused || M.Phase == EPlay::Final)
        return;
    auto Loop = [&](FName Key, int I) {
        if (!Voices.ContainsByPredicate([&](auto &V) { return V.Actor == I && V.Key == Key; }))
            Cue(World, Key, I);
    };
    Loop(Set.Crowd,0);
    if (!Set.Bed.IsNone()) Loop(Set.Bed,0);
    if (Rail && AudioTime>=ChantAt) Loop(Set.Chant,0);
    // No Ultimate-ready sound at any time (studio, df9a1aa1): the HUD glow alone signals it.
    for (int I = 0; I < M.PlayerCount(); I++)
    {
        const auto& P=M.A[I];
        if (Running(I) && !P.Air && !P.Down && !P.Landing && !M.HoldFrame &&
            !(I==M.Owner && M.Phase==EPlay::Dunk))
        {
            StepDistance[I]+=Dt*P.Velocity.Size();
            if (StepDistance[I]>=(P.Sprinting?1.85f:1.45f))
            {
                Cue(World,Set.Step,I);
                StepDistance[I]=0;
            }
        }
        else StepDistance[I]=0;
        if (M.A[I].Hot)
            Loop("SFX_ThirdRail_ActiveLoop", I);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtSoundRosterTest,"T3.Audio.VenueSets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCourtSoundRosterTest::RunTest(const FString& Parameters)
{
    TSet<FName> Keys;
    for (const auto& Wave:WaveBank)
    {
        Keys.Add(Wave.Key);
        const FString File=FString(TEXT("/Game/Hoops/Audio/"))+Wave.Stem;
        TestFalse(*File,FPackageName::DoesPackageExist(File));
        const FString Take=FString(TEXT("/Game/Hoops/Audio/Recorded/REC_"))+Wave.Stem;
        TestTrue(*Take,FPackageName::DoesPackageExist(Take));
        TestTrue(TEXT("Retain manifest event"),Wave.Event[0]!=0);
    }
    for (const auto& S:CourtSets)
        for (FName Key:{S.Crowd,S.Bed,S.Chant,S.Rise,S.Erupt,S.Ooh,S.Groan,S.Finish,S.Step,S.Bounce,S.Squeak})
            if (!Key.IsNone()) TestTrue(*Key.ToString(),Keys.Contains(Key));
    TestTrue(TEXT("Shared Ultimate activation sting"),Keys.Contains(UltimateStingKey));
    return UE_ARRAY_COUNT(CourtSets)==8;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFinalCrowdTest,"T3.Audio.FinalCrowd",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFinalCrowdTest::RunTest(const FString&)
{
    FFinalCrowd C;
    TArray<int> Seconds;
    int Early=0, Late=0;
    for (int Frame=660;Frame>=0;--Frame)
    {
        const float Left=Frame/60.f;
        for (int Repeat=0;Repeat<2;++Repeat)
            C.TickSeconds(Left,[&](int Second){ Seconds.Add(Second); });
        const int Hit=C.Pulse(Left);
        if (Hit>C.LastPulse)
        {
            C.LastPulse=Hit;
            if (Left>6) ++Early;
            if (Left<=3) ++Late;
        }
    }
    TestEqual(TEXT("One tick per second including horn"),Seconds.Num(),11);
    for (int I=0;I<Seconds.Num();++I) TestEqual(TEXT("Countdown order"),Seconds[I],10-I);
    TestTrue(TEXT("Accelerates"),Early>0 && Late>Early);
    TestEqual(TEXT("Bed starts at unity"),C.Progress(10),0.f);
    TestEqual(TEXT("Roar at horn"),C.Roar(0),1.f);
    TestEqual(TEXT("No hit over horn"),C.Pulse(0),-1);
    C={};
    Seconds.Reset();
    for (float Left:{10.1f,9.95f,7.8f,7.8f})
        C.TickSeconds(Left,[&](int Second){Seconds.Add(Second);});
    TestTrue(TEXT("Hitch preserves ticks without repeats"),Seconds==TArray<int>{10,9,8});
    return true;
}

// Green ka-ching on the studio format (3v3). The cue reads only the final release grade
// (M.Perfect, set in Shoot), never team size, and rings once per green release.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPerfectReleaseCueTrioTest,"T3.Audio.PerfectReleaseCue",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPerfectReleaseCueTrioTest::RunTest(const FString&)
{
    FCourtMix Mix;
    const FName Ching("UI_PerfectRelease");
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.ConfigureQuickMatch();
    M.Live=1;
    M.Gain(0);
    int Athletes=0;
    for (int I:M.Players())
    {
        ++Athletes;
        if (I) M.A[I].P={-6.,double(I)};
    }
    TestEqual(TEXT("Three a side"),Athletes,6);
    auto& P=M.A[0];
    P.P=M.Rim(0)-V2(6.,0);
    P.Face=V2(1,0);
    P.Finish=EFinish::Jumper;
    P.Hold=M.ShotTarget(0);
    M.Selected=0;
    int Calls=0;
    const auto Binding=ShotOpenness::OnGreen.AddLambda([&](const FMatch& Game,int I)
    {
        if (&Game==&M && Mix.GreenCue(Game,I)==Ching) ++Calls;
    });
    M.Shoot();
    ShotOpenness::OnGreen.Remove(Binding);
    TestTrue(TEXT("One local green dispatch before flight"),Calls==1 && M.Perfect && M.Phase==EPlay::Shot);
    M.Selected=1;
    TestTrue(TEXT("AI green is silent"),Mix.GreenCue(M,0).IsNone());
    M.LocalTeams=true;
    M.Cpu[0]=false;
    M.Scoop=true;
    TestEqual(TEXT("Second local shooter rings on a green layup"),Mix.GreenCue(M,0),Ching);
    M.Cpu[0]=true;
    TestTrue(TEXT("Local CPU green is silent"),Mix.GreenCue(M,0).IsNone());
    M.Cpu[0]=false;
    M.Perfect=false;
    TestTrue(TEXT("Untimed or off-window stays silent"),Mix.GreenCue(M,0).IsNone());
    M.Perfect=true;
    M.Ultimate=true;
    TestTrue(TEXT("Ultimate stays silent"),Mix.GreenCue(M,0).IsNone());
    // The court handler logs every decision (GREEN CUE) and matches GreenCue, except under Auto.
    TestTrue(TEXT("Handler: Ultimate stays silent"),Mix.GreenRelease(nullptr,M,0,false).IsNone());
    M.Ultimate=false;
    TestEqual(TEXT("Handler: local human green rings"),Mix.GreenRelease(nullptr,M,0,false),Ching);
    TestTrue(TEXT("Handler: Auto never rings"),Mix.GreenRelease(nullptr,M,0,true).IsNone());
    M.Cpu[0]=true;
    TestTrue(TEXT("Handler: CPU green is silent"),Mix.GreenRelease(nullptr,M,0,false).IsNone());
    return true;
}

// r13 BehindPlay 404: the ka-ching is a one-shot. Every take is a non-looping wave, and it rings
// exactly once per local-human green, never re-triggered while the shot is in flight.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGreenChimeOneShotTest,"T3.Audio.GreenChimeOneShot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGreenChimeOneShotTest::RunTest(const FString&)
{
    const FName Ching("UI_PerfectRelease");
    int Takes=0;
    for (const auto& W:WaveBank)
    {
        if (W.Key!=Ching) continue;
        ++Takes;
        TestFalse(FString::Printf(TEXT("%s bank entry is one-shot"),W.Stem),W.Loop);
        const FString Name=FString(TEXT("REC_"))+W.Stem;
        const FString Path=FString(TEXT("/Game/Hoops/Audio/Recorded/"))+Name+TEXT(".")+Name;
        const USoundWave* Wave=LoadObject<USoundWave>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
        if (TestNotNull(*FString::Printf(TEXT("%s imported"),*Name),Wave))
            TestFalse(*FString::Printf(TEXT("%s bLooping=false"),*Name),bool(Wave->bLooping));
    }
    TestEqual(TEXT("Three ka-ching takes"),Takes,3);

    FCourtMix Mix;
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.ConfigureQuickMatch();
    M.Live=1;
    M.Gain(0);
    TestEqual(TEXT("Three a side"),M.PlayerCount(),6);
    for (int I:M.Players())
        if (I) M.A[I].P={-6.,double(I)};
    auto& P=M.A[0];
    P.P=M.Rim(0)-V2(6.,0);
    P.Face=V2(1,0);
    P.Finish=EFinish::Jumper;
    P.Hold=M.ShotTarget(0);
    M.Selected=0;
    int Greens=0,Rings=0;
    const auto Binding=ShotOpenness::OnGreen.AddLambda([&](const FMatch& Game,int I)
    {
        if (&Game!=&M) return;
        ++Greens;
        if (Mix.GreenRelease(nullptr,Game,I,false)==Ching) ++Rings;
    });
    M.Shoot();
    TestTrue(TEXT("Green release graded"),M.Perfect);
    for (int Frame=0; Frame<120 && M.Phase==EPlay::Shot; ++Frame)
        M.Step(1/60.f,{});
    ShotOpenness::OnGreen.Remove(Binding);
    TestEqual(TEXT("One green dispatch for one release"),Greens,1);
    TestEqual(TEXT("Exactly one ka-ching per green"),Rings,1);
    return true;
}

// Studio ruling df9a1aa1: there is no Ultimate-ready sound at any time; the HUD glow alone
// signals it. Ultimate activation sounds and the green ka-ching stay.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoUltimateReadySoundTest,"T3.Audio.NoUltimateReadySound",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNoUltimateReadySoundTest::RunTest(const FString&)
{
    const FName ReadyLoop("SFX_Ult_ReadyLoop");
    TSet<FName> Keys;
    int Chings=0;
    for (const auto& W:WaveBank)
    {
        Keys.Add(W.Key);
        Chings+=int(W.Key=="UI_PerfectRelease");
        TestFalse(FString::Printf(TEXT("%s is not a ready sound"),W.Stem),
            W.Key==ReadyLoop || FString(W.Stem)==TEXT("SFX_Ult_ReadyLoop") ||
            FString(W.Event).StartsWith(TEXT("Ability.Ultimate.MeterFull")));
    }
    TestFalse(TEXT("Ready loop package deleted"),
        FPackageName::DoesPackageExist(TEXT("/Game/Hoops/Audio/Recorded/REC_SFX_Ult_ReadyLoop")));
    TestTrue(TEXT("Activation sting kept"),Keys.Contains(UltimateStingKey));
    for (const FName Kept:{FName("SFX_Ult_OffenseTelegraph"),FName("SFX_Ult_ReleaseImpact"),FName("SFX_Ult_DefenseWall")})
        TestTrue(Kept.ToString()+TEXT(" kept"),Keys.Contains(Kept));
    TestEqual(TEXT("Green ka-ching takes kept"),Chings,3);

    // Drive the court mix's per-frame cues through selection, fill, spend and refill (3v3).
    // Heard records every Cue request, so the crowd bed proves the frame path ran.
    const auto Court=MakeUnique<FMatch>();
    FMatch& U=*Court;
    U.Start(-1,119,nullptr,180,false,FString(),3);
    U.ConfigureQuickMatch();
    TestEqual(TEXT("Three a side"),U.PlayerCount(),6);
    const int Cost=U.ChargeCost(0,true);
    TestTrue(TEXT("Ultimate has a cost"),Cost>0);
    for (int I:U.Players()) U.A[I].Meter=0;
    FCourtMix Mix;
    TArray<FName> Heard;
    Mix.Heard=&Heard;
    int Ready=0;
    auto Run=[&](int Selected)
    {
        U.Selected=Selected;
        Ready+=int(U.CanAfford(Selected,true));
        for (int Frame=0; Frame<30; ++Frame) Mix.Update(nullptr,U,1/60.f);
    };
    Run(0);
    U.A[0].Meter=Cost;
    Run(0);
    Run(1);
    U.A[2].Meter=U.ChargeCost(2,true);
    Run(2);
    Run(0);
    U.SpendSpecial(0,true);
    TestFalse(TEXT("A spent its Ultimate"),U.CanAfford(0,true));
    Run(0);
    U.A[0].Meter=Cost;
    Run(0);
    TestEqual(TEXT("Ready states exercised"),Ready,4);
    TestTrue(TEXT("Frame cues reached Cue"),Heard.Contains(CourtSets[0].Crowd));
    TestFalse(TEXT("No Ultimate-ready sound across selection, fill, spend and refill"),Heard.Contains(ReadyLoop));
    return true;
}
#endif
