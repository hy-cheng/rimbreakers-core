#include "Hoops.h"
#include "KineticMenu.h"
#include "GameDifficulty.h"
#include "Kismet/KismetSystemLibrary.h"
#include "StealPulse.h"
#include "TakeoffRipple.h"
#include "DoubleCrossTiming.h"
#include "HangProof.h"
#include "PostProof.h"
#include "ShotMeter.h"
#include "CourtPaint.h"
#include "ValCrisp.h"
#include "FrontAudio.h"
#include "FinishProof.h"
#include "HeightAudit.h"
#if WITH_EDITOR
#include "HighResScreenshot.h"
#include "QAShots.h"
#include "RenderingThread.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/GameViewportClient.h"
#endif
#include "PowerDunks.h"
#include "TitleReveal.h"
#include "MediaTexture.h"
#include "GameFramework/GameUserSettings.h"
#include "CardState.h"
#include "TrioCues.h"
#include "TrioSkills.h"
#include "LoadingTips.h"
#include "Kismet/GameplayStatics.h"
#include "CourtReport.h"
#include "CourtAudio.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SpotLight.h"
#include "EngineUtils.h"
#include "Components/SpotLightComponent.h"
#include "CourtCameraActor.h"
#include "Camera/CameraComponent.h"
#include "CourtGlyphDraw.h"
#include "CanvasTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Misc/ScopeExit.h"
#include "ArcProof.h"
#include "LanternProof.h"

namespace
{
const FIntPoint DisplaySizes[]={{1280,720},{1600,900},{1920,1080},{2560,1440},{3840,2160}};
FColor Hex(const TCHAR *S)
{
    return FColor::FromHex(S);
}
const FColor Colors[] = {Hex(TEXT("FF4D5A")), Hex(TEXT("D8FF3E")), Hex(TEXT("8B5CF6")), Hex(TEXT("00B894"))};
struct FPick {FName Id;};
const FPick Pool[]={
    {TEXT("val_kovacs")},
    {TEXT("camille_laurent")},
    {TEXT("dani_reyes")},
    {TEXT("ji_yeon_park")},
    {TEXT("sina_taufa")},
    {TEXT("ishani_menon")},
    {TEXT("luana_ferraz")},
    {TEXT("tala_dizon")},
    {TEXT("mina_takahashi")},
    {TEXT("amara_okafor")},
    {TEXT("soraia_vance")},
    {TEXT("freya_lindqvist")},
    {TEXT("defne_aksoy")},
    {TEXT("nadege_pierre_louis")},
    {TEXT("saran_batbayar")},
    {TEXT("nour_el_sayed")},
    {TEXT("james")},
};
const FColor Navy = Hex(TEXT("141D2E")), White = Hex(TEXT("F7F9FC")), Gold = Hex(TEXT("FDD102"));
FLinearColor Ink(FColor C, float Alpha = 1)
{
    auto L = FLinearColor::FromSRGBColor(C);
    L.A = Alpha;
    return L;
}
// Interpolate opacity across one annulus. No overlapping rings or pixels inside the ball.
void DrawShotHalo(UCanvas* Surface,V2 Origin,double Inner,double Reach,FColor Color,float Peak)
{
    CourtPaint::FCompactPaint Paint(Surface);
    Paint.S=1.f; // project directly into physical canvas pixels
    constexpr int Steps=48, Layers=6;
    Paint.Batch.Reserve(Steps*Layers*2);
    V2 A(1,0);
    for (int J=1;J<=Steps;++J)
    {
        const V2 B=V2(1,0).GetRotated(360.*J/Steps);
        for (int K=0;K<Layers;++K)
        {
            const float U=float(K)/Layers, V=float(K+1)/Layers;
            const double R=Inner+Reach*U, T=Inner+Reach*V;
            const auto NearInk=Ink(Color,ShotMeter::Opacity(U,Peak));
            const auto FarInk=Ink(Color,ShotMeter::Opacity(V,Peak));
            Paint.Tri(Origin+A*R,Origin+A*T,Origin+B*R,NearInk);
            Paint.Batch.Last().V1_Color=FarInk;
            Paint.Tri(Origin+B*R,Origin+A*T,Origin+B*T,FarInk);
            Paint.Batch.Last().V0_Color=NearInk;
        }
        A=B;
    }
    Paint.Flush();
}
} // namespace
AHoopsMode::AHoopsMode()
{
    HUDClass = ACourtHUD::StaticClass();
    DefaultPawnClass = nullptr;
}
ACourtHUD::ACourtHUD()
{
    PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void ACourtHUD::BeginPlay()
{
    const double SetupAt=FPlatformTime::Seconds();
    Super::BeginPlay();
#if WITH_EDITOR
    QAShots::Begin();
#endif
    ShotOpenness::OnGreen.AddWeakLambda(this,[this](const FMatch& Game,int I)
    {
        // This court only (never a forecast copy); the mix decides, logs GREEN CUE and plays.
        if (&Game==&M) Mix.GreenRelease(this,Game,I,Auto);
    });
    ShotOpenness::OnRelease.AddWeakLambda(this,[this](const FMatch& Game,int I,
        const FShotGrade& Grade,const ShotOpenness::FRead& Open)
    {
        if (&Game!=&M) return; // Ignore forecasts and other courts.
        ShotActor=I;
        ShotAt=Age;
        TopGrade.Release(Game,Grade.Band,Open,Age);
        ReleaseBand=Grade.Band;
        ShotLine=ShotMeter::Describe(Game,I,Grade,Open);
        COURT_REPORT(TEXT("SHOT DEBUG %s | actor=%d frame=%d pct=%.1f distance=%.1f"),
            *ShotLine,I,Regulation.Frame,Game.ChancePct,Game.Distance);
    });
    Inputs.Load();
    const bool TestMatch=FParse::Param(FCommandLine::Get(),TEXT("RB3v3Test"));
    const bool DebugDefault=ShotMeter::DebugDefault(UE_BUILD_SHIPPING,TestMatch);
    ShotDebug=DebugDefault;
    GConfig->GetBool(TEXT("Rimbreakers"),TEXT("ShotDebug"),ShotDebug,GGameUserSettingsIni);
    if (FParse::Param(FCommandLine::Get(),TEXT("ShotDebug"))) ShotDebug=true;
    if (FParse::Param(FCommandLine::Get(),TEXT("NoShotDebug"))) ShotDebug=false;
    COURT_REPORT(TEXT("SHOT DEBUG MODE shipping=%d rb3=%d default=%d active=%d"),
        int(UE_BUILD_SHIPPING),int(TestMatch),int(DebugDefault),int(ShotDebug));
    LoadActionBanners();
#if WITH_EDITOR
    // Row 13 keeps signature feedback in the input readout. Retain the art review fixture only.
    if (FParse::Param(FCommandLine::Get(),TEXT("SkillBannerProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("ThemeProof")))
        SkillAtlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Hoops/SkillBanner/SkillBanner.SkillBanner"));
#endif
    InitCountdown();
    DebugHud = FParse::Param(FCommandLine::Get(), TEXT("debughud"));
    if (DebugHud)
        PlayerOwner->ConsoleCommand(TEXT("stat fps"));
    Auto = FParse::Param(FCommandLine::Get(), TEXT("autoplay"));
    FParse::Value(FCommandLine::Get(), TEXT("seed="), Seed);
    FParse::Value(FCommandLine::Get(), TEXT("-matchlength="), MatchLength);
    FParse::Value(FCommandLine::Get(), TEXT("stills="), Capture);
    FParse::Value(FCommandLine::Get(), TEXT("frames="), Movie);
    Showcase = FParse::Param(FCommandLine::Get(), TEXT("reviewstills")) && !Capture.IsEmpty();
    bool Verify=FParse::Param(FCommandLine::Get(),TEXT("autotest")) &&
                !FString(FCommandLine::Get()).Contains(TEXT("-autotest="));
#if WITH_EDITOR
    // U1 opt-in input replay uses production travel, then hands back to the normal capture.
    FrontJourney=FParse::Param(FCommandLine::Get(),TEXT("TrioJourney")) &&
        !GetWorld()->URL.HasOption(TEXT("JourneyComplete"));
    if (FrontJourney) { Verify=false; MatchLength=0; }
#endif
    TArray<FString> Maps;
    GConfig->GetArray(TEXT("QuickPlay"),TEXT("Arena"),Maps,GGameIni);
    for(const auto& Map:Maps) if(FPackageName::DoesPackageExist(Map)) Arenas.AddUnique(Map);
    if(Arenas.IsEmpty()) Arenas.Add(TEXT("/Game/Solstice"));
    for (int J=0; J<Arenas.Num(); ++J)
    {
        const FString CourtKey=FPackageName::GetShortName(Arenas[J]);
        if (GetWorld()->GetMapName().EndsWith(CourtKey)) Venue=J;
        FString Label=CourtKey;
        for (int K=CourtKey.Len()-1; K>0; --K)
            if (FChar::IsUpper(CourtKey[K]) && FChar::IsLower(CourtKey[K-1])) Label.InsertAt(K,TEXT(' '));
        CourtNames.Add(Label);
        const FString ImagePath=TEXT("/Game/Hoops/Brand/Court_")+CourtKey;
        CourtPreviews.Add(FPackageName::DoesPackageExist(ImagePath) ?
            LoadObject<UTexture2D>(nullptr,*(ImagePath+TEXT(".Court_")+CourtKey)) : nullptr);
    }
    const bool Measure=Verify && FParse::Param(FCommandLine::Get(),TEXT("unitaverage"));
    // Shipping ignores the positional map URL. Travel only to a registered
    // local Quick Play venue before starting any instrumentation or actors.
    if(Verify)
    {
        FString Requested;
        if(FParse::Value(FCommandLine::Get(),TEXT("-testarena="),Requested))
        {
            if (Measure && Requested==TEXT("Court_Exhibition") &&
                UGameplayStatics::GetCurrentLevelName(this)!=Requested)
            {
                SetActorTickEnabled(false);
                bShowHUD=false;
                UGameplayStatics::OpenLevel(this,TEXT("/Game/Court_Exhibition"),true);
                return;
            }
            for(const auto& Path:Arenas)
            {
                if(FPackageName::GetShortName(Path)!=Requested || Path==Arenas[Venue]) continue;
                SetActorTickEnabled(false);
                bShowHUD=false;
                UGameplayStatics::OpenLevel(this,FName(Path),true);
                return;
            }
        }
        COURT_REPORT(TEXT("COURT loaded=%s"),*GetWorld()->GetMapName());
    }
    const bool PlainCourt=GetWorld()->URL.HasOption(TEXT("Exhibition")) || FParse::Param(FCommandLine::Get(),TEXT("RB3v3Test"));
    // Play90 / Watch90 are legacy pair launchers. A menu draft always uses the selected profile.
    if (PlainCourt && GetWorld()->URL.HasOption(TEXT("Exhibition")) && !Verify) MatchLength=0;
    bool KeepVenue=Measure && FParse::Param(FCommandLine::Get(),TEXT("ProfileVenue"));
#if WITH_EDITOR
    KeepVenue |= Verify && !Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("RingSurfaceProof"));
#endif
    if (PlainCourt && !KeepVenue &&
        UGameplayStatics::GetCurrentLevelName(this)!=TEXT("Court_Exhibition"))
    {
        SetActorTickEnabled(false);
        bShowHUD=false;
        UGameplayStatics::OpenLevel(this,TEXT("/Game/Court_Exhibition"),true,TEXT("Exhibition"));
        return;
    }
    const FURL& URL=GetWorld()->URL;
    const bool RequestedDraft=URL.HasOption(TEXT("Draft")) || URL.HasOption(TEXT("Trio")) ||
        URL.HasOption(TEXT("Seats")) || URL.HasOption(TEXT("ContinueWatch"));
    FTrioFront::FTravel Game;
    const bool Travelled=RequestedDraft && FTrioFront::DecodeTravel(URL,Game,DraftError);
    M.TeamSize=Travelled ? Game.TeamSize :
        (PlainCourt || URL.HasOption(TEXT("Trio")) ? FTrioFront::PerTeam : 2);
    const int Count=M.PlayerCount();
    ResetPicks();
    Seats.Reset(M.TeamSize);
    TArray<FName> Lineup;
    if (Travelled)
    {
        Seed=Game.Seed;
        Side=Game.Side;
        Lineup=MoveTemp(Game.Lineup);
        Seats.Enabled=!Game.IsExhibition() && Seats.Decode(Game.Seats);
        Seats.Continue=Game.ContinueWatch;
        Auto=Seats.Enabled && Watching();
        if (Seats.Enabled) MatchLength=0;
    }
    else if (RequestedDraft)
    {
        // Preserve the rejected format for editing. Never start a fallback game.
        Seats.Enabled=!PlainCourt;
        Auto=false;
    }
    else
    {
        Seats.Enabled=false;
        // Explicit command-line fixtures may intentionally bypass menu rules.
        FString Raw;
        FParse::Value(FCommandLine::Get(),TEXT("-lineup="),Raw,false);
        if (IsExhibition()) FParse::Value(FCommandLine::Get(),TEXT("-Draft="),Raw,false);
        TArray<FString> Tokens;
        Raw.ParseIntoArray(Tokens,TEXT(","));
        for (const FString& Token:Tokens) Lineup.Add(FName(*Token));
        if (IsExhibition() && !FMatch::ValidLineup(Lineup,M.TeamSize)) Lineup.Reset();
    }
    for (int I=0;I<Count;++I)
    {
        if (Lineup.Num()==Count)
            for (int J=0;J<int(UE_ARRAY_COUNT(Pool));++J)
                if (Pool[J].Id==Lineup[I]) Picks[I]=J;
        Draft[I]=Pool[Picks[I]].Id;
    }
    HeroRoster=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    static_assert(UE_ARRAY_COUNT(Pool)==UE_ARRAY_COUNT(Heroes));
    HeroArt.SetNum(UE_ARRAY_COUNT(Pool));
    for(int J=0;J<int(UE_ARRAY_COUNT(Pool));++J)
    {
        FString Path,Mesh,Section=TEXT("Athlete.")+Pool[J].Id.ToString();
        GConfig->GetString(*Section,TEXT("Portrait"),Path,GGameIni);
        FacePool.Add(LoadObject<UTexture2D>(nullptr,*Path));
        auto& Info=Heroes[J];
        Info.Row=HeroRoster->FindRow<FAthleteRow>(Pool[J].Id,TEXT("Hero card"));
        GConfig->GetString(*Section,TEXT("Base"),Info.Body,GGameIni);
        GConfig->GetString(TEXT("TeamSelectPosition"),*Info.Body,Info.PositionHint,GGameIni);
        Info.Body=Info.Body.ToUpper();
        GConfig->GetInt(*Section,TEXT("Rarity"),Info.Rarity,GGameIni);
        FString Hue;
        GConfig->GetString(TEXT("ChargeCard"),*Pool[J].Id.ToString(),Hue,GGameIni);
        Info.Tint=Ink(Hex(*Hue));
        if(Verify)
        {
            GConfig->GetString(*Section,TEXT("Mesh"),Mesh,GGameIni);
            if(FacePool.Last() && LoadObject<USkeletalMesh>(nullptr,*Mesh)) ++Loaded;
        }
    }
    const int JoinedSides = Seats.Enabled && !Auto ? (int(Seats.HasHuman(0)) | (int(Seats.HasHuman(1)) << 1)) : 0;
    if(Verify)
    {
        COURT_REPORT(TEXT("AI ROSTER loaded=%d"),Loaded);
        auto* Rules=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_Rules.DT_Rules"));
        const auto& Check=Rules->FindRow<FCourtRules>("QuickMatch",TEXT("Verify"))->Verification;
        Seed=Check.Seed;
        FParse::Value(FCommandLine::Get(),TEXT("-seed="),Seed);
        if(!MatchLength && !IsExhibition()) MatchLength=Check.LengthS;
        Auto=true;
        M.Start(-1,Seed,(IsTrio() || Lineup.Num()==Count)?Draft:Check.Lineup.GetData(),MatchLength,true,UGameplayStatics::GetCurrentLevelName(this),M.TeamSize);
        if (IsExhibition()) MatchLength=FMath::RoundToInt(M.Time);
        M.Harness=true;
    }
    else M.Start(Auto || Seats.Enabled ? -1 : Side, Seed, Draft, MatchLength, false,
                 UGameplayStatics::GetCurrentLevelName(this),M.TeamSize,JoinedSides);
    M.ConfigureQuickMatch();
    if (!IsExhibition() && Auto && !Verify && !M.Basics && !Showcase && Capture.IsEmpty()) Seats.Enabled=true;
    M.LocalTeams=Seats.Enabled && !Auto;
    Menu = !IsExhibition() && !Travelled && !Auto && !Showcase && !FParse::Param(FCommandLine::Get(), TEXT("directmatch"));
    if (M.Basics)
    {
        Menu = false;
        Auto = true;
        Pad = true;
    }
    Cam = GetWorld()->SpawnActor<ACourtCameraActor>();
    PlayerOwner->bAutoManageActiveCameraTarget = false;
    PlayerOwner->SetViewTarget(Cam);
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    auto *CC = Cam->GetCameraComponent();
    CC->bConstrainAspectRatio = false;
    InitLegendarySplash();
    BindActionBanners();
    auto Tune = [&](const TCHAR *Name, float &Value) {
        GConfig->GetFloat(TEXT("Broadcast"), Name, Value, GGameIni);
    };
    Tune(TEXT("HeightM"), HeightM);
    Tune(TEXT("PitchDeg"), PitchDeg);
    const FString ArenaSection = TEXT("Arena.") + UGameplayStatics::GetCurrentLevelName(this);
    GConfig->GetFloat(*ArenaSection, TEXT("PitchDeg"), PitchDeg, GGameIni);
    Headroom.Read(ArenaSection);
    RingTheme.Load(UGameplayStatics::GetCurrentLevelName(this));
    CourtView.Load(M.TeamSize);
    Tune(TEXT("FovDeg"), FovDeg);
    Tune(TEXT("DampingS"), DampingS);
    Tune(TEXT("GroundFilterS"), GroundFilterS);
    TraceCamera = FParse::Param(FCommandLine::Get(), TEXT("cameratrace"));
    Tune(TEXT("DeadZoneM"), DeadZoneM);
    auto Timing = [&](const TCHAR* Key, float& Seconds) {
        GConfig->GetFloat(TEXT("ChargeCard"), Key, Seconds, GGameIni);
        Seconds = FMath::Max(.01f, Seconds);
    };
    Timing(TEXT("BreathS"), BreathS);
    Timing(TEXT("SweepS"), SweepS);
    Timing(TEXT("SparkS"), SparkS);
    Timing(TEXT("BurstS"), BurstS);
    for (int I=0; I<M.PlayerCount(); ++I)
    {
        FString Color;
        ReadyTint[I]=GConfig->GetString(TEXT("ChargeCard"), *M.Data[I].Id.ToString(), Color, GGameIni)
                     ? Hex(*Color) : Colors[I%UE_ARRAY_COUNT(Colors)];
        ReadySince[I]=-1;
        SkillChanged[I]=Fired[I]=-10;
    }
    CC->SetFieldOfView(FovDeg);
    Profile = (DebugHud || IsExhibition() || Measure) && Auto && FParse::Param(FCommandLine::Get(), TEXT("unitaverage"));
    if (Profile) FrameProfile.Begin(M.Time);
    if (Profile)
        PlayerOwner->ConsoleCommand(TEXT("stat unit"));
    Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Hoops/M_Paint.M_Paint"));
    for (FString S : {FString("Cube"), FString("Sphere"), FString("Cylinder")})
        Geometry.Add(LoadObject<UStaticMesh>(nullptr, *(TEXT("/Engine/BasicShapes/") + S + TEXT(".") + S)));
    Arena = GetWorld()->SpawnActor<AActor>();
    const double CourtAt=FPlatformTime::Seconds();
    Court();
    if (M.TeamSize==3)
    {
        StealPulse::Prepare(Suction,Arena,Geometry[1]);
        TakeoffRipple::Prepare(PressureMeshes,Arena,Geometry[1]);
    }
    LoadArtStyle();
    if (IsExhibition() || Measure)
        COURT_REPORT(TEXT("EXHIBITION map=%s players=%d regulation=%.1f clock=%.1f board=%.1f endOn=%d"),
            *GetWorld()->GetMapName(),Players.Num(),M.Time,M.T.Possession,M.T.SecondChance,int(CourtView.IsBehindPlay()));
    Pose(0);
    if (FParse::Param(FCommandLine::Get(),TEXT("StartupAudit")))
        UE_LOG(LogTemp,Display,TEXT("TIP SETUP rosterAndHudMs=%.2f courtAndPoseMs=%.2f"),
            (CourtAt-SetupAt)*1000,(FPlatformTime::Seconds()-CourtAt)*1000);
    BrandLogo=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Hoops/Brand/Logo.Logo"));
    BrandStills=M.Harness && !Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("brandstills"));
    GConfig->GetBool(TEXT("Rimbreakers"),TEXT("ReducedMotion"),ReducedMotion,GGameUserSettingsIni);
    if (Menu && !FParse::Param(FCommandLine::Get(),TEXT("fullscreen")))
    {
        bool SavedDisplay=false;
        GConfig->GetBool(TEXT("Rimbreakers"),TEXT("SavedDisplay"),SavedDisplay,GGameUserSettingsIni);
        if (SavedDisplay)
            if (auto* Settings=UGameUserSettings::GetGameUserSettings())
                Settings->ApplyResolutionSettings(false);
    }
    if (RequestedDraft && !Travelled) { Cursor=1; OpenFront(EFront::Draft); }
    else if (BrandStills && FParse::Param(FCommandLine::Get(),TEXT("tipstill"))) OpenFront(EFront::Loading);
    else if (Menu && FParse::Param(FCommandLine::Get(),TEXT("watchsetup")))
    {
        HomeChoice=1;
        M.TeamSize=FTrioFront::PerTeam;
        CourtView.Load(M.TeamSize);
        ResetPicks();
        Seats.Reset(M.TeamSize);
        Seats.Enabled=true;
        OpenFront(EFront::Controllers);
    }
    else if (Menu || BrandStills) OpenFront(EFront::Press);
#if WITH_EDITOR
    if (Verify && FParse::Param(FCommandLine::Get(),TEXT("HomeHandleCheck")))
    {
        const int Size=M.TeamSize;
        ReducedMotion=false;
        OpenFront(EFront::Home);
        M.TeamSize=Size;
    }
#endif
    CourtTime.Begin(UGameplayStatics::GetCurrentLevelName(this)==TEXT("Finals"),
        !Menu && !Showcase && (!M.Harness || FParse::Param(FCommandLine::Get(),TEXT("clockproof"))),
        Cam->GetActorLocation());
}
UStaticMeshComponent *ACourtHUD::Shape(int Kind, FVector Location, FVector Size, FColor Color, float Yaw)
{
    auto *C = NewObject<UStaticMeshComponent>(Arena);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetStaticMesh(Geometry[Kind]);
    C->SetWorldTransform(FTransform(FRotator(0, Yaw, 0), Location * 100, Size));
    if (!Palette.Contains(Color))
    {
        auto *Mat = UMaterialInstanceDynamic::Create(Paint, this);
        Mat->SetVectorParameterValue("Ink", Ink(Color) * 1.25f);
        Palette.Add(Color, Mat);
    }
    C->SetMaterial(0, Palette[Color]);
    C->RegisterComponent();
    return C;
}
void ACourtHUD::Court()
{
    for (TActorIterator<ASpotLight> It(GetWorld()); It; ++It)
        if (It->ActorHasTag("AthleteKey"))
            Key = It->FindComponentByClass<USpotLightComponent>();
    ensure(Key.IsValid());
    if (Key.IsValid() && UGameplayStatics::GetCurrentLevelName(this)==TEXT("Court_Exhibition"))
    {
        // The plain court has direct light from thirty spots. Only the two
        // opposing key pairs need dynamic shadows from the moving rigs.
        const double KeyX=FMath::Abs(Key->GetComponentLocation().X);
        for (TActorIterator<ASpotLight> It(GetWorld()); It; ++It)
        {
            auto* Spot=It->FindComponentByClass<USpotLightComponent>();
            if (Spot && !FMath::IsNearlyEqual(FMath::Abs(Spot->GetComponentLocation().X),KeyX,1.))
                Spot->SetCastShadows(false);
        }
        // No surrounding architecture to trace on this isolated floor.
        auto& PP=Cam->GetCameraComponent()->PostProcessSettings;
        PP.bOverride_DynamicGlobalIlluminationMethod=true;
        PP.DynamicGlobalIlluminationMethod=EDynamicGlobalIlluminationMethod::None;
        PP.bOverride_ReflectionMethod=true;
        PP.ReflectionMethod=EReflectionMethod::ScreenSpace;
    }
    for (int I = 0; I<M.PlayerCount(); ++I)
    {
        for (int J = 0; M.TeamSize!=3 && J < 24; J++)
        {
            auto *Arc = Arcs[I][J] = Shape(0, {}, {.04, .04, .3}, J % 3 ? Gold : White);
            Arc->SetRenderCustomDepth(true);
            Arc->SetCustomDepthStencilValue(42);
            Arc->SetCastShadow(false);
        }
        const FString Section = TEXT("Athlete.") + M.Data[I].Id.ToString();
        FString Portrait;
        GConfig->GetString(*Section, TEXT("Portrait"), Portrait, GGameIni);
        Portraits.Add(LoadObject<UTexture2D>(nullptr, *Portrait));
        if (!Menu)
        {
            const FString Id=M.Data[I].Id.ToString();
            ResultFaces.Add(LoadObject<UTexture2D>(nullptr,*(TEXT("/Game/Hoops/Results/")+Id+TEXT(".")+Id)));
            MonoFaces.Add(LoadObject<UTexture2D>(nullptr,*(TEXT("/Game/Hoops/Results/Mono/")+Id+TEXT(".")+Id)));
        }
        Players.AddDefaulted();
        Hair.AddDefaulted();
        BindAthlete(I);
    }
    InstallGoals();
    Ball = Shape(1, {}, {.27, .27, .27}, FColor::White);
    Ball->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Look/M_Ball.M_Ball")));
}

void ACourtHUD::BindAthlete(int I)
{
    const FString Section=TEXT("Athlete.")+M.Data[I].Id.ToString();
    FString Path,Folder,Base;
    if (Players[I]) Players[I]->DestroyComponent();
    if (Hair[I]) Hair[I]->DestroyComponent();
    Playing[I]=NAME_None;
    PoseAge[I]=0;
    TrioPlayback[I]={};
    float Scale = 1;
    GConfig->GetString(*Section, TEXT("Mesh"), Path, GGameIni);
    GConfig->GetString(*Section, TEXT("MaterialFolder"), Folder, GGameIni);
    GConfig->GetString(*Section, TEXT("Base"), Base, GGameIni);
    GConfig->GetString(*Section, TEXT("Clips"), ClipFolder[I], GGameIni);
    GConfig->GetFloat(*Section, TEXT("Scale"), Scale, GGameIni);
    auto *Mesh = LoadObject<USkeletalMesh>(nullptr, *Path);
    checkf(Mesh && Scale > 0, TEXT("Invalid athlete %s"), *Section);
    auto *Body = NewObject<USkeletalMeshComponent>(Arena);
    Players[I]=Body;
    Body->ComponentTags.Add(FName(*Base));
    Body->SetSkeletalMesh(Mesh);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    Body->SetWorldScale3D(FVector(Scale));
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(),TEXT("HeightAudit")))
        UE_LOG(LogTemp,Display,TEXT("HEIGHT CAST %d %s %.7f"),I,*M.Data[I].Id.ToString(),Scale);
#endif
    Body->SetRenderCustomDepth(true);
    Body->SetCustomDepthStencilValue(41);
    Body->RegisterComponent();
    const auto &Ref = Mesh->GetRefSkeleton();
    FQuat Rest = FQuat::Identity;
    for (int Bone = Ref.FindBoneIndex("head"); Bone != INDEX_NONE; Bone = Ref.GetParentIndex(Bone))
        Rest = Ref.GetRefBonePose()[Bone].GetRotation() * Rest;
    HeadLocal[I] = Rest.UnrotateVector(FVector::RightVector);
    UTexture2D* TeamFabric=nullptr;
    if (IsTrio())
    {
        FString Hero=FPaths::GetCleanFilename(Folder);
        Hero.RemoveFromEnd(TEXT("_v3"));
        const FString Atlas=FString::Printf(TEXT("T_%s_Kit_%s"),*Hero,M.TeamOf(I)==1 ? TEXT("Away") : TEXT("Home"));
        TeamFabric=LoadObject<UTexture2D>(nullptr,*(Folder / Atlas + TEXT(".") + Atlas));
        COURT_REPORT(TEXT("KIT player=%d team=%d atlas=%s"),I,M.TeamOf(I),*GetNameSafe(TeamFabric));
    }
    for (FName Slot : Body->GetMaterialSlotNames())
    {
        FString Name = TEXT("MI_") + Slot.ToString();
        auto *MI = LoadObject<UMaterialInterface>(nullptr, *(Folder / Name + TEXT(".") + Name));
        check(MI);
        auto* Instance=Body->CreateDynamicMaterialInstance(Body->GetMaterialIndex(Slot), MI);
        const bool Fabric=Name.EndsWith(TEXT("_Knit")) || Name.EndsWith(TEXT("_ClothMatte")) ||
            Name.EndsWith(TEXT("_ClothGloss")) || Name.EndsWith(TEXT("_Trim"));
        if (M.Data[I].Id=="james" && TeamFabric)
            Instance->SetTextureParameterValue(TEXT("BaseColor"),TeamFabric);
        else if (Fabric && TeamFabric)
        {
            Instance->SetTextureParameterValue(TEXT("TeamFabric"),TeamFabric);
            Instance->SetScalarParameterValue(TEXT("KitHeight"),Mesh->GetImportedBounds().GetBox().Max.Z);
            Instance->SetScalarParameterValue(TEXT("UseTeamKit"),1.f);
        }
        else if (Fabric && M.TeamOf(I)==1)
            for (int J:M.TeamPlayers(0))
                if (M.Data[J].Id==M.Data[I].Id) { AwayCloth.Add(Instance); break; }
    }
    Coat[I]=CoatV[I]=V2::ZeroVector;
    SpringAngle[I].Reset();
    SpringVelocity[I].Reset();
    Hair[I]=nullptr;
    FString Stem=Path.Left(Path.Find(TEXT("."),ESearchCase::IgnoreCase,ESearchDir::FromEnd));
    if(Stem.EndsWith(TEXT("SK_Val_v3"))) Stem.LeftChopInline(3);
    Stem+=TEXT("_Hair");
    if(!FPackageName::DoesPackageExist(Stem)) return;
    auto* Rig=LoadObject<USkeletalMesh>(nullptr,*(Stem+TEXT(".")+FPackageName::GetShortName(Stem)));
    if(!Rig || Rig->GetRefSkeleton().GetNum()<2) return;
    auto* Follower=NewObject<UPoseableMeshComponent>(Arena);
    Follower->SetSkinnedAssetAndUpdate(Rig);
    Follower->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Follower->SetRenderCustomDepth(true); Follower->SetCustomDepthStencilValue(41);
    Follower->RegisterComponent();
    for(int Slot=0;Slot<Body->GetNumMaterials();++Slot)
    {
        FString Name=Mesh->GetMaterials()[Slot].MaterialSlotName.ToString();
        if(!Name.Contains(TEXT("Hair")) && !Name.Contains(TEXT("Locks"))) continue;
        for(int K=0;K<Follower->GetNumMaterials();++K) Follower->SetMaterial(K,Body->GetMaterial(Slot));
        Body->ShowMaterialSection(Slot,Slot,false,0);
    }
    Hair[I]=Follower;
#if WITH_EDITOR
    if (M.Data[I].Id=="val_kovacs") ValCrisp::Setup(Cam->GetCameraComponent(),Body,Follower);
#endif
    HeadBind[I]=FTransform::Identity;
    for(int B=Ref.FindBoneIndex("head");B!=INDEX_NONE;B=Ref.GetParentIndex(B))
        HeadBind[I]=HeadBind[I]*Ref.GetRefBonePose()[B];
    SpringAngle[I].SetNumZeroed(Rig->GetRefSkeleton().GetNum());
    SpringVelocity[I].SetNumZeroed(Rig->GetRefSkeleton().GetNum());
}

FCommands ACourtHUD::PollDirect()
{
    FCommands C=FCourtBindings::Get(M.TeamSize).Poll(PlayerOwner,false,Pad);
    PadRaw=PadProbe::Sample(PlayerOwner,Pad,!Pad,M.TeamSize);
    if (!Auto && !M.Paused) Inputs.Sample(PadRaw,ActiveGlyphs(),INDEX_NONE,M.Selected,Age);
    return C;
}

void ACourtHUD::TickMatch(float Dt, FCommands Input)
{
    const EPlay Before = M.Phase;
    int Handler = M.Owner, Total = M.Score[0] + M.Score[1];
    float Live = M.Live, Clock = M.Clock, Notice = M.Notice, Pop = M.Pop, Elapsed = M.Elapsed;
    const float BouncePhase=M.DribbleBeat.Phase;
    const int WasOT = M.OT;
    bool Wide = M.Wide(Handler);
    V2 Velocity[FMatch::MaxPlayers];
    bool Sprint[FMatch::MaxPlayers], Hot[FMatch::MaxPlayers];
    for (int i = 0; i<M.PlayerCount(); i++)
    {
        Velocity[i] = M.A[i].Velocity;
        Sprint[i] = M.A[i].Sprinting;
        Hot[i] = M.A[i].Hot;
    }
    bool Seals[FMatch::MaxPlayers];
    for (int I = 0; I<M.PlayerCount(); ++I)
        Seals[I] = M.A[I].Sealed;
    bool MonsterShot=Before==EPlay::Dunk && (M.Ultimate || M.A[Handler].Hot ||
       (!M.Sky && M.A[Handler].Finish==EFinish::Power && M.Distance>=MonsterPowerM));
    Highlights.Read(M);
    const bool DoubleGrip = Playing[Handler]=="Power_Crowd_Hammer" || Playing[Handler]=="Power_Drop_Step";
#if WITH_EDITOR
    int UsedBefore[FMatch::MaxPlayers];
    if (SkillAtlas)
        for (int I:M.Players()) UsedBefore[I]=M.A[I].Used;
#endif
    TickLegendarySplash(Dt);
    CompactHUD.Call.BeforeStep(M,Input);
    const FCompactHUD::FTauntRead TauntBefore(M);
    const FActionBanner PreviousAction=M.Action;
    const int PreviousPossession=M.Id;
    const int Observed=Auto ? INDEX_NONE : Inputs.Actor;
    Inputs.BeforeStep(M,Observed,M.LocalTeams && M.IsPlayer(Observed) ? M.Script[Observed] : Input,Age);
    const bool Orbital=M.TeamSize==3 && Before==EPlay::Shot && M.Ultimate &&
        M.IsPlayer(M.Caller) && M.Data[M.Caller].UltimatePrimary=="ApexThree";
    const V2 ShotGoal=M.Goal;
    M.Step(Dt,Input);
    if (Orbital && M.Score[0]+M.Score[1]>Total)
    {
        OrbitalSwish=0;
        SwishPoint=FVector(ShotGoal,M.T.RimHeight);
    }
    else if (OrbitalSwish>=0 && !M.Paused)
    {
        OrbitalSwish+=Dt;
        if (OrbitalSwish>.36f || M.Phase!=EPlay::Inbound) OrbitalSwish=-1;
    }
    Inputs.AfterStep(M,Seats.Enabled ? Seats.SelectedFor(Inputs.Device) : M.Selected,Age);
    if (Before!=EPlay::Final && M.Phase==EPlay::Final) FinalAt=Age;
    UpdateActionBanners(PreviousAction,PreviousPossession);
    CompactHUD.Call.Finish(TauntBefore,M,Age);
#if WITH_EDITOR
    if (SkillAtlas && M.Harness)
    {
        for (int I:M.Players())
            if ((M.Pop>Pop && I==M.Star && !M.SuperPop) || (M.A[I].Used>=0 && M.A[I].Used!=UsedBefore[I]))
                SkillBanners.Activate(I,false,M.Live,M.TeamSize);
    }
#endif
    const bool BlockNow=Before!=EPlay::Loose && M.Swat.Active(M);
    Highlights.Step(M,Input,Dt,Before,Handler,M.Score[0]+M.Score[1]>Total,BlockNow || M.Notice>Notice,DoubleGrip);
    if (Before != EPlay::Dunk && M.Phase == EPlay::Dunk)
        ActivePower = M.Ultimate || M.DunkTrack() ? -1 : M.DunkIndex;
    for (int I=0; I<M.PlayerCount(); ++I)
    {
        if (!M.Paused)
        {
            LegChips[I].Update(M.HeavyLegs(I),Dt);
            Fumbles[I].Update(M.A[I].LastFumble.Serial,Dt);
        }
        bool Spent = M.A[I].Used == M.Id;
        if (WasSpent[I] != Spent) SkillChanged[I]=Age;
        WasSpent[I]=Spent;
        // Commit spends immediately, but keep the full ring through the tell.
        if (M.Phase==EPlay::Tell && M.Caller==I) continue;
        if (!M.CanAfford(I,true))
        {
            if (ReadySince[I]>=0 && (Before!=EPlay::Tell || M.Ultimate)) Fired[I]=Age;
            ReadySince[I]=-1;
        }
        else if (ReadySince[I]<0)
            ReadySince[I]=Age;
    }
    if (M.TeamSize==3 && (M.Ultimate || M.Phase==EPlay::Tell || M.StopLeft>0))
    {
        PossessionFlash=0;
        BallTrail.Reset();
    }
    else if (M.Owner != Handler && M.Phase == EPlay::Carry)
    {
        PossessionFlash = .34f;
        BallTrail.Reset();
        BallTrail.Add(VisualBall);
        if (M.TeamOf(Handler) != M.Team)
            Impact[M.Owner] = .22f;
    }
    for (int I = 0; I<M.PlayerCount(); ++I)
        if (!Seals[I] && M.A[I].Sealed)
        {
            Impact[I] = .22f;
            Mix.Cue(this,"SFX_BoxOut_Seal",I);
        }
    Mix.Update(this, M, Dt);
    if (M.Paused)
        return;
    auto Cue = [&](FName Name, int I = -1, float Shift = 0) {
        Mix.Cue(this, Name, I < 0 ? Handler : I, Shift);
    };
    if (!Live && Before == EPlay::Inbound && !Elapsed)
        Cue("SFX_Game_TipoffHorn");
    if (WasOT && M.Phase == EPlay::Final && Before != M.Phase)
        Cue("SFX_Game_Buzzer");
    if (M.OT != WasOT)
        Cue("SFX_Game_SuddenDeath");
    if (FMath::CeilToInt(M.Clock) < FMath::CeilToInt(Clock) && M.Clock <= 4 && M.Clock > 0)
        Cue("SFX_Game_ShotClockTick", Handler, 4 - FMath::CeilToInt(M.Clock));
    if (M.Score[0] + M.Score[1] > Total)
    {
        GoalSide=M.TeamOf(Handler);
        GoalAge=0;
        DunkHit=Before==EPlay::Dunk;
        const bool Poster = M.PosterAge>0 && M.PosterDunker==Handler && Before==EPlay::Dunk;
        Monster=MonsterShot || (Poster && M.PosterMonster);
        if(Monster)
        {
            Mix.BreakActor=Handler;
            Cue("SFX_Rim_Clang",Handler,-5);
        }
        Cue(M.Points == 3 ? "SFX_Game_Score3" : "SFX_Game_Score2");
        const bool Power = Poster || Monster || (DunkHit && M.DunkTrack()) || Playing[Handler].ToString().StartsWith(TEXT("Power_"));
        if (DunkHit)
        {
            Rock.Slam(Handler,Power,Poster);
            if (Handler==M.DunkActor && M.DunkTrack() && M.A[Handler].Landing)
                Rock.Release=FMath::Max(Rock.LoadS,float(M.DunkTrack()->Hang-M.DunkTrack()->Contact));
        }
        if (!Poster || M.DunkTrack()) Cue(Before != EPlay::Dunk ? "SFX_Shot_Swish" : Power ? "SFX_Dunk_PowerSlam" : "SFX_Dunk_Slam");
        if (M.Time<=0) Cue("CrowdFinish");
        else if (Before==EPlay::Dunk && (!Poster || M.DunkTrack() || M.BrokenEnd>=0))
            Cue("AMB_Crowd_Swell");
        else if (M.Points==3)
            Cue("AMB_Crowd_Clap");
    }
    if (M.Phase != Before)
    {
        if (M.Phase == EPlay::Tell)
        {
            Cue("SFX_Ult_OffenseTelegraph");
            Cue("CrowdRise");
        }
        if (M.Phase == EPlay::Pass)
            Cue(M.LobFlight ? "SFX_Pass_Lob" : "SFX_Pass_Chest");
        if (M.Phase == EPlay::Carry)
            Cue("SFX_Ball_Catch", M.Owner);
        if (M.Phase == EPlay::Shot && !M.Ultimate)
        {
            Cue("SFX_Shot_JumperRelease", Handler, M.Perfect ? 1 : 0);
        }
        if (M.Phase == EPlay::Loose && M.RimHit)
        {
            Cue("SFX_Rim_Clang");
            Cue("AMB_Crowd_Groan");
        }
    }
    if (M.Bank && M.Phase == EPlay::Shot && Elapsed < M.Duration * .75f && M.Elapsed >= M.Duration * .75f)
        Cue("SFX_Rim_BankThud");
    if (M.Pop > Pop)
    {
        Cue(!M.SuperPop  ? "SFX_Skill_Activate"
            : M.Ultimate ? "SFX_Ult_ReleaseImpact"
                         : "SFX_Ult_DefenseWall",
            M.Star);
        if (M.SuperPop)
        {
            Cue("AMB_Crowd_Swell");
        }
    }
    if (M.Scoop && Before==EPlay::Shot && Elapsed<M.Duration*.75f && M.Elapsed>=M.Duration*.75f)
        Cue("SFX_Layup_Kiss");
    if (M.Notice > Notice)
    {
        if (M.Message=="SHOT CLOCK") Cue("SFX_Game_Whistle");
        if (M.Message=="WIDE CROSS") Cue("SFX_Crossover_Repeat_Risky",M.Actor);
        if (M.Message=="SPIN" || M.Message=="HESITATION" || M.Message=="CROSSOVER" || M.Message=="STEP BACK" || M.Message=="WIDE CROSS")
            Cue("SFX_Crossover_Dribble",M.Actor);
        if (M.Message=="ANKLE BREAK") Cue("SFX_AnkleBreak",M.Actor);
        if (M.Message=="PUMP FAKE") Cue("SFX_PumpFake",M.Actor);
        if (M.Message=="INTERCEPT") Cue("SFX_Def_Interception",M.Actor);
        if (M.Message=="STEAL" && Before==EPlay::Tell) Cue("SFX_Steal_Poke_Tell",M.Actor);
        if (M.Message == "BLOCK!")
        {
            const FName Stop=Highlights.Beats[M.Actor].Clip;
            Cue(Stop=="Def_Glass_Pin" ? "SFX_Def_GlassPin" :
                Stop=="Def_Crowd_Spike" ? "SFX_Def_SpikeSwat" : "SFX_Def_BlockSwat", M.Actor);
            Cue("CrowdOoh");
        }
        if (M.Message.Contains("STEAL") || M.Message == "SWIPE")
            Cue(Highlights.Beats[M.Actor].Clip=="Def_Spin_Strip"?"SFX_Def_StripSteal":"SFX_Def_StealPoke",M.Actor);
        if (M.Message=="REBOUND" && Highlights.Beats[M.Actor].Clip=="Def_High_Board")
            Cue("SFX_Reb_HighPointGrab",M.Actor);
        if (M.Message == "REACH MISSED")
        {
            Cue("SFX_Def_StealWhiff", M.Actor);
            Cue("AMB_Crowd_Groan");
        }
        if (M.Message == "BODY BLOCK")
        {
            Cue("SFX_Body_BlockCollision", M.Actor);
            Cue("SFX_Body_ChargeStumble");
        }
    }
    if (!Wide && M.Wide(Handler))
        Cue("SFX_Ball_Catch", Handler, 2);
    if (Before == EPlay::Carry && M.Phase == Before && !M.A[M.Owner].Hold && !M.A[M.Owner].Lay &&
        (M.Dribbling || M.HandleBeat.Valid() || M.HandleBeat.Linked) && M.Owner==Handler && M.DribbleBeat.Phase<BouncePhase)
        Cue("SFX_Ball_Bounce");
    for (int i = 0; i<M.PlayerCount(); i++)
    {
        auto &P = M.A[i];
        if (P.Sprinting && !Sprint[i])
            Cue("SFX_Move_TurboStart", i);
        if (Hot[i] != P.Hot)
            Cue(P.Hot ? "SFX_ThirdRail_Ignite" : "SFX_ThirdRail_Extinguish", i);
        if (Velocity[i].Size() > 3 && (Velocity[i] | P.Velocity) < 1)
            Cue("SFX_Shoe_Squeak", i);
    }
}

void ACourtHUD::SyncKinetic()
{
    const bool HomePanel=Front==EFront::Home && !HomeControls;
    const bool PausePanel=Front==EFront::Game && M.Paused && !Seats.Controls &&
        (Seats.Enabled || (IsExhibition() && !M.Harness && !M.Basics));
    const bool SettingsPanel=Front==EFront::Display;
    if (!HomePanel && !PausePanel && !SettingsPanel)
    {
        if (Kinetic) { Kinetic->RemoveFromParent(); Kinetic=nullptr; }
        return;
    }
    if (!Kinetic)
    {
        Kinetic=CreateWidget<UKineticMenu>(PlayerOwner,UKineticMenu::StaticClass());
        Kinetic->SetVisibility(ESlateVisibility::HitTestInvisible);
        Kinetic->AddToViewport();
    }
    using EPanel=UKineticMenu::EPanel;
    Kinetic->Panel=HomePanel ? (QuitPrompt ? EPanel::Quit : EPanel::Home) :
        (PauseMore ? EPanel::More : EPanel::Pause);
    Kinetic->Focus=HomePanel ? (QuitPrompt ? QuitChoice : HomeChoice) : Seats.Row;
    if (SettingsPanel)
    {
        Kinetic->Panel=EPanel::Settings;
        // Keep a following row visible until the final group (including Apply).
        Kinetic->SettingsFirst=FMath::Clamp(DisplayRow-2,0,UKineticMenu::SettingCount-4);
        Kinetic->Focus=DisplayRow-Kinetic->SettingsFirst;
        const FIntPoint Size=DisplaySizes[ResolutionIndex];
        auto& Rows=Kinetic->SettingsRows;
        Rows[0]=Windowed ? TEXT("WINDOWED") : TEXT("FULLSCREEN");
        Rows[1]=FString::Printf(TEXT("%d x %d"),Size.X,Size.Y);
        Rows[2]=PendingCamera==ECourtCameraMode::BehindPlay ? TEXT("CAMERA: BEHIND") : TEXT("CAMERA: BROADCAST");
        Rows[3]=PendingFlat ? TEXT("ART STYLE: FLAT") : TEXT("ART STYLE: STANDARD");
        Rows[4]=PendingShotDebug ? TEXT("SHOT DEBUG: ON") : TEXT("SHOT DEBUG: OFF");
        Rows[5]=PendingHighlight ? TEXT("HIGHLIGHT CAMERA: ON") : TEXT("HIGHLIGHT CAMERA: OFF");
        Rows[6]=PendingReducedMotion ? TEXT("REDUCED MOTION: ON") : TEXT("REDUCED MOTION: OFF");
        Rows[7]=FGameDifficulty::Label(PendingEasy);
        Rows[8]=TEXT("APPLY");
    }
    Kinetic->Family=ActiveGlyphs().Family;
    Kinetic->Watch=Watching();
    Kinetic->Exhibition=!HomePanel && !Seats.Enabled;
    Kinetic->ContinueWatch=Seats.Continue;
    Kinetic->Behind=CourtView.Mode==ECourtCameraMode::BehindPlay;
    Kinetic->InvalidateLayoutAndVolatility();
}

void ACourtHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    ON_SCOPE_EXIT { SyncKinetic(); };
    if (!Cam)
        return;
#if WITH_EDITOR
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("DunkFrames")))
    {
#include "DunkFrames.inl"
        return;
    }
    if (M.Harness && ReplaySprings()) return;
    if (M.Harness && QAShots::Advance(this, Regulation.Frame, Regulation.Finished)) return;
#endif
    if (!CourtTime.Ready()) return;
    if (!M.Harness && !Menu && M.Phase!=EPlay::Final) Dt=FCourtTiming::LiveDelta(Dt);
    Age += Dt;
    ON_SCOPE_EXIT
    {
        if (FApp::CanEverRender() && Cam)
        {
            // Apply after the pose pass refreshes KeyColor. Use an absolute value to avoid compounding tint.
            if (!FlatStroke && !AwayCloth.IsEmpty())
            {
                const FLinearColor AwayDye(RingTheme.TeamPalette(1));
                const auto Light=Key.IsValid() ? Key->GetLightColor() : FLinearColor::White;
                for (const auto& Cloth:AwayCloth)
                    Cloth->SetVectorParameterValue(TEXT("KeyColor"),Light*AwayDye*1.4f);
            }
            auto Driven=[&](int I){ return Seats.Enabled ? CourtDriver(I)>=0 : !Auto && M.Selected==I; };
            const bool Show=!Menu && M.Phase!=EPlay::Final && M.IsPlayer(M.Owner);
            const auto Read=Show ? FTrioCues::ReadPlay(M,M.LocalTeams ? M.Script[M.Owner] : Intent,Driven(M.Owner))
                                 : FTrioCues{};
            PassReticle.Update(GetWorld(),RingTheme,M,Read.Preview(),Age,Cam->GetActorRotation().Yaw);
            for (int I:M.Players())
            {
                auto DialTheme=RingTheme;
                if (Players.IsValidIndex(I) && Players[I])
                    DialTheme.DiameterCm*=Players[I]->GetComponentScale().X;
                const bool Local=Driven(I);
                const V2 Aim=Local ? ((M.LocalTeams || M.Basics) ? M.Script[I].Move : Intent.Move) : V2::ZeroVector;
                // Sample once after gameplay, so the court and portrait agree on the same frame.
                auto& Card=CompactHUD.Cards[I];
                Card=Show ? FCardState(M,I,Aim) : FCardState{};
                AthleteRings[I].Update(GetWorld(),DialTheme,M,I,Card,Local,Show,Age,Cam->GetActorRotation().Yaw);
            }
        }
    };
    // Match.Live stops at zero. Complete queued horn banners on the HUD clock.
    if (M.Phase==EPlay::Final && ActionBanners.HasBuzzer()) AdvanceActionBanners();
    if (Menu || M.Phase==EPlay::Final) Mix.Music.Update(this,M,Dt,Menu);
#if WITH_EDITOR
    if (FrontJourney) TickFrontJourney(Dt);
#endif
    if ((Menu || Seats.Enabled) && !BrandStills)
        Seats.Poll(PlayerOwner,Front==EFront::Controllers && FrontTime>.16f);
    // Keep the court and made basket visible while music plays through the horn.
    // Poll and consume input so a last shot cannot also choose rematch.
    if (!Menu && HoldingScore() && !M.Harness && !M.Basics)
    {
        Pose(Dt);
        return;
    }
    if (!Menu && PlayerOwner->WasInputKeyJustPressed(EKeys::F8)) Inputs.Toggle();
    if (TickFront(Dt) || TickLocal(Dt)) return;
    if (Profile && M.Live > 0)
    {
        FrameProfile.Sample();
        if (M.Phase==EPlay::Final)
        {
            FrameProfile.Report(GetWorld()->GetGameViewport()->Viewport->GetSizeXY());
            Profile=false;
        }
        const auto *Unit = GetWorld()->GetGameViewport()->GetStatUnitData();
        if (Unit && Unit->RawFrameTime > 0)
        {
            ++UnitFrames;
            UnitMS += Unit->RawFrameTime;
            GameMS += Unit->RawGameThreadTime;
            RenderMS += Unit->RawRenderThreadTime;
            GpuMS += Unit->RawGPUFrameTime[0];
        }
        if (M.Phase == EPlay::Final && UnitFrames)
        {
            UE_LOG(LogTemp, Display, TEXT("R4 stat unit frames=%d fps=%.2f frame=%.2f game=%.2f draw=%.2f gpu=%.2f"),
                   UnitFrames, 1000 * UnitFrames / UnitMS, UnitMS / UnitFrames, GameMS / UnitFrames,
                   RenderMS / UnitFrames, GpuMS / UnitFrames);
            Profile = false;
        }
    }
    if (Showcase)
    {
        ReviewFrame();
        Pose(Dt);
        return;
    }
    if(M.Harness)
    {
        static const bool ClockProof=FParse::Param(FCommandLine::Get(),TEXT("clockproof"));
#if WITH_EDITOR
        static const bool CountdownProof=FParse::Param(FCommandLine::Get(),TEXT("CountdownProof")) &&
            FParse::Param(FCommandLine::Get(),TEXT("DeterministicAudio"));
        ON_SCOPE_EXIT { if (CountdownProof) RecordCountdown(); };
        if (CountdownProof && HoldingScore()) Pose(Dt);
#endif
        if(!Regulation.Finished)
        {
            const float Frame=1/M.T.Verification.SimulationHz;
            if (ClockProof) CourtTime.Pace(Frame,Regulation.Frame);
#if WITH_EDITOR
            const bool BlockProof=FParse::Param(FCommandLine::Get(),TEXT("PressureBlockProof")) &&
                M.Data[0].UltimateBlock.Late;
            if (M.TeamSize==3 && (BlockProof || (FParse::Param(FCommandLine::Get(),TEXT("StealPulseProof")) &&
                StealPulse::Enabled(M.TeamSize,M.Data[0].UltimatePrimary))))
            {
                // Editor capture starts at the turnover, bypassing AI and meter timing.
                if (Regulation.Frame==0)
                {
                    M.LocalTeams=true;
                    M.Gain(3);
                    const V2 Set[6]={{1.8,.6},{4,-3},{-2,3},{0,0},{2,-4},{4,3}};
                    for (int I:M.Players())
                    {
                        M.Cpu[I]=false;
                        M.A[I].P=Set[I];
                        M.A[I].Face=(Set[I<3?3:0]-Set[I]).GetSafeNormal();
                    }
                }
                if (Regulation.Frame==48)
                {
                    M.RelayReceiver=1;
                    M.Ball=V2(VisualBall.X,VisualBall.Y);
                    M.Z=VisualBall.Z;
                    if (BlockProof)
                    {
                        FBlockContact Contact;
                        Contact.Player=0;
                        Contact.Counter=true;
                        Contact.Point=FVector((M.A[0].P+M.A[3].P)*.5,2.28);
                        Contact.Resolve(M);
                    }
                    else M.ResolveStop(0);
                }
            }
            if (!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("CourtFeedbackProof")))
            {
                Auto=false;
                CourtFeedback::StageProof(M,Regulation.Frame);
            }
            if (M.PlayerCount()==6 && FParse::Param(FCommandLine::Get(),TEXT("PostProof")) &&
                Seed>=2121 && Seed<=2127 && Regulation.Frame>=60 && Regulation.Frame<=210)
            {
                Auto=false;
                PostProof::Drive(M,Seed,Regulation.Frame);
            }
            const bool RimProof=!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("RimMeterProof"));
            if (RimProof && Regulation.Frame>=60 && Regulation.Frame<=220)
            {
                const int N=Regulation.Frame-60;
                auto& Runner=M.A[0];
                if (!N)
                {
                    Auto=false;
                    M.Gain(0);
                    M.Selected=0;
                    M.LocalTeams=true;
                    for (int J:M.Players())
                    {
                        M.Cpu[J]=false;
                        M.Script[J]={};
                        M.A[J].P=V2(-6+J,J%2 ? 5 : -5);
                        M.A[J].Velocity={};
                    }
                    Runner.P=M.Rim(0)-V2(3.55,0);
                    Runner.Face=V2(1,0);
                    M.A[M.First(1)].P=M.Rim(0)+V2(0,-.92);
                }
                auto& DriveInput=M.Script[0];
                DriveInput={};
                if (M.Owner==0 && M.Phase==EPlay::Carry)
                {
                    DriveInput.Move=V2(.72,0);
                    DriveInput.Shoot=N==25;
                    if (Runner.Lay && Runner.LayButton<0)
                        DriveInput.Release=Runner.LayElapsed>=M.LayTiming.Peak*Runner.LaySpan;
                }
                if (N==160)
                {
                    M.LocalTeams=false;
                    Auto=true;
                }
            }
            // Editor QA only. Exercise the equipped handle input, the two
            // context takes and the paid dunk gathers on their actual rigs.
            if (FParse::Param(FCommandLine::Get(),TEXT("SignatureProof")) && Regulation.Frame>=60)
            {
                const int N=Regulation.Frame-60;
                auto& H=M.A[0];
                if (!N)
                {
                    Auto=false;
                    M.Gain(0);
                    M.Selected=0;
                    M.LocalTeams=true;
                    for (int J:M.Players())
                    {
                        M.Cpu[J]=false;
                        M.Script[J]={};
                        M.A[J].P=V2(M.TeamOf(J)?-9:-6,J%M.TeamSize==1?5:-5);
                        M.A[J].Velocity={};
                    }
                    H.P=M.Rim(0)-V2(M.Data[0].Id=="dani_reyes" ? 7. : 4.,0.);
                    if (M.Data[0].Id=="ishani_menon") M.A[1].P=H.P+V2(0,4);
                    if (M.Data[0].Id=="amara_okafor" || FParse::Param(FCommandLine::Get(),TEXT("SignatureLong")))
                        H.P=M.Rim(0)-V2(1.,0.);
                    H.Face=V2(1,0);
                    H.Left=false;
                    H.Fuel=M.T.MaxTurbo;
                }
                M.Script[0]={};
                const bool DoubleProof=FParse::Param(FCommandLine::Get(),TEXT("DoubleCrossProof"));
                // Older inbox watchers can request this reel as SignatureProof + DribbleClose.
                const bool CarryProof=FParse::Param(FCommandLine::Get(),TEXT("CarryStudyProof")) ||
                    FParse::Param(FCommandLine::Get(),TEXT("DribbleClose"));
                if (CarryProof)
                {
                    // Editor take selector. Exercise the timing and handoff
                    // for each study independently of equipped kit and cost.
                    constexpr int Interval=108;
                    const int Index=N/Interval;
                    if (Index<int32(UE_ARRAY_COUNT(CarryStudy::Ids)) && N%Interval==20)
                    {
                        using E=SigMoves::ETake;
                        const int Study=CarryStudy::Ids[Index];
                        H.Cancel();
                        M.Gain(0);
                        H.P=M.Rim(0)-V2(5.,0.);
                        H.Face=V2(1,0);
                        H.Velocity={};
                        H.Left=H.ForwardRig;
                        H.LastCross=-100;
                        H.Fuel=M.T.MaxTurbo;
                        M.Dribbling=true;
                        M.DribbleBeat={.5f,H.Left,H.Left};
                        auto& Marker=M.A[M.NearestOpponent(0)];
                        Marker.P=H.P+V2(3,3);
                        if (Study==10)
                        {
                            Marker.P=H.P+V2(1.5,H.Left ? -.8 : .8);
                        }
                        else
                        {
                            const E Base=(Study==2 || Study==4) ? E::DropHesitation :
                                (Study==1 || Study==8) ? E::Behind : Study==7 ? E::Back :
                                Study==5 ? E::PushCross : (Study==6 || Study==9) ? E::InAndOut : E::Quick;
                            if (Base==E::InAndOut) H.SigMove=SigMoves::EMove::Handle;
                            M.StartCross(0,V2(.6,.8),false,false,0,false,Base);
                            M.HandleBeat.Study=Study;
                        }
                    }
                    if (N>=Interval*int32(UE_ARRAY_COUNT(CarryStudy::Ids))) M.Script[0].Move=V2(0,-.45);
                }
                else if (DoubleProof)
                {
                    const bool Left=FParse::Param(FCommandLine::Get(),TEXT("SignatureLeft"));
                    if (N==30)
                    {
                        H.Left=M.DribbleBeat.From=M.DribbleBeat.To=Left;
                        M.Script[0].Flick=V2(0,Left ? -1 : 1);
                    }
                    if (N==39) M.Script[0].Flick=V2(0,Left ? 1 : -1);
                }
                else if (FParse::Param(FCommandLine::Get(),TEXT("SignaturePost")))
                {
                    if (!N) { H.P=M.Rim(0)-V2(3.,0.); H.Face=V2(-1,0); }
                    M.Script[0].Post=N>=30;
                    M.Script[0].Jump=M.Script[0].SigHeld=N==30;
                }
                else if (N==30)
                {
                    if (M.Data[0].Id=="dani_reyes")
                        M.Script[0].SigHeld=M.Script[0].Shoot=true;
                    else if (M.Data[0].Id=="ishani_menon")
                    {
                        M.Script[0].SigHeld=M.Script[0].Pass=true;
                        M.Script[0].PassTarget=1;
                    }
                    else if (M.Data[0].Id=="amara_okafor")
                    {
                        M.Z=M.T.RimHeight;
                        M.Loose(1,true);
                        M.Origin=M.Goal=M.Ball=H.P;
                        M.Reserved=-1;
                        H.PoseTime=0;
                        H.Rank=10;
                        M.Script[0].SigHeld=M.Script[0].Jump=true;
                    }
                    else if (FParse::Param(FCommandLine::Get(),TEXT("SignatureFinish")))
                    {
                        H.Finish=EFinish::Power;
                        H.PressD=V2::Distance(H.P,M.Rim(0));
                        H.SigMove=SigMoves::EMove::Dunk;
                        H.SigId=M.SigSlots(0).XId;
                        H.Velocity=V2(M.T.DriveSpeed,0);
                        M.LaunchGather(0);
                    }
                    else
                    {
                        if (FParse::Param(FCommandLine::Get(),TEXT("SignatureLeft")))
                        {
                            H.Left=true;
                            M.DribbleBeat.From=M.DribbleBeat.To=true;
                        }
                        M.Script[0].Pick=true;
                        M.Script[0].SigHeld=true;
                    }
                }
                if (N==65 && M.Data[0].Id=="dani_reyes") M.Script[0].Release=true;
                if (!DoubleProof && !CarryProof && (N==150 || N==270 || N==390))
                    M.StartCross(0,V2(0,1),false,false,0,false,N==150 ? SigMoves::ETake::PushCross :
                        N==270 ? SigMoves::ETake::DropHesitation : SigMoves::ETake::Quick);
                if (!CarryProof && N>=500) M.Script[0].Move=V2(0,-.45);
            }
            // Seed units digit selects approach geometry. Let the regular X
            // decision and movement code select and play the entire finish.
            if (FParse::Param(FCommandLine::Get(),TEXT("GatherProof")) &&
                Regulation.Frame>=60 && Regulation.Frame<=260)
            {
                const int Case=Seed%10;
                // 1500â€“1506 jog, 1510â€“1516 full, 1520â€“1526 RT.
                // The last digit sweeps from the left baseline to the right.
                const bool MidProof=M.PlayerCount()==6 && Seed>=2070 && Seed<=2074;
                const bool Square=M.PlayerCount()==6 && (Seed==2010 || Seed==2011);
                const bool Fan=Seed>=1500 && Seed<=1556 && Case<7;
                const bool Stopped=Fan && Seed>=1550;
                const bool FloaterRun=Fan && Seed>=1540 && Seed<1550;
                const double Degrees[]={80,53,27,0,-27,-53,-80};
                const double Radians=Fan ? FMath::DegreesToRadians(Degrees[Case]) : 0.;
                const V2 Dir=MidProof ? V2(1,0) : Fan ? V2(FMath::Cos(Radians),FMath::Sin(Radians)) :
                    Case==3 ? V2(.18,.984).GetSafeNormal() : V2(1,0);
                const bool OpenScoopProof=Seed==1553 && M.PlayerCount()==6 &&
                    FParse::Param(FCommandLine::Get(),TEXT("D06Proof"));
                const double Press=OpenScoopProof ? 2. : MidProof ? (Case==4 ? 6.4 : 5.35) : Stopped ? 1.16 : FloaterRun ? 2.7 : Fan ? 2.12 : Case==4 ? 3.05 : Case==5 ? 2.85 : 2.05;
                if (Regulation.Frame==60)
                {
                    Auto=false;
                    M.Gain(0);
                    M.LocalTeams=true;
                    M.Selected=0;
                    for (int J:M.Players())
                    {
                        M.Cpu[J]=false;
                        M.Script[J]={};
                        M.A[J].Velocity={};
                        M.A[J].P=V2(-6+J*2,5);
                    }
                    const V2 Target=M.Rim(0)-(Square ? V2(5.4,0) : Dir*Press);
                    M.A[0].P=Stopped ? Target : Target-(Square ? V2(0,Seed==2010?2.:-2.) : Dir*3.);
                    M.A[0].Face=Dir;
                    M.A[0].Fuel=Fan ? M.T.DunkCost-.5f : M.T.MaxTurbo;
                    if (M.PlayerCount()==6 && Seed==HangProof::Seed && FParse::Param(FCommandLine::Get(),TEXT("HangProof")))
                        HangProof::PlaceMark(M,Dir);
                    else if (MidProof)
                    {
                        M.Data[0].Finish=(Case==2 || Case==4) ? 90 : 75;
                        M.Data[0].Power=60;
                        if (Case==1 || Case==3)
                        {
                            auto& Help=M.A[M.First(1)];
                            Help.P=Target+Dir*(Case==1 ? 1.25 : 3.8)+V2(0,.35);
                            Help.Face=-Dir;
                        }
                    }
                    else if (Fan && !OpenScoopProof)
                        M.A[M.First(1)].P=Target+Dir*(Seed>=1530 && Seed<1540 ? .45 : -.35)+
                            V2(-Dir.Y,Dir.X)*(Case<3 ? 1.31 : -1.31);
                    else if (!OpenScoopProof && !Square && Case!=4)
                        M.A[M.First(1)].P=Target+Dir*(Case==2 ? .5 : -.35)+V2(-Dir.Y,Dir.X)*1.32;
                    UE_LOG(LogTemp,Display,TEXT("RIM_CASE %dv%d seed=%d slot=0 forward=%d"),
                        int32(M.TeamSize),int32(M.TeamSize),Seed,int32(M.A[0].ForwardRig));
                    UE_LOG(LogTemp,Display,TEXT("GATHERCASE %d"),Seed);
                }
                auto& Drive=M.Script[0];
                const auto& Runner=M.A[0];
                if (OpenScoopProof && Runner.LayFollowSpan>0)
                    UE_LOG(LogTemp,Display,TEXT("D06_LIFT frame=%d lift=%.5f age=%.5f land=%.5f"),
                        int32(Regulation.Frame),M.Height(0),Runner.LayFollowSpan-Runner.PoseTime,
                        FHooper::LayLandingS(Runner.LayFollowSpan));
                Drive={};
                if (M.Owner==0 && M.Phase==EPlay::Carry)
                {
                    Drive.Move=Dir*(Stopped ? 0. : Fan && Seed<1510 ? .60 : 1.);
                    Drive.Turbo=MidProof || (Fan ? Seed>=1520 && Seed<1530 : Case==4);
                    Drive.Shoot=(!Stopped || Regulation.Frame>=75) && !Runner.Hold && !Runner.Lay &&
                        V2::Distance(Runner.P,M.Rim(0))<=Press+.00001;
                    Drive.Release=MidProof ? Runner.LayButton<0 && Runner.Lay && Runner.LayElapsed>=M.LayTiming.Peak*Runner.LaySpan :
                        Runner.Hold>=.18f;
                    if (OpenScoopProof && Regulation.Frame==75 && Drive.Shoot)
                    {
                        double NearestMarkM=100.;
                        for (int DefenderIndex:M.Opponents(0))
                            NearestMarkM=FMath::Min(NearestMarkM,double(V2::Distance(Runner.P,M.A[DefenderIndex].P)));
                        UE_LOG(LogTemp,Display,TEXT("D06_CASE seed=%d slot=0 frame=75 distanceM=%.3f speed=%.3f nearestM=%.3f"),
                            Seed,V2::Distance(Runner.P,M.Rim(0)),Runner.Velocity.Size(),NearestMarkM);
                    }
                    if (Square)
                    {
                        // Lateral reversal into an ordinary midrange X press.
                        const double LateralSign=Seed==2010 ? 1. : -1.;
                        // Allow the motor to brake and regain lateral speed before X.
                        // Reversing at 82 left only 1.07 m/s at the press (C10 needs 1.5).
                        Drive.Move=V2(0,Regulation.Frame<78 ? LateralSign : -LateralSign);
                        if (Regulation.Frame==98)
                        {
                            const V2 Aim=(M.Rim(0)-Runner.P).GetSafeNormal();
                            UE_LOG(LogTemp,Display,TEXT("C10_ENTRY seed=%d lateral=%.3f hold=%.5f jumper=%d"),
                                Seed,FMath::Abs(Runner.RunIn^Aim),Runner.Hold,int32(Runner.Finish==EFinish::Jumper));
                        }
                        Drive.Shoot=Regulation.Frame==97;
                        Drive.Release=Runner.Hold>=.95f;
                        if (FParse::Param(FCommandLine::Get(),TEXT("MeterProof")))
                        {
                            // Same midrange shot and input for both reads. Move the
                            // defender after the gather so the picker stays unchanged.
                            M.Data[0].Range=70;
                            if (Runner.Hold>0)
                            {
                                auto& Mark=M.A[M.First(1)];
                                Mark.P=Runner.P+V2(Seed==2010 ? 2.8 : .8,0);
                                Mark.Face=V2(-1,0);
                                Mark.Velocity={};
                                const auto Bands=ShotOpenness::LiveWindows(M,0);
                                const bool Early=Seed==2011 && FParse::Param(FCommandLine::Get(),TEXT("MeterProofRed"));
                                const bool HoldProof=FParse::Param(FCommandLine::Get(),TEXT("MeterProofHold"));
                                // Finish late inside the existing f172 proof, after the widest good window.
                                Drive.Release=HoldProof ? Runner.Hold>=Bands.TargetS+.19f :
                                    Early ? Regulation.Frame>=142 : Runner.Hold>=Bands.TargetS;
                                if (Regulation.Frame==140)
                                    COURT_REPORT(TEXT("METER PROOF seed=%d R=%d green=%.1fms good=%.1fms"),
                                        Seed,int(M.Data[0].Range),1000*Bands.GreenS,1000*Bands.GoodS);
                            }
                        }
                    }
                }
                // Exercise the real blocked loose-ball state after the planted
                // portion. The unblocked partner seed 154 continues to landing.
                if (Seed==174 && M.Phase==EPlay::Dunk && M.Elapsed>.36f)
                    M.Loose(M.First(1),false);
                if (Regulation.Frame==260)
                {
                    for (int J:M.Players()) M.Cpu[J]=true;
                    M.LocalTeams=false;
                    Auto=true;
                }
            }
            // A single uncut input ramp. Stage the pair once, then leave
            // ground speed, acceleration and ball movement to the normal motor.
            if (FParse::Param(FCommandLine::Get(),TEXT("WalkProof")) &&
                Regulation.Frame>=60 && Regulation.Frame<=670)
            {
                const int N=Regulation.Frame-60;
                if (!N)
                {
                    Auto=false;
                    M.Gain(0);
                    M.LocalTeams=true;
                    M.Selected=0;
                    for (int I:M.Players())
                    {
                        M.Cpu[I]=false;
                        M.Script[I]={};
                        M.A[I].Velocity={};
                        M.A[I].Face=V2(1,0);
                        M.A[I].P=M.TeamOf(I) ? V2(8,5+I%2) : V2(-11+I*1.6,-I*2.);
                    }
                }
                const float Push=.26f*FMath::SmoothStep(23.f,48.f,float(N))+
                    .29f*FMath::SmoothStep(302.f,364.f,float(N))+
                    .45f*FMath::SmoothStep(428.f,482.f,float(N));
                for (int I=0;I<2;++I)
                {
                    auto& Control=M.Script[I];
                    Control.Turbo=N>=531;
                    const double Ratio=M.Speed(0,Control.Turbo)/M.Speed(I,Control.Turbo);
                    Control.Move=V2(Push*FMath::Min(1.,Ratio),0);
                }
                if (N%15==0)
                    UE_LOG(LogTemp,Display,TEXT("WALKPROOF n=%d stick=%.3f rt=%d owner=%d on=%.3f off=%.3f x=%.3f"),
                        N,Push,int(N>=531),M.Owner,M.A[0].Velocity.Size(),M.A[1].Velocity.Size(),M.A[0].P.X);
                if (N==610)
                {
                    for (int I:M.Players()) M.Cpu[I]=true;
                    M.LocalTeams=false;
                    Auto=true;
                }
            }
            // Close-camera motion review. Stage the opening only. The
            // normal input, motor, contact and dribble code run every tick.
            if (FParse::Param(FCommandLine::Get(),TEXT("DribblePractice")) &&
                Regulation.Frame>=60 && Regulation.Frame<=690)
            {
                const int N=Regulation.Frame-60;
                const int Defender=M.First(1);
                if (!N)
                {
                    Auto=false;
                    M.Gain(0);
                    M.LocalTeams=true;
                    M.Selected=0;
                    for (int I:M.Players())
                    {
                        M.Cpu[I]=false;
                        M.Script[I]={};
                        M.A[I].P=V2(M.TeamOf(I)?9:-9,I%M.TeamSize==1?5:-5);
                        M.A[I].Velocity={};
                    }
                    M.A[0].P=V2(-6,0);
                    M.A[0].Face=V2(1,0);
                    M.A[Defender].P=V2(-4.95,-.85);
                    M.A[Defender].Face=V2(-1,0);
                }
                M.Script[Defender].Move=N>=140 && N<214 ? V2(0,.49) : V2::ZeroVector;
                M.Script[0].Move=N<225 ? V2::ZeroVector : N<280 ? V2(0,-.45) :
                    N<372 ? V2(.64,0) : N<438 ? V2(0,.57) :
                    N<504 ? V2(1,0) : N<568 ? V2(0,-.38) : V2::ZeroVector;
                M.Script[0].Turbo=N>=438 && N<504;
                if (N==630)
                {
                    for (int I:M.Players()) M.Cpu[I]=true;
                    M.LocalTeams=false;
                    Auto=true;
                }
            }
            // Frame a real release and an opposing jump on one court. Both
            // views sample the same hit-stop tick without changing preferences.
            // Continue the receiver proof through a release and deflection in the requested camera.
            const bool AfterPreview=FParse::Param(FCommandLine::Get(),TEXT("ReticleProof"));
            const int ContactFrame=Regulation.Frame-(AfterPreview ? 118 : 0);
            if (!Capture.IsEmpty() && (AfterPreview || FParse::Param(FCommandLine::Get(),TEXT("BlockContactProof"))) &&
                ContactFrame>=42 && ContactFrame<=115)
            {
                const int N=ContactFrame;
                const int H=0, D=M.First(1);
                if (N==42)
                {
                    Auto=false;
                    M.Gain(H);
                    if (FParse::Param(FCommandLine::Get(),TEXT("ControlContactProof")))
                    {
                        M.Human=M.TeamOf(D);
                        M.Selected=D;
                    }
                    M.LocalTeams=true;
                    if (AfterPreview) M.Human=M.Selected=0;
                    else CourtView.Mode=ECourtCameraMode::BehindPlay;
                    for (int I:M.Players())
                    {
                        M.Cpu[I]=false;
                        M.Script[I]={};
                        auto& Player=M.A[I];
                        Player.P=M.Rim(0)-V2(M.TeamOf(I)?3.2:5.7,I%M.TeamSize==1?3.9:-4.3);
                        Player.Face=V2(M.TeamOf(I)?-1:1,0);
                        Player.Velocity={};
                    }
                    M.A[H].P=M.Rim(0)-V2(4.7,.6);
                    M.A[D].P=M.A[H].P+V2(.86,.49);
                    TrackCamera(0);
                }
                if (N==75) M.BeginJump(D,{},Frame,false);
                if (N==88)
                {
                    M.A[H].Hold=M.ShotTarget(H);
                    M.A[H].Finish=EFinish::Jumper;
                    M.A[H].PressD=4.7f;
                    M.Shoot();
                }
                if (N==115)
                {
                    if (AfterPreview || FParse::Param(FCommandLine::Get(),TEXT("ControlContactProof"))) M.Human=M.Selected=-1;
                    for (int I:M.Players()) M.Cpu[I]=true;
                    M.LocalTeams=false;
                    Auto=true;
                }
            }
            // Send device events to the engine one frame ahead of the ordinary poll.
            // Only possession and initial POWER are staged. Step must reject the real RB press.
            if (!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("InputProof")) && Regulation.Frame<220)
            {
                const int N=Regulation.Frame;
                if (!N)
                {
                    Auto=false;
                    M.Gain(0);
                    M.Selected=0;
                    M.LocalTeams=true;
                    M.Economy.Enabled=true;
                    M.Economy.Power[0]=0;
                    for (int I:M.Players())
                    {
                        M.Cpu[I]=false;
                        const int Lane=I-M.First(M.TeamOf(I));
                        M.A[I].P=M.Rim(0)-V2(M.TeamOf(I) ? 3.5 : Lane ? 6. : 11.,Lane==0 ? 0. : Lane==1 ? 4. : -4.);
                    }
                }
                const auto DeviceId=FInputDeviceId::CreateFromInternalId(0);
                PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,DeviceId,EKeys::Gamepad_LeftY,
                    N<115 ? .65f : 0.f,Frame,1,FPlatformTime::Cycles64()));
                PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,DeviceId,EKeys::Gamepad_LeftTriggerAxis,
                    N>=25 && N<48 ? 1.f : 0.f,Frame,1,FPlatformTime::Cycles64()));
                if (N==25 || N==48)
                    PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,DeviceId,EKeys::Gamepad_LeftTrigger,
                        N==25 ? IE_Pressed : IE_Released,FPlatformTime::Cycles64()));
                if (N==30 || N==44)
                    PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,DeviceId,EKeys::Gamepad_FaceButton_Right,
                        N==30 ? IE_Pressed : IE_Released,FPlatformTime::Cycles64()));
                if (N==80 || N==119)
                    PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,DeviceId,EKeys::Gamepad_RightShoulder,
                        N==80 ? IE_Pressed : IE_Released,FPlatformTime::Cycles64()));
                Intent=PollDirect();
                DirectSticks.Decode(M,0,Intent,Frame,!Pad,ActiveBasis());
                M.Script[0]=Intent;
                if (N>=124 && N<145 && M.TeamSize==3)
                {
                    M.Human=0;
                    M.Selected=2;
                    M.A[2].P=M.Rim(1);
                }
                // After the clamp sample, keep charge fixed through a catch window and a real LB denial.
                if (N==145)
                {
                    M.Human=M.Selected=0;
                    M.Gain(0);
                    for (int I:M.TeamPlayers(0)) M.A[I].Meter=M.ChargeCost(I,true);
                }
                if (N>=145 && N<180) M.A[0].Caught=0;
                if (N==180) M.A[0].Caught=M.Data[0].UltimateCatchS+1;
                if (N==190 || N==196)
                    PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,DeviceId,EKeys::Gamepad_LeftShoulder,
                        N==190 ? IE_Pressed : IE_Released,FPlatformTime::Cycles64()));
                if (N==219) { Auto=true; M.LocalTeams=false; M.Selected=M.Human=-1; }
            }
            if (!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("ReticleProof")) &&
                M.TeamSize==3 && Regulation.Frame<160)
            {
                if (!Regulation.Frame)
                {
                    M.Gain(0);
                    Seats.Reset(M.TeamSize);
                    Seats.Move(1,-1);
                    Seats.Enabled=Pad=true;
                    Auto=false;
                }
                auto& Device=Seats.Devices[1];
                Device.Connected=true;
                Device.Input={};
                Device.Input.Turbo=Regulation.Frame>=90;
                Seats.Route(M,Frame,ActiveBasis());
                Intent=M.Script[0];
                for (int I:M.Players()) M.Cpu[I]=false;
                M.A[0].P=M.Rim(0)-V2(8,3);
                M.A[1].P=M.Rim(0)-V2(2.1,2.5);
                M.A[2].P=M.Rim(0)-V2(4.2,0);
                M.A[2].Route=ERoute::Roll;
                M.A[2].Fuel=M.T.MaxTurbo;
                M.A[2].Velocity={};
                for (int D:M.Opponents(0)) M.A[D].P=M.Rim(0)-V2(6.+(D-M.First(1))*2.,-4.);
                if (Regulation.Frame>=147)
                {
                    // Switch to a teammate outside the camera after the two target samples.
                    Seats.Enabled=false;
                    M.Human=0;
                    M.Selected=2;
                    M.A[2].P=M.Rim(1);
                }
                if (Regulation.Frame==159)
                {
                    M.Selected=M.Human=-1;
                    Seats.Reset(M.TeamSize);
                    Seats.Enabled=false;
                    Auto=true;
                    M.LocalTeams=false;
                }
            }
            // A separate visual fixture seeds a ready teammate and routes a
            // held lockdown through normal gameplay. Never used in AI games.
            if (FParse::Param(FCommandLine::Get(),TEXT("RingDrill")) && Regulation.Frame<150)
            {
                if (!Regulation.Frame)
                {
                    M.Gain(0);
                    M.LocalTeams=true;
                    for (int I:M.Players())
                    {
                        M.Cpu[I]=false;
                        M.A[I].P={M.TeamOf(I) ? 3.2 : 2.,double(I%M.TeamSize)*3.};
                        M.A[I].Face={M.TeamOf(I) ? -1. : 1.,0};
                    }
                    M.A[1].Meter=M.ChargeCost(1,true);
                    M.Economy.Power[M.TeamOf(1)]=M.ChargeCost(1,false);
                }
                if (FParse::Param(FCommandLine::Get(),TEXT("CompactProof")))
                {
                    if (!Regulation.Frame)
                    {
                        Auto=false;
                        M.Selected=0;
                        M.Economy.Power[0]=2*M.ChargeCost(0,false);
                        M.Economy.Power[1]=M.ChargeCost(M.First(1),false);
                        for (int I:M.Players())
                        {
                            const int Lane=I-M.First(M.TeamOf(I));
                            M.A[I].P=M.Rim(0)+V2(M.TeamOf(I) ? -6.3 : -7.5,Lane%2 ? 3. : Lane ? -3. : 0.);
                        }
                    }
                    for (int I:{1,M.First(1)+1})
                    {
                        M.A[I].Fuel=I==1 ? M.T.MaxTurbo*.12f : 0.f;
                        M.A[I].Rest=M.T.RegenDelay;
                    }
                    // Compare both cameras on the same play without writing the player's camera preference.
                    if (Regulation.Frame==60 && FParse::Param(FCommandLine::Get(),TEXT("RingSurfaceProof")))
                    {
                        CourtView.Mode=ECourtCameraMode::Broadcast;
                        CourtView.Basis.Yaw=-90;
                        Headroom.Lift=Headroom.Velocity=0;
                        TrackCamera(0);
                    }
                    const bool Surface=FParse::Param(FCommandLine::Get(),TEXT("RingSurfaceProof"));
                    if (Surface && Regulation.Frame>=111)
                    {
                        // Same team, same depth, adjacent full, low and empty examples.
                        for (int I:M.Players())
                        {
                            const int SideIndex=M.TeamOf(I),Slot=I-M.First(SideIndex);
                            M.A[I].P=M.Rim(0)+V2(-10.+Slot*3.,SideIndex ? -3. : 3.);
                            M.A[I].Fuel=Slot==0 ? M.T.MaxTurbo : Slot==1 ? .12f*M.T.MaxTurbo : 0.f;
                            M.A[I].Rest=M.T.RegenDelay;
                        }
                    }
                    if (Surface && FParse::Param(FCommandLine::Get(),TEXT("ThemeProof")))
                    {
                        // Exercise real seat selections on the same stopped drill, independent of hardware.
                        const int N=Regulation.Frame;
                        Seats.Reset(M.TeamSize);
                        if (N<30 || (N>=75 && N<90)) Seats.Move(1,-1);
                        if (N>=30 && N<90) Seats.Move(2,1);
                        Seats.Devices[1].Connected=Seats.Devices[2].Connected=true;
                        Seats.Enabled=N<149;
                        Auto=Seats.Watching();
                        Seats.Route(M,Frame,ActiveBasis());
                        M.LocalTeams=true;
                        for (int I:M.Players()) M.Cpu[I]=false;
                        if (N==116)
                        {
                            SkillBanners.Activate(0,false,M.Live,M.TeamSize);
                            SkillBanners.Activate(1,false,M.Live,M.TeamSize);
                            SkillBanners.Activate(M.First(1),false,M.Live,M.TeamSize);
                            M.SpendSpecial(0,false);
                        }
                    }
                    if (Surface && FParse::Param(FCommandLine::Get(),TEXT("RailProof")))
                    {
                        // Hold a real steal window open on the hot handler for matched HUD stills.
                        M.A[0].Hot=true;
                        M.A[0].Exposed=.5f;
                        M.A[0].Caught=0;
                        if (Regulation.Frame==24 || Regulation.Frame==54)
                            COURT_REPORT(TEXT("RAIL PROOF frame=%d owner=%d hot=%d window=%d"),
                                Regulation.Frame,M.Owner,int(M.A[0].Hot),int(M.Window(0)));
                    }
                    if (Surface && FParse::Param(FCommandLine::Get(),TEXT("StopProof")))
                    {
                        const int FrameNo=Regulation.Frame;
                        if (FrameNo==6 || FrameNo==36 || FrameNo==66)
                        {
                            const auto Prior=M.Action;
                            const int Defender=M.First(1);
                            if (FrameNo==6) M.Action.Block(Defender,0,M.Live);
                            M.Event(FrameNo==6 ? TEXT("BLOCK!") : FrameNo==36 ? TEXT("PASS TIP") : TEXT("STEAL"),Defender);
                            UpdateActionBanners(Prior,M.Id);
                        }
                    }
                    if (Surface && FParse::Param(FCommandLine::Get(),TEXT("ScreenProof")))
                        M.Script[0].CallScreen=Regulation.Frame==10;
                    M.Script[0].Special=!Surface && Regulation.Frame==111;
                    if (Regulation.Frame==149) { Auto=true; M.Selected=-1; }
                }
                M.Script[M.First(1)].Turbo=true;
                if (Regulation.Frame==149) M.LocalTeams=false;
            }
            const bool UltimateDrill=!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("UltimateDrill"));
            if (UltimateDrill && Regulation.Frame==0)
            {
                M.Gain(0);
                M.LocalTeams=true;
                const int FirstGuard=M.First(1);
                for (int I:M.Players())
                {
                    const bool Rival=M.TeamOf(I)!=0;
                    const int Slot=I-M.First(M.TeamOf(I));
                    M.Cpu[I]=false;
                    M.A[I].Face=V2(Rival ? -1 : 1,0);
                    const V2 Offset=Rival ? (Slot<2 ? V2(1.8,Slot==0 ? .85 : -.85) : V2(6.,-4.)) :
                        (Slot==0 ? V2(2.8,0) : V2(5.,Slot==1 ? 3. : -3.));
                    M.A[I].P=M.Rim(0)-Offset;
                }
                const auto& Kind=M.Data[0].UltimatePrimary;
                if (Kind=="UpAndUnder")
                {
                    M.A[0].P=M.Rim(0)-V2(5.85,0);
                    M.A[FirstGuard].P=M.A[0].P+V2(1,-1);
                    M.A[FirstGuard+1].P=M.A[0].P+V2(1,1);
                }
                if (Kind=="PivotSpinDunk")
                {
                    M.A[FirstGuard].P=M.A[0].P+V2(.9,-.6);
                    M.A[FirstGuard+1].P=M.A[0].P+V2(.9,.6);
                }
                if (Kind=="ShammgodDunk" || Kind=="DoubleSpinFade")
                {
                    const bool Drive=Kind=="ShammgodDunk";
                    // 3v3 arc cap: Ankle Tax starts inside the arc, where a Lights Out finish fits (~5.9 m).
                    M.A[0].P=M.Rim(0)-V2(Drive ? (M.TeamSize==3 ? 5.95 : 8.8) : 3.5,0);
                    M.A[FirstGuard].P=M.A[0].P+(Drive ? V2(1.31,.10) : V2(.58,0));
                    M.A[FirstGuard+1].P=Drive ? M.Rim(0)-V2(2.,-2.5) : M.A[0].P+V2(-1.1,1.15);
                }
                M.A[0].Meter=M.ChargeCost(0,true);
            }
            if (UltimateDrill && M.LocalTeams)
            {
                M.Script[0].Ultimate=Regulation.Frame==24;
                // Editor-only drill. Move the clock into the last fraction of
                // flight, leaving release validation and scoring to Step.
                if (FParse::Param(FCommandLine::Get(),TEXT("BuzzerBannerProof")) &&
                    M.Phase==EPlay::Shot && M.Ultimate && M.Duration-M.Elapsed<.18f && M.Time>.09f)
                    M.Time=.09f;
                if (Regulation.Frame>24 && M.Phase==EPlay::Inbound) M.LocalTeams=false;
            }
            const bool AlleyDrill=!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("AlleyOopDrill"));
            constexpr int OopEdge=36;
            const bool GuardedOop=Seed==13 || Seed==42 || Seed==73;
            if (AlleyDrill && Regulation.Frame==0)
            {
                M.Gain(0);
                M.LocalTeams=true;
                for (int I=0;I<4;++I)
                {
                    M.Cpu[I]=false;
                    M.A[I].Face=V2(I<2?1:-1,0);
                }
                M.A[0].P=M.Rim(0)-V2(8,3);
                M.A[1].P=M.Rim(0)-V2(GuardedOop ? 3.4 : 4.2,0);
                M.A[1].Velocity={};
                M.A[2].P=GuardedOop ? M.A[1].P+V2(1.15,.6) : M.Rim(0)-V2(1,3);
                M.A[3].P=M.Rim(0)-V2(3,-4);
            }
            if (AlleyDrill && M.LocalTeams)
            {
                // Replay a controller edge through the shared bindings and camera basis.
                M.Script[0]={};
                M.Script[1]={};
                if (Regulation.Frame==OopEdge)
                {
                    FAlleyOopPlan Look;
                    if (GuardedOop)
                    {
                        M.A[2].Fuel=Seed==13 ? M.T.MaxTurbo : M.Legs.TurboCost;
                        M.A[2].Rest=M.T.RegenDelay;
                    }
                    const auto Read=M.OopDecision(0,1,&Look);
                    COURT_REPORT(TEXT("OOP INPUT speed=%.3f read=%d"),M.A[1].Velocity.Size(),int(Read));
                    if (Seed==97 && Look.Valid()) M.A[2].P=V2(Look.Catch)+V2(M.T.HandOffset,0);
                    auto Down=[&](const FKey& Key) { return Key==FCourtBindings::Get(M.TeamSize).AlleyModifier().Pad || Key==EKeys::Gamepad_FaceButton_Bottom; };
                    auto Up=[](const FKey&) { return false; };
                    auto& Command=M.Script[0];
                    Command=FCourtBindings::Get(M.TeamSize).Buttons(true,Down,Down,Up);
                    Command.Move=(M.A[1].P-M.A[0].P).GetSafeNormal().GetRotated(-CourtView.Basis.Yaw-90);
                    DirectSticks.Decode(M,0,Command,Frame,false,CourtView.Basis);
                    COURT_REPORT(TEXT("OOP PAD %s pass=%d turbo=%d lob=%d plain=%d"),
                        *FCourtBindings::Get(M.TeamSize).AlleyLabel({ECourtFamily::Xbox},TEXT("+")),int(Command.Pass),int(Command.Turbo),int(Command.Lob),int(Command.PlainLob));
                }
                M.Script[2].Jump=Seed==97 && M.Alley.Valid() && M.Elapsed>=M.Alley.Apex-M.T.Jump*.5f &&
                    M.Elapsed<M.Alley.Apex && !M.A[2].Air;
                if (Regulation.Frame>OopEdge && !M.Alley.Valid() && !M.A[0].Throw.Left && M.Phase!=EPlay::Pass)
                    M.LocalTeams=false;
            }
            int HighlightCase=0;
            if (M.TeamSize==3 && FParse::Value(FCommandLine::Get(),TEXT("-DunkHighlightProof="),HighlightCase)
                && HighlightCase>=1 && HighlightCase<=3)
                DunkHighlightProof(HighlightCase);
            const bool DunkDrill=!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("DunkDrill"));
            if (DunkDrill && Regulation.Frame==0)
            {
                M.Gain(0);
                M.LocalTeams=true;
                for (int I=0;I<4;++I)
                {
                    M.Cpu[I]=false;
                    M.A[I].Face=V2(I<2?1:-1,0);
                    M.A[I].P=M.Rim(0)-V2(I==0?3.4:I==2?.72:5.,I%2 ? (I==1?3.:-3.) : 0.);
                }
                M.A[0].Fuel=M.T.MaxTurbo;
                M.A[2].Fuel=M.T.MaxTurbo/3;
                M.A[0].Finish=EFinish::Power;
                M.Launch(0,false);
            }
            if (DunkDrill && M.LocalTeams)
            {
                const auto* Take=M.DunkTrack();
                M.Script[2].Jump=Take && M.Phase==EPlay::Dunk && !M.PosterLocked &&
                    M.Elapsed>=Take->Impact-(M.T.BlockStart+M.T.BlockEnd)/2 && !M.A[2].Air;
                if (M.Phase!=EPlay::Dunk) M.LocalTeams=false;
            }
            if (CourtView.IsBehindPlay() && FParse::Param(FCommandLine::Get(),TEXT("BehindPlayHoldProof"))) BehindPlayProof(Frame);
            if (M.TeamSize==3 && !Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("HudCourtProof")))
            {
                // Hold a neutral pad preview until Record samples the ring, then
                // press pass through the same seat and camera basis on the next tick.
                const bool Previewed=Saved.Contains(TEXT("Preview"));
                if (!Previewed && !Seats.Enabled && M.Live>3 && M.LivePlay() &&
                    M.Phase==EPlay::Carry && M.A[M.Owner].Free() && !M.A[M.Owner].Feed)
                {
                    const int Outlet=M.CommandReceiver(M.Owner,{});
                    int Width=0,Height=0;
                    PlayerOwner->GetViewportSize(Width,Height);
                    V2 Pixel;
                    if (M.IsPlayer(Outlet) && PlayerOwner->ProjectWorldLocationToScreen(FVector(M.A[Outlet].P,.12)*100,Pixel) &&
                        Pixel.X>Width*.1 && Pixel.X<Width*.9 && Pixel.Y>Height*.35 && Pixel.Y<Height*.85)
                    {
                        Seats.Reset(M.TeamSize);
                        Seats.Move(1,M.Team ? 1 : -1);
                        Seats.Enabled=Pad=true;
                        Auto=false;
                    }
                }
                if (Seats.Enabled)
                {
                    if (M.Phase!=EPlay::Carry || (Previewed && CourtDriver(M.Owner)!=1))
                    {
                        Seats.Reset(M.TeamSize);
                        Seats.Enabled=false;
                        Auto=true;
                        Pad=false;
                        Intent={};
                    }
                    else
                    {
                        auto& Device=Seats.Devices[1];
                        Device.Connected=true;
                        Device.Input={};
                        Device.Input.Pass=Previewed && !M.A[M.Owner].Throw.Left;
                    }
                    // Routing the empty lobby after release returns control to the CPU.
                    Seats.Route(M,Frame,ActiveBasis());
                    if (Seats.Enabled) Intent=M.Script[M.Owner];
                }
            }
#endif
#if WITH_EDITOR
            // Editor QA only (-ArcProof -ArcShot=<key>, ArcProof.h): one ability shot, or with -ArcJumper
            // the regular jumper from its release spot, held at the ball's peak for side-view stills.
            FString ArcKey;
            const ArcProof::FCase* ArcCase=!Capture.IsEmpty() && FParse::Value(FCommandLine::Get(),TEXT("ArcShot="),ArcKey) ?
                ArcProof::Find(ArcKey) : nullptr;
            static TOptional<FMatch> ArcPeak, ArcPrev;
            const bool GripProof=ArcCase && FParse::Param(FCommandLine::Get(),TEXT("AbilityGripProof"));
            const bool ArcJumper=ArcCase && FParse::Param(FCommandLine::Get(),TEXT("ArcJumper"));
            if (ArcCase && Regulation.Frame>=60)
            {
                if (Regulation.Frame==60)
                {
                    ArcPeak.Reset();
                    ArcPrev.Reset();
                    Auto=false;
                    M.Selected=0;
                    M.LocalTeams=true;
                    for (int J:M.Players()) M.Cpu[J]=false;
                    ArcProof::Stage(M,0,*ArcCase);
                    // A full meter launches auto ultimates before the scripted
                    // RB input. Only charge the two ultimate proof cases.
                    if (GripProof && ArcKey!="OrbitalThree" && ArcKey!="DoubleHelix")
                        M.A[0].Meter=0;
                    if (ArcJumper)
                    {
                        auto& H=M.A[0];
                        H.P=ArcProof::ReleaseSpot(M,0,*ArcCase);
                        H.Face=(M.Rim(0)-H.P).GetSafeNormal();
                        for (int J:M.Opponents(0)) M.A[J].P=M.Rim(0)-V2(12,-4.+2*(J%3));
                    }
                }
                for (int J:M.Players()) M.Script[J]={};
                if (GripProof)
                {
                    auto& H=M.A[0];
                    auto& C=M.Script[0];
                    if (Regulation.Frame==84)
                    {
                        M.Economy.Power[M.TeamOf(0)]=M.ChargeCost(0,false);
                        H.Fuel=M.T.MaxTurbo;
                        if (ArcKey=="TremorHook") M.A[M.Opponents(0)[0]].P=H.P+V2(0,1.5);
                        if (ArcKey=="SecondSight") H.P=M.Rim(M.TeamOf(0))-V2(7.5,0);
                        if (ArcKey=="DoubleHelix" || ArcKey=="OrbitalThree")
                        {
                            H.Caught=0;
                            M.Commit(0,{});
                        }
                        else C.Special=true;
                    }
                    if (ArcKey=="SecondSight" && Regulation.Frame==110) C.Shoot=true;
                    if (H.Hold>0 && H.Hold+Frame>=M.ShotTarget(0))
                        C.Release=C.SpecialUp=true;
                }
                else if (Regulation.Frame==84) ArcProof::Launch(M,0,*ArcCase,ArcJumper);
            }
#endif
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
            if (!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("LanternProof")))
                HoopsAI::Lab::LanternFrame(M,Regulation.Frame,Frame,[&]{ TickMatch(Frame,{}); });
            else
#endif
                TickMatch(Frame,{});
#if WITH_EDITOR
            if (ArcCase && !GripProof && Regulation.Frame>84)
            {
                if (!ArcPeak && ArcProof::Released(M) && ArcPrev && M.Z<ArcPrev->Z)
                {
                    ArcPeak=ArcPrev;
                    COURT_REPORT(TEXT("ARC PROOF case=%s jumper=%d frame=%d apex=%.3f ball=%.3f,%.3f"),
                        ArcCase->Key,int(ArcJumper),Regulation.Frame,ArcPeak->Z,ArcPeak->Ball.X,ArcPeak->Ball.Y);
                }
                if (ArcPeak) M=*ArcPeak;
                else if (ArcProof::Released(M)) ArcPrev=M;
            }
#endif
            Pose(Frame);
#if WITH_EDITOR
            // In the isolated arm recovery proof, overthrow an early pass.
            // Let PassFlight resolve the miss and the CPU recover normally.
            static const bool ArmCatchProof=FParse::Param(FCommandLine::Get(),TEXT("ArmCatchProof"));
            if (ArmCatchProof && M.Live<4 && M.Phase==EPlay::Pass && M.Elapsed+Frame>=M.Duration &&
                M.IsPlayer(M.PassReceiver) && !M.Alley.Valid())
                M.Goal=M.A[M.PassReceiver].P+V2(0,M.T.Pass.CatchReachM+1);
            if (UltimateDrill && Regulation.Frame<((M.Data[0].UltimatePrimary=="ShammgodDunk" || M.Data[0].UltimatePrimary=="UpAndUnder") ? 400 : 260) &&
                !FParse::Param(FCommandLine::Get(),TEXT("UltimateBannerProof")) &&
                !FParse::Param(FCommandLine::Get(),TEXT("BuzzerBannerProof")))
                FScreenshotRequest::RequestScreenshot(Capture/FString::Printf(TEXT("Finish-%04d.png"),Regulation.Frame),false,false);
            else if (AlleyDrill && Regulation.Frame<192)
                FScreenshotRequest::RequestScreenshot(Capture/FString::Printf(TEXT("Oop-%04d.png"),Regulation.Frame),true,false);
            else if (RimProof && Regulation.Frame>=60 && Regulation.Frame<200)
            {
                const auto& Runner=M.A[0];
                COURT_REPORT(TEXT("RIM METER frame=%d speed=%.3f hold=%.3f lay=%.3f span=%.3f release=%.3f phase=%d"),
                    Regulation.Frame,Runner.Velocity.Size(),Runner.Hold,Runner.LayElapsed,Runner.LaySpan,Runner.LayButton,int(M.Phase));
                FScreenshotRequest::RequestScreenshot(Capture/FString::Printf(TEXT("Rim-%04d.png"),Regulation.Frame),false,false);
            }
            else if (DunkDrill && Regulation.Frame<200)
                FScreenshotRequest::RequestScreenshot(Capture/FString::Printf(TEXT("Dunk-%04d.png"),Regulation.Frame),true,false);
            else
#endif
            Record();
            if(M.Phase==EPlay::Final || ++Regulation.Frame>MatchLength*M.T.Verification.SimulationHz*3)
                {
                COURT_REPORT(TEXT("AI PRESENT frames=%d swaps=%d impactCm=%.5f"),HudFrames,HudSwaps,CameraOffset);
#if WITH_EDITOR
                if (CourtView.IsBehindPlay())
                    UE_LOG(LogTemp,Display,TEXT("COURTVIEW frames=%d tracked=%d frontcourt=%d rim=%d flips=%d players=%d"),CourtView.Frames,CourtView.Tracked,CourtView.Frontcourt,CourtView.RimVisible,CourtView.Flips,M.PlayerCount());
#endif
                Regulation.End(M);
                if(Loaded!=int(UE_ARRAY_COUNT(Pool)) || HudSwaps || CameraOffset>.001) Regulation.Failed=true;
            }
        }
#if WITH_EDITOR
        else if (!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("finishproof")) && Frames < (Seed == 702 ? 36 : 6*(15+5*4))*6)
        {
            // All regulation measurements are sealed before these staged poses.
            if (Seed == 702 && Frames == 0) Frames = 30*6;
            const int Index = Frames/6;
            const FString Label = StageFinishProof(M,Index);
            Highlights = {};
            ActivePower = Index/6 - 6;
            if (ActivePower >= PowerDunks::Count)
            {
                ActivePower = -1;
                M.OopFinish = Index/6==14;
            }
            GoalAge = -1;
            PossessionFlash = 0;
            Pose(0);
            if (Index%6 < 3)
                Cam->AddActorWorldOffset(FVector(M.Team ? 365 : -365, 0, 0));
            else
            {
                const V2 Target = M.Rim(M.Team);
                const double Distance = (HeightM - 1.15) / FMath::Tan(FMath::DegreesToRadians(PitchDeg));
                Cam->SetActorLocation(FVector(Target.X, Distance, HeightM)*100);
            }
            if (++Frames%6 == 0)
            {
                FScreenshotRequest::RequestScreenshot(Capture / (Label + TEXT(".png")),false,false);
                if (M.PosterLocked && M.PosterElapsed==0)
                {
                    const FVector Thigh=Players[M.PosterDunker]->GetSocketLocation(M.PosterVariant==3?"thigh_l":"thigh_r");
                    const FVector Palm=Players[M.PosterDefender]->GetSocketLocation("ball_socket_r");
                    COURT_REPORT(TEXT("R7 paired %s attacker=%s defender=%s contactCm=%.3f"),*Label,
                        *Playing[M.PosterDunker].ToString(),*Playing[M.PosterDefender].ToString(),FVector::Dist(Thigh+FVector(M.PosterDirection*15.,-5.),Palm));
                }
                COURT_REPORT(TEXT("R7 staged %s rimDistanceCm=%.3f"), *Label,
                    100*FVector::Dist(VisualBall,FVector(M.Rim(M.Team),M.T.RimHeight)));
            }
        }
        else if (!Capture.IsEmpty() && Seed==701 && FParse::Param(FCommandLine::Get(),TEXT("finishproof")) && Frames<1260+3*192)
        {
            // Deterministic presentation reel after the sealed report. Leave the broadcast rail intact.
            const int F=Frames++-1260, K=F%192, Mode=F/192;
            constexpr float Frame=1.f/60;
            const float T=(K-54)*Frame;
            if (K==0)
            {
                StageFinishProof(M,(Mode ? 8 : 4)*6);
                ActivePower=Mode ? 2 : -1;
                M.PosterDunker=M.PosterDefender=-1;
                Highlights={};
                M.PosterVariant=-1;
                M.Ball=M.A[2].P=M.Origin=M.Goal+V2(4.2,0);
                M.Distance=4.2f;
                M.A[2].Finish=Mode ? EFinish::Power : EFinish::Auto;
                if (Mode==2)
                {
                    M.A[0].P=M.Goal+V2(.32,0);
                    M.A[0].Face=V2(1,0);
                }
                M.Elapsed=0;
                M.Z=M.T.Hand;
                M.Freeze=M.HoldFrame=M.Flash=M.Shake=0;
                GoalAge=-1;
                BallTrail.Reset();
                Pose(0);
            }
            if (K<=54)
            {
                M.Elapsed=FMath::Min(M.Duration,K*Frame);
                M.Ball=M.A[2].P=FMath::Lerp(M.Origin,M.Goal,double(K)/54);
            }
            if (Mode==2 && K>=38)
            {
                M.PosterDunker=2;
                M.PosterDefender=0;
                M.PosterVariant=1;
                M.PosterDirection=V2(-1,0);
                M.PosterStart=38*Frame;
                M.PosterLocked=K<=54;
                M.PosterSlamAt=.18f;
                M.PosterElapsed=K<=54 ? .18f*(K-38)/16 : .18f+T;
                M.PosterAge=FMath::Max(0.f,1.2f-T);
                M.A[0].Fallen=M.PosterRecovery=1.4f;
                M.A[0].Down=FMath::Clamp(1.4f-T,0.f,1.4f);
            }
            if (K==54)
            {
                GoalSide=1;
                GoalAge=0;
                Monster=false;
                DunkHit=true;
                Rock.Slam(2,Mode!=0,Mode==2);
            }
            if (K>54)
            {
                M.Phase=EPlay::Inbound;
                M.Resetting=M.ScoredReset=true;
                M.Elapsed=0;
                M.ResetAge=T;
                M.A[2].LandingSpan=.68f;
                M.A[2].Landing=FMath::Max(0.f,.68f-T);
                const float FloorT=.593f;
                const float Bounce=FMath::Max(0.f,T-FloorT);
                M.Z=T<FloorT?FMath::Max(.135f,M.T.RimHeight-2*T-4.905f*T*T):
                    FMath::Max(.135f,.135f+5.9f*Bounce-4.905f*Bounce*Bounce);
                M.Ball=M.Goal+V2(-T*.55,0);
            }
            Pose(Frame);
            FScreenshotRequest::RequestScreenshot(Capture/FString::Printf(TEXT("Rock-%03d.png"),F),false,false);
            COURT_REPORT(TEXT("R7 rock frame=%d loadCm=%.3f hang=%d"),F,GoalAge<0?0.:Rock.Down(GoalAge),int(Mix.Hanging[2]));
        }
        else if (ActionBanners.HasBuzzer())
        {
            if (!CountdownProof) Pose(Dt);
            if (FParse::Param(FCommandLine::Get(),TEXT("BuzzerBannerProof"))) Record();
            return;
        }
        else if (CountdownProof && Age-FinalAt<2.5f) return;
        else if (!Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("HudCourtProof")) &&
                 Age-FinalAt<2.4f)
        {
            if (Age-FinalAt>2.f) Record();
            return;
        }
#endif
        else if((EndDelay+=Dt)>(ClockProof ? Mix.Music.TailSeconds+2.f : .5f))
        {
            bool Music=Mix.Music.Report();
            if (BrandStills) Mix.Music.Update(this,M,0,true);
            FPlatformMisc::RequestExitWithStatus(false,Regulation.Failed || !Music?1:0);
        }
        return;
    }
    if (M.Basics)
    {
        if (Regulation.Finished)
        {
            if ((EndDelay += Dt) > .5f)
                FPlatformMisc::RequestExitWithStatus(false, Regulation.Failed ? 1 : 0);
            return;
        }
        bool Active = M.Phase != EPlay::Inbound && !M.HoldFrame;
        if (Active)
            Regulation.Input(M);
        const FMatch Before = M;
        TickMatch(1.f / 60, {});
        if (Active)
            Regulation.Observe(Before, M);
        Pose(1.f / 60);
        Record();
        return;
    }
    auto Tap = [&](FKey K) { return PlayerOwner->WasInputKeyJustPressed(K); };
    const FKey A=EKeys::Gamepad_FaceButton_Bottom, B=EKeys::Gamepad_FaceButton_Right,
        X=EKeys::Gamepad_FaceButton_Left, Y=EKeys::Gamepad_FaceButton_Top;
    if (Tap(EKeys::Gamepad_Special_Right) || Tap(A) || Tap(X) || Tap(Y)) Pad=true;
    if (Tap(EKeys::P) || Tap(EKeys::Enter) || Tap(EKeys::Escape)) Pad=false;
    if (Menu || M.Phase == EPlay::Final)
    {
        if (!Auto && !Menu && (Tap(EKeys::X) || Tap(X)))
        {
            Mix.Reset();
            Cursor=1;
            OpenFront(IsExhibition() ? EFront::Draft : EFront::Controllers);
            return;
        }
        if (!Auto && !Menu && (Tap(A) || Tap(EKeys::Enter)))
        {
            Mix.Reset();
            FrontAudio::Play(this,FrontAudio::ECue::Select);
            Menu = false;
            Highlights = {};
            ActivePower = -1;
            CountdownTick=-1;
            HornAt=FinalAt=-100;
            SkillBanners={};
            ShotActor=INDEX_NONE;
            TopGrade={};
            ShotHaloSize.Reset();
            OrbitalSwish=-1;
            StealPulse::Hide(Suction);
            const int JoinedSides = Seats.Enabled && !Auto ? (int(Seats.HasHuman(0)) | (int(Seats.HasHuman(1)) << 1)) : 0;
            M.Start(Seats.Enabled && M.TeamSize==3 ? -1 : Side, ++Seed, Draft, MatchLength, false,
                    UGameplayStatics::GetCurrentLevelName(this),M.TeamSize,JoinedSides);
            M.ConfigureQuickMatch();
            if (IsExhibition())
            {
                CourtView.Load(M.TeamSize);
                DirectSticks={};
                ShotKey=SkillKey=INDEX_NONE;
                Intent={};
                BallTrail.Reset();
            }
            Splash={};
            InitLegendarySplash();
            BindActionBanners();
            for (int I:M.Players())
            {
                ReadySince[I]=-1;
                WasSpent[I]=false;
                LegChips[I]={};
                Fumbles[I]={};
                SkillChanged[I]=Fired[I]=-10;
            }
        }
        else if (!Auto && !Menu && (Tap(B) || Tap(EKeys::Escape)))
        {
            Mix.Music.Update(this,M,0,true);
            Mix.Reset();
            FrontAudio::Play(this,FrontAudio::ECue::Back);
            OpenFront(EFront::Home);
        }
        else if (Auto && M.Basics && (EndDelay += Dt) > 2)
            FPlatformMisc::RequestExit(false);
    }
    else
    {
        FCommands C=PollDirect();
        const bool ExhibitionMenu=IsExhibition() && !M.Harness && !M.Basics;
        bool Resume=false;
        if (M.Paused && ExhibitionMenu)
        {
            Seats.Poll(PlayerOwner,false);
            if (Seats.Controls)
            {
                if (Seats.Cancel || Tap(B)) { Seats.Controls=false; return; }
                ControlsPage.Navigate(Seats.DX);
                if (Seats.Confirm || Tap(A)) Inputs.Toggle();
            }
            else
            {
                Seats.Row=FTrioFront::HomeFocus(Seats.Row,Seats.DY);
                if (Seats.Confirm || Tap(A))
                {
                    if (Seats.Row==1) { Seats.Controls=true; ControlsPage={}; return; }
                    if (Seats.Row==2) { ++Seed; TravelToCourt(); return; }
                    if (Seats.Row==3)
                    {
                        M.Paused=false;
                        Mix.Reset();
                        HomeChoice=0;
                        OpenFront(EFront::Home);
                        return;
                    }
                    Resume=true;
                }
            }
        }
        else if (M.Paused)
        {
            ControlsPage.Direct(Tap);
            if (Tap(EKeys::Enter) || Tap(A)) Inputs.Toggle();
        }
        if (Resume || C.Pause || (M.Paused && (Tap(B) || Tap(EKeys::Escape))))
        {
            ControlsPage={};
            Seats.Row=0;
            Seats.Controls=PauseMore=false;
            M.Paused=!M.Paused;
            DirectSticks.Cancel(M,C.Flick);
            ShotKey=SkillKey=INDEX_NONE;
            if (M.IsPlayer(M.Selected))
            {
                M.Gestures[M.Selected]={};
                M.Gestures[M.Selected].Latched=DirectSticks.Blocked;
                M.LateActions[M.Selected]={};
            }
            Mix.Update(this,M,0);
            return;
        }
        if (M.Paused && (Tap(EKeys::C) || Tap(Y)))
        {
            SetCameraMode(FCourtCamera::Other(CourtView.Mode));
            return;
        }
        if (!Auto) DirectSticks.Decode(M,M.Selected,C,Dt,!Pad,ActiveBasis());
        if (C.Shoot) ShotKey=M.Selected;
        if (C.Special) SkillKey=M.Selected;
        C.Release&=ShotKey==M.Selected;
        C.SpecialUp&=SkillKey==M.Selected;
        Intent = C;
        // Seeded Watch runs use the same fixed simulation clock as the balance probe.
        if (Auto)
        {
            AutoTime += Dt;
            while (AutoTime >= 1. / 60)
            {
                TickMatch(1.f / 60, {});
                AutoTime -= 1. / 60;
            }
            Pose(Dt);
            Record();
            return;
        }
        float Left = Dt;
        while (Left > 0)
        {
            float Slice = FMath::Min(Left, 1.f / 60);
            TickMatch(Slice, C);
            // The press may belong to the passer, but the new gather owns the release.
            if (M.TeamSize==3 && C.ShootHeld && M.Phase==EPlay::Carry && M.Owner==M.Selected &&
                M.Passer>=0 && M.A[M.Owner].Caught==0 && (M.A[M.Owner].Hold || M.A[M.Owner].Lay))
            {
                ShotKey=M.Owner;
                if (M.A[M.Owner].FloatShot) SkillKey=M.Owner;
            }
            if (M.Selected != ShotKey || C.Release)
                ShotKey = -1;
            if (M.Selected != SkillKey || C.SpecialUp)
                SkillKey = -1;
            C.Flick = {};
            C.Spin = 0;
            Left -= Slice;
            C.Pass = C.Shoot = C.Release = C.Reach = C.Jump = C.Pick = C.Special = C.SpecialUp = C.Ultimate = C.CallScreen = false;
        }
    }
    if (!M.Paused)
        Pose(Dt);
    Record();
}
void ACourtHUD::Record()
{
#if WITH_EDITOR
    if (Regulation.Frame==600 && !Capture.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("HeightAudit")))
        HeightAudit::Check(M,Highlights,VisualBall,Players,Playing,[this](int I){ Animate(I,1.f/60); });
    if (QAShots::Record(Regulation.Frame)) return;
    if (M.Data[0].Id=="val_kovacs") ValCrisp::Sample(Regulation.Frame,PlayerOwner,Players[0]);
#endif
    if (!Movie.IsEmpty() && Frames < (FParse::Param(FCommandLine::Get(),TEXT("RingFilm")) ? 1800 : 1200))
    {
        FScreenshotRequest::RequestScreenshot(Movie / FString::Printf(TEXT("f%05d.png"), Frames++), false,
                                              false);
        return;
    }
    if (Capture.IsEmpty())
        return;
#if WITH_EDITOR
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("BlockContactProof")) && M.Swat.Active(M) && !M.Elapsed)
    {
        if (M.HoldFrame==M.T.ImpactHold || (CourtView.IsBehindPlay() && M.HoldFrame<M.T.ImpactHold-.035f))
        {
            if (M.HoldFrame<M.T.ImpactHold-.035f)
            {
                CourtView.Mode=ECourtCameraMode::Broadcast;
                Headroom.Lift=Headroom.Velocity=0;
                TrackCamera(0);
            }
            auto& Shot=GetHighResScreenshotConfig();
            Shot.SetResolution(1920,1080,1);
            Shot.FilenameOverride=Capture/(CourtView.IsBehindPlay()?TEXT("Block_BehindPlay.png"):TEXT("Block_Broadcast.png"));
            GetWorld()->GetGameViewport()->Viewport->TakeHighResScreenShot();
        }
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("JumpShotProof")))
    {
        if (M.Id==1 && (M.Phase==EPlay::Carry || M.Phase==EPlay::Shot))
            FScreenshotRequest::RequestScreenshot(Capture/FString::Printf(TEXT("Jump-%05d.png"),Regulation.Frame),true,false);
        return;
    }
    static const bool BannerProof = FParse::Param(FCommandLine::Get(),TEXT("bannerproof"));
    if (BannerProof && M.Harness) return RecordActionBanner();
#endif
    auto Snap = [&](FString Label) {
        if (!Saved.Contains(Label) && !FScreenshotRequest::IsScreenshotRequested())
        {
            FScreenshotRequest::RequestScreenshot(Capture / (Label + TEXT(".png")), false, false);
            Saved.Add(Label);
            COURT_REPORT(TEXT("T3 still %s at %.3f"),*Label,M.Live);
        }
    };
#if WITH_EDITOR
    if (M.Harness && M.Human==0 && M.Selected==2 &&
        ((Regulation.Frame==140 && FParse::Param(FCommandLine::Get(),TEXT("InputProof"))) ||
         (Regulation.Frame==157 && FParse::Param(FCommandLine::Get(),TEXT("ReticleProof")))))
    {
        V2 Pixel;
        if (!PlayerOwner->ProjectWorldLocationToScreen(FVector(M.A[2].P,M.Height(2)+1.9)*100,Pixel) ||
            Pixel.X<0 || Pixel.X>1920 || Pixel.Y<0 || Pixel.Y>1080) Snap(TEXT("Clamp"));
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("InputProof")))
    {
        if (Regulation.Frame>=48 && Regulation.Frame<78 && M.Owner==0 && M.Phase==EPlay::Carry &&
            PadRaw.LY>.3 && M.A[0].Velocity.Size()>.1) Snap(TEXT("Dribble"));
        if (FCompactHUD::ShowsPower(M) && Inputs.Result==TEXT("NO POWER") && Inputs.Showing(Age) && Age-Inputs.At>.12f)
            Snap(TEXT("NoPower"));
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("ReticleProof")))
    {
        if (Regulation.Frame==80 && PassReticle.Target>=0) Snap(TEXT("Receiver"));
        if (Regulation.Frame==145 && PassReticle.Target>=0 && FTrioCues::ReadPlay(M,Intent,true).Oop)
            Snap(TEXT("Oop"));
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("CompactProof")))
    {
        if (FParse::Param(FCommandLine::Get(),TEXT("RingSurfaceProof")))
        {
            if (FParse::Param(FCommandLine::Get(),TEXT("ThemeProof")))
            {
                switch (Regulation.Frame)
                {
                case 24: Snap(TEXT("Home")); break;
                case 54: Snap(TEXT("Away")); break;
                case 72: Snap(TEXT("DefenseWide")); break;
                case 85: Snap(TEXT("Versus")); break;
                case 108: Snap(TEXT("Watch")); break;
                case 134: Snap(TEXT("Stack")); break;
                }
                return;
            }
            if (Regulation.Frame==55 && CourtView.IsBehindPlay()) Snap(TEXT("BehindPlay"));
            if (Regulation.Frame==106 && !CourtView.IsBehindPlay()) Snap(TEXT("Broadcast"));
            if (Regulation.Frame==145) Snap(TEXT("TurboLevels"));
            return;
        }
        if (Regulation.Frame==106) Snap(TEXT("Compact-ReadyLock"));
        if (FCompactHUD::ShowsPower(M))
        {
            const float Since=Age-CompactHUD.Burst[0].Start;
            if (Since>RingTheme.BlinkSeconds+.11f && Since<.5f) Snap(TEXT("Compact-Shatter"));
            if (Since>.77f && Since<1.5f) Snap(TEXT("Compact-One"));
        }
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("HudCourtProof")))
    {
        if (M.Phase==EPlay::Final && !HoldingScore()) Snap(TEXT("Final"));
        // Photograph the live release while the ball is still in flight.
        if (ShotDebug && M.Phase==EPlay::Shot && M.Owner==ShotActor && !M.Ultimate &&
            !Splash.Active() && !M.Paused && Age-ShotAt>=.1f && Age-ShotAt<.6f)
            Snap(M.Scoop ? TEXT("ShotDebug-Layup") : TEXT("ShotDebug-Jumper"));
        if (Regulation.Frame==106 && FParse::Param(FCommandLine::Get(),TEXT("RingDrill")) &&
            M.IsLockedDown(M.First(1)) && M.CanAfford(1,true)) Snap(TEXT("ReadyLock"));
        // Record runs before the world widget update. Let the routed target
        // reach the court surface before photographing the pre-release state.
        if (M.TeamSize==3 && M.Phase==EPlay::Carry && CourtDriver(M.Owner)==1 && M.A[M.Owner].Free())
        {
            if (PassReticle.Target>=0 && Age-PassReticle.Changed>=RingTheme.ReticleSeconds)
                Snap(TEXT("Preview"));
        }
        if (M.Phase==EPlay::Pass && M.Elapsed>M.Duration*.35f && M.Elapsed<M.Duration*.8f)
            Snap(TEXT("Receiver"));
        if (M.Phase==EPlay::Pass && Saved.Contains(TEXT("Preview")) && M.Elapsed>M.Duration*.8f)
            Snap(TEXT("Catch"));
        if (M.Phase==EPlay::Carry && M.Live>1)
        {
            if (M.IsContained(M.Owner)) Snap(TEXT("Contained"));
            for (int I:M.Players())
                if (CompactHUD.Cards[I].CanFire && Age-AthleteRings[I].ReadyAt>.2f) Snap(TEXT("UltimateReady"));
            for (int D:M.Opponents(M.Owner))
                if (M.IsLockedDown(D)) Snap(TEXT("Lockdown"));
            if (M.Live>8 && M.LivePlay()) Snap(TEXT("Earned"));
            if (M.TeamSize==3 && M.Live>5 && M.LivePlay()) Snap(TEXT("Matchup"));
            if (M.Live>1 && M.Live<2) Snap(TEXT("Opening"));
            if (CourtView.IsBehindPlay())
            {
                int Width=0,Height=0;
                PlayerOwner->GetViewportSize(Width,Height);
                for (int I:M.Players())
                {
                    V2 Pixel;
                    if (!PlayerOwner->ProjectWorldLocationToScreen(FVector(M.A[I].P,.12)*100,Pixel) ||
                        Pixel.X<0 || Pixel.X>Width || Pixel.Y>Height || Pixel.Y<0)
                        Snap(TEXT("Edge"));
                }
            }
        }
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("CourtFeedbackProof")))
    {
        if (M.Phase==EPlay::Tell && M.Window(M.Owner) && M.Elapsed>=.32f)
            Snap(M.Team ? TEXT("Counter-Defense") : TEXT("Counter-Attack"));
        if (Fumbles[0].Remaining>0 && M.Phase==EPlay::Loose && M.Elapsed>=.07f)
            Snap(TEXT("Fumble-Loose"));
        if (Fumbles[0].Remaining>0 && M.Phase==EPlay::Carry && Fumbles[0].Remaining<.75f)
            Snap(TEXT("Fumble-Recovery"));
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("BuzzerBannerProof")))
    {
        const auto& Call=ActionBanners.Active;
        if (ActionBanners.HasBuzzer() && BannerNow()-Call.Started>=.35f)
        {
            if (Call.Kind==EActionBanner::Ultimate) Snap(TEXT("AtHorn-Ultimate"));
            if (Call.Kind==EActionBanner::Buzzer) Snap(TEXT("Buzzer-Beater"));
        }
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("UltimateBannerProof")))
    {
        const auto& Call=ActionBanners.Active;
        if (Call.Kind==EActionBanner::Ultimate && M.Live-Call.Started>=.32f)
            Snap(TEXT("Rimbreakers-Ultimate-")+HeroUI::DisplayName(M.Data[Call.Hero]));
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("AnkleBannerProof")))
    {
        const auto& Call=ActionBanners.Active;
        if (Call.Kind==EActionBanner::Ankles && M.Live-Call.Started>=.32f)
            Snap(TEXT("Rimbreakers-Ankles"));
        return;
    }
    if (LegendProof || (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("LegendarySplashLive"))))
    {
        if (Splash.Active() && Splash.Phase>=.50f && Splash.Phase<.60f)
            Snap(TEXT("Rimbreakers-Legendary-")+HeroUI::DisplayName(M.Data[Splash.Athlete]));
        return;
    }
    if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("SkillBannerProof")))
    {
        if (SkillBanners.Slots[0][0].Held(M.Live) && SkillBanners.Slots[1][0].Held(M.Live))
            Snap(TEXT("Rimbreakers-Skills"));
        return;
    }
    static const bool LegProof=FParse::Param(FCommandLine::Get(),TEXT("HeavyLegsProof"));
    if (LegProof && M.Harness)
    {
        for (int I:M.Players())
        {
            const auto& Chip=LegChips[I];
            if (Chip.Alpha==1)
                Snap(FString::Printf(TEXT("HeavyLegs-%s-%d"),*HeroUI::DisplayName(M.Data[I]),Chip.Pips));
            else if (Chip.Alpha>.4f && Chip.Alpha<.6f)
                Snap(TEXT("Fade-")+HeroUI::DisplayName(M.Data[I]));
            else if (!Chip.Pips && Saved.Contains(TEXT("Fade-")+HeroUI::DisplayName(M.Data[I])))
                Snap(TEXT("Clear-")+HeroUI::DisplayName(M.Data[I]));
        }
        return;
    }
#endif
    if(M.Harness || (Auto && !M.Basics))
    {
        for (int I:M.Players())
            if (ReadySince[I]>=0 && Age-ReadySince[I]>.32f && M.LivePlay())
                Snap(M.TeamOf(I)==0 ? TEXT("10-Ready") : TEXT("11-RivalReady"));
        if (M.LivePlay())
        {
            for (int I:M.Players())
                if (M.A[I].Down>0)
                {
                    Snap(TEXT("Recovery-")+M.Data[I].Id.ToString());
                    if (M.A[I].Pose=="React_Seated" && M.A[I].Fallen-M.A[I].Down>.16f)
                        Snap(TEXT("Seated-")+M.Data[I].Id.ToString());
                }
            if (M.Grace>0) Snap(TEXT("Grace"));
        }
        for (int I:M.Players())
        {
            const auto& Beat = Highlights.Beats[I];
            if (!Beat.Clip.IsNone() && Playing[I]==Beat.Clip && Beat.Age >= (Beat.Cosmetic ? .44f : .015f))
                Snap(TEXT("Highlight-")+Beat.Clip.ToString());
        }
        if (M.Pop>.42f && M.Pop<.83f && M.SuperPop) Snap(TEXT("12-NamePop"));
        if (M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk)
        {
            int Width, Height;
            FVector2D Pixel;
            PlayerOwner->GetViewportSize(Width,Height);
            if (PlayerOwner->ProjectWorldLocationToScreen(VisualBall*100,Pixel) && Pixel.Y<Height*.22)
            {
                Snap(TEXT("14-HighBall"));
                if (Pixel.Y<0) Snap(TEXT("15-Apex"));
            }
        }
        if (M.Phase==EPlay::Dunk && M.Elapsed>M.Duration*.55f) Snap(TEXT("13-Flight"));
        if (M.Phase==EPlay::Dunk && M.Elapsed >= M.Duration*.965f)
            Snap(M.Ultimate ? TEXT("21-PowerGrip") : M.Sky ? TEXT("22-SkyGrip") : TEXT("23-Grip"));
        if (GoalAge > .09f && GoalAge < .16f)
            Snap(DunkHit ? (M.Repair > 0 ? TEXT("24-Break") : TEXT("25-Bend")) : TEXT("26-Net"));
        if (Descending && VisualBall.Z > 5.5 && (M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk)) Snap(TEXT("27-Return"));
        if(M.Repair>1.25 && M.Repair<1.46) Snap("06-Shatter");
        if(M.Ultimate && M.Elapsed>M.Duration*.67f) Snap("05-Ultimate");
        if (M.Ultimate && M.Phase==EPlay::Dunk && M.Elapsed>=M.Duration*.93f)
            Snap(TEXT("16-UltimateContact"));
        if (M.Phase==EPlay::Inbound && M.Live>0 && M.Elapsed>.15f) Snap(TEXT("20-Locked"));
        if (MatchLength==90 && M.Time>89 && Age>.45f) Snap(TEXT("17-OpeningClock"));
        if (M.Time>0 && M.Time<4 && !M.OT && M.LivePlay()) Snap(TEXT("18-ClosingClock"));
        if (M.Clock>0 && M.Clock<3.5f && M.LivePlay()) Snap(TEXT("19-PossessionClock"));
        if(M.Phase==EPlay::Tell && M.Elapsed>.28) Snap("07-Tell");
        if(M.Live>5 && M.Phase==EPlay::Carry && M.A[M.Owner].Sprinting) Snap("08-Drive");
        if(M.Phase==EPlay::Shot && M.Elapsed>.32 && !M.Ultimate) Snap("09-Jumper");
        if (M.Phase == EPlay::Pass && M.Outlet && M.Elapsed > M.Duration * .35f)
        {
            // A long outlet can outrun the broadcast camera. Wait for a frame
            // where both ends of the pass are visible, without touching play.
            int Width, Height;
            PlayerOwner->GetViewportSize(Width, Height);
            auto Visible = [&](int I) {
                FVector2D Pixel;
                return PlayerOwner->ProjectWorldLocationToScreen(FVector(M.A[I].P, 1) * 100, Pixel) &&
                       Pixel.X > Width * .05 && Pixel.X < Width * .95 &&
                       Pixel.Y > Height * .12 && Pixel.Y < Height * .92;
            };
            if (Visible(M.Owner) && M.IsTeammate(M.Owner,M.PassReceiver) && Visible(M.PassReceiver))
                Snap("01-Breakaway");
        }
        if(M.Phase==EPlay::Carry && M.Evading && M.A[M.Owner].Velocity.Size()>M.T.DriveSpeed)
            Snap("02-Lane");
        if((M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk) && M.Opponents(M.Owner).ContainsByPredicate([&](int J){return M.A[J].Sealed;}))
            Snap("03-BoxOut");
        if(M.Phase==EPlay::Carry && M.Teammates(M.Owner).ContainsByPredicate([&](int J){
            const auto& Q=M.A[J];
            return Q.Route==ERoute::Roll && Q.Velocity.Size()>M.T.DriveSpeed && Q.RouteTime<M.T.Partner.CutS-M.T.Partner.SetFeetS;
        }))
            Snap("04-PickRoll");
        return;
    }
    if (M.Basics)
    {
        if(M.Live>=10 && M.Live<12.5f && M.ScreenHit && M.A[0].Route==ERoute::Roll &&
           M.A[0].Velocity.Size()>M.T.DriveSpeed)
            Snap("04-PickRoll");
        if (M.A[1].Lay > .32f && M.Live < 18)
            Snap("01-AutoLayup");
        if (M.A[2].Hold > .48f && M.Fading == false && M.A[2].Finish == EFinish::Fade)
            Snap("02-Fadeaway");
        if (M.A[1].Sealed && M.Leader == 1 && M.Elapsed > .57f && M.Live > 42)
            Snap("03-BoxOut");
        if (M.A[2].Broken && M.A[2].Lock > .08f && M.A[2].Lock < .21f)
            Snap("04-Break");
        if (M.Wide(0) && M.A[2].Reach > 0 && M.A[2].Reach < .055f)
            Snap("06-RepeatPoke");
        return;
    }
    if (Menu && Age > .45)
        Snap(TEXT("Menu"));
    if (M.Phase == EPlay::Final && EndDelay > .6)
        Snap(TEXT("06-Final"));
    else if (M.Live == 0 && M.Elapsed > .65)
        Snap(TEXT("01-Tipoff"));
    else if (M.Phase == EPlay::Dunk && M.Distance > M.T.DunkRadius && M.Elapsed > .39 && M.Elapsed < .51)
        Snap(TEXT("02-Launch"));
    else if (M.Message == TEXT("BLOCK!") && M.Notice > M.T.Notice - .12)
        Snap(TEXT("03-Block"));
    else if (M.Pop > .91 && M.Pop < .98)
        Snap(TEXT("04-Signature"));
    else if (M.Phase != EPlay::Inbound)
        for (auto &P : M.ActiveAthletes())
            if (P.Hot) Snap(TEXT("05-Rail"));
}
FCourtGlyphs ACourtHUD::TeamGlyphs(int Team,int* Athlete) const
{
    if (Athlete) *Athlete=!Seats.Enabled && !Auto && M.IsPlayer(M.Selected) && M.TeamOf(M.Selected)==Team ? M.Selected : INDEX_NONE;
    // Shared meters follow the carrier, then the last active teammate.
    int Device=INDEX_NONE;
    for (int I:M.TeamPlayers(Team))
    {
        const int D=CourtDriver(I);
        if (D<0) continue;
        if (I==M.Owner || Device<0 || D==Seats.MenuDevice)
        {
            Device=D;
            if (Athlete) *Athlete=I;
            if (I==M.Owner) break;
        }
    }
    if (Device>=0) return FCourtGlyphs::ForDevice(Device);
    const auto Active=ActiveGlyphs();
    return Auto && !Active.IsPad() ? FCourtGlyphs{ECourtFamily::Xbox} : Active;
}

void ACourtHUD::DrawHUD()
{
    Super::DrawHUD();
#if WITH_EDITOR
    if (M.Harness && (FParse::Param(FCommandLine::Get(),TEXT("HandsProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("TakeoffRippleProof")))) return;
#endif
    if (!Canvas || !Cam || (Showcase && (ReviewIndex == 3 || ReviewIndex == 5)))
        return;
    if (Front==EFront::Game && (Seats.Enabled || IsExhibition()) && M.Phase==EPlay::Final && !HoldingScore() && ResultFaces.Num()==M.PlayerCount())
    {
        DrawResults();
        return;
    }
    float S = Canvas->SizeX / 1600.f, W = 1600, H = Canvas->SizeY / S;
#if WITH_EDITOR
    if ((M.Harness && CourtView.IsBehindPlay()) || TraceCamera) MeasureCamera();
#endif
    const V2 BB = V2(Project(VisualBall * 100)) / S;
    const V2 DunkBody = M.Phase==EPlay::Dunk ?
        V2(Project(FVector(M.A[M.Owner].P,M.Height(M.Owner)+1.25)*100))/S : V2(-500,-500);
    bool ProtectBall = false;
    // Leave a small opening in the overlay for the actual projected ball.
    auto Box = [&](float x, float y, float w, float h, FColor C, float Alpha = 1) {
        auto Fill = [&](float X, float Y, float Width, float Height) {
            if (Width<=0 || Height<=0) return;
            // Preserve the airborne silhouette under a corner card's backing.
            if (ProtectBall && DunkBody.X+52>X && DunkBody.X-52<X+Width &&
                DunkBody.Y+80>Y && DunkBody.Y-80<Y+Height)
            {
                float Left=FMath::Max(X,float(DunkBody.X)-52), Right=FMath::Min(X+Width,float(DunkBody.X)+52);
                float Top=FMath::Max(Y,float(DunkBody.Y)-80), Bottom=FMath::Min(Y+Height,float(DunkBody.Y)+80);
                DrawRect(Ink(C,Alpha),X*S,Y*S,(Left-X)*S,Height*S);
                DrawRect(Ink(C,Alpha),Right*S,Y*S,(X+Width-Right)*S,Height*S);
                DrawRect(Ink(C,Alpha),Left*S,Y*S,(Right-Left)*S,(Top-Y)*S);
                DrawRect(Ink(C,Alpha),Left*S,Bottom*S,(Right-Left)*S,(Y+Height-Bottom)*S);
                DrawRect(Ink(C,Alpha*.35f),Left*S,Top*S,(Right-Left)*S,(Bottom-Top)*S);
                return;
            }
            DrawRect(Ink(C, Alpha), X*S, Y*S, Width*S, Height*S);
        };
        if (!ProtectBall || BB.X+20 <= x || BB.X-20 >= x+w || BB.Y+20 <= y || BB.Y-20 >= y+h)
            return Fill(x,y,w,h);
        float Left = FMath::Max(x,float(BB.X)-20), Right = FMath::Min(x+w,float(BB.X)+20);
        Fill(x,y,Left-x,h);
        Fill(Right,y,x+w-Right,h);
        Fill(Left,y,Right-Left,BB.Y-20-y);
        Fill(Left,BB.Y+20,Right-Left,y+h-BB.Y-20);
    };
    const auto Glyphs=ActiveGlyphs();
    auto Text = [&](FString Str, float x, float y, float h, FColor C = White, float Alpha = 1) {
        if (ProtectBall && FMath::Abs(BB.Y-y)<20+h*.42 && FMath::Abs(BB.X-x)<20+h*Str.Len()*.23)
            Alpha *= .52f;
        FSlateFontInfo Face = FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(8.f, h * S * .56f));
        Face.FontObject = GEngine->GetLargeFont();
        FCourtPromptItem Label(V2(x * S, y * S), FText::FromString(Str), Face, Ink(C, Alpha));
        Label.bCentreX = Label.bCentreY = true;
        Label.Paint(Canvas);
    };
    const StealPulse::FCanvasLines CanvasLines(M);
    auto Line = [&](V2 A, V2 B, FColor C, float Weight, float Alpha = 1) {
        if (ProtectBall && FMath::Abs(BB.Y-(A.Y+B.Y)*.5)<28 && V2::Distance((A+B)*.5,BB)<21+Weight*.5) return;
        CanvasLines.Draw([&] { DrawLine(A.X * S, A.Y * S, B.X * S, B.Y * S, Ink(C, Alpha), Weight * S); });
    };
    auto Ring = [&](V2 At, double Rad, FColor C, float Weight, double Ratio = 1, int N = 36, float Alpha = 1) {
        auto Pt = [&](int J) {
            double Angle = J * 2 * PI / N;
            return At + V2(cos(Angle), Ratio * sin(Angle)) * Rad;
        };
        for (int j = 0; j < N; j++)
            Line(Pt(j), Pt(j + 1), C, Weight, Alpha);
    };
    auto Screen = [&](FVector P) { return V2(Project(P)) / S; };
    auto Where = [&](V2 P, double Z) { return Screen(FVector(P, Z) * 100); };
    auto &T = M.T;
    const FColor Dim = Hex(TEXT("33415E")), Mint = Hex(TEXT("D8FF3E")), Alert = Hex(TEXT("FF3355")),
                 HomeInk = RingTheme.TeamPalette(0), AwayInk = RingTheme.TeamPalette(1), Slate = Hex(TEXT("8FA3BF"));
    auto Logo = [&](float X,float Y,float Width) {
        if (BrandLogo) DrawTexture(BrandLogo,(X-Width*.5f)*S,Y*S,Width*S,
                                  Width*S*BrandLogo->GetSizeY()/BrandLogo->GetSizeX(),0,0,1,1);
    };
    auto DrawGuide=[&](int Control)
    {
        const auto& Layout=FCourtBindings::Get(M.TeamSize);
        Box(0,0,W,H,Navy,.65f);
        Box(200,100,1200,700,Navy,.97f);
        Box(200,100,1200,5,Gold);
        const bool Advanced=ControlsPage.Advanced;
        Text(HomeControls ? TEXT("MAIN MENU") : TEXT("PAUSED"),337,157,25,Slate);
        Text(TEXT("CONTROLS"),665,168,32,Advanced ? Slate : Gold);
        Text(TEXT("ADVANCED"),935,168,32,Advanced ? Gold : Slate);
        Text(Advanced ? TEXT("2 / 2") : TEXT("1 / 2"),1263,157,25,Slate);
        Box(248,207,1104,2,Slate,.45f);
        Box(Advanced ? 830 : 560,203,210,6,Gold);
        auto Cell=[&](const FString& Value,float X,float Y,float Width,bool Button,float PointSize=0.f)
        {
            const float Size=PointSize>0 ? PointSize : (Button ? 26.f : 28.f);
            auto Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(8.f,Size*S*.56f));
            Font.FontObject=GEngine->GetLargeFont();
            FCourtPromptItem Item(V2(X*S,Y*S),FText::FromString(Value),Font,Ink(Button ? Gold : White,1));
            Item.bCentreX=Button;
            Item.bCentreY=true;
            Item.Scale.X=FMath::Min(1.,Width*S/FMath::Max(1.,double(Item.GetTextSize(1).X)));
            Item.Paint(Canvas);
        };
        Text(TEXT("<    LEFT / RIGHT    >"),800,130,18,White);
        if (Advanced)
        {
            const auto Tips=FControlsGuide::AdvancedTips(Layout,Glyphs);
            const float Step=540.f/Tips.Num();
            for (int N=0;N<Tips.Num();++N)
            {
                const float Y=234+(N+.5f)*Step;
                if (N) Box(248,234+N*Step,1104,1,Slate,.32f);
                Cell(Tips[N].Title,382,Y,252,true,25);
                Cell(Tips[N].Sentence,536,Y,810,false,23);
            }
            return;
        }
        const FControlsGuide Guide(Layout,Glyphs,M.IsPlayer(Control) ? M.SigSlots(Control) : SigMoves::FSlots{});
        Box(799,234,2,444,Slate,.4f);
        auto Column=[&](float X,const TCHAR* Title,const FControlsGuide::FColumn& Rows)
        {
            Text(Title,X+248,249,31,Mint);
            for (int N=0;N<Rows.Num();++N)
            {
                const float Y=307+N*50;
                Box(X,Y-19,170,38,Dim,.85f);
                Cell(Rows[N].Button,X+85,Y,154,true);
                Cell(Rows[N].Action,X+198,Y,296,false);
            }
        };
        Column(248,TEXT("OFFENSE"),Guide.Offense);
        Column(858,TEXT("DEFENSE"),Guide.Defense);
        Box(248,707,1104,2,Slate,.45f);
        Text(TEXT("MENU"),629,752,26,Mint);
        Box(714,733,170,38,Dim,.85f);
        Cell(Guide.Pause.Button,799,752,154,true);
        Cell(Guide.Pause.Action,912,752,220,false);
        return;
    };
    if (Front!=EFront::Game && Front!=EFront::Draft)
    {
        if (!HomeCast.Scene) Box(0,0,W,H,Hex(TEXT("0B111C")));
        const bool Press=Front==EFront::Press;
        const bool ShowingWalk=Press && Reveal && Reveal->Walk;
        UTexture* Backdrop=ShowingWalk ? static_cast<UTexture*>(Reveal->Walk.Get()) : TitleBackground.Get();
        if (Backdrop && !HomeCast.Scene)
        {
            const float Push=Press && !ReducedMotion ? .018f*(1-FMath::Exp(-FMath::Max(0.f,WalkClock-3)/15)) : 0;
            const float Aspect=ShowingWalk ? 16.f/9 : float(TitleBackground->GetSizeX())/FMath::Max(1,TitleBackground->GetSizeY());
            const float BW=FMath::Max(W,H*Aspect)*(1+Push), BH=BW/Aspect;
            DrawTexture(Backdrop,(W-BW)*S*.5f,(H-BH)*S*.5f,BW*S,BH*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        }
        if (Press)
        {
            if (WalkClock<.45f) Box(0,0,W,H,FColor::Black,1-WalkClock/.45f);
            if (WalkClock>3 && !ReducedMotion)
                for (int I=0; I<34; ++I)
                {
                    const float DustTime=WalkClock-3, X=480+((I*271)%1090)+7*FMath::Sin(DustTime*.45f+I);
                    const float Drift=FMath::Fmod(DustTime*.05f+I*.618f,1.f);
                    const float Y=H*(.73f-X*.00044f+.28f*(.5f-Drift));
                    Box(X,Y,1.8f,1.8f,White,.46f*FMath::Sin(PI*Drift)*FMath::Min(1.f,DustTime));
                }
            return;
        }
        if (Front==EFront::Home)
        {
            if (HomeControls) DrawGuide(0);
            return;
        }
        Box(0,0,W,H,Navy,Front==EFront::Display ? .44f : .83f);
        if (Front==EFront::Display) return;
        Logo(800,28,204);
        const auto& Cards=DraftLayout();
        auto DraftRole=[&](int Pick)
        {
            const auto* Row=Heroes[Pick].Row;
            return Row ? Row->Archetype.ToString().ToUpper() : FString();
        };
        if (Front==EFront::Controllers)
        {
            Text(TEXT("CONTROLLER SELECT"),800,144,45);
            const float Columns[]={316,800,1284};
            const FColor Accents[]={HomeInk,Gold,AwayInk};
            const TCHAR* Captions[]={TEXT("HOME"),TEXT("SPECTATE"),TEXT("AWAY")};
            for (int I=0; I<3; ++I)
            {
                Box(Columns[I]-220,206,440,474,Navy,.95f);
                Box(Columns[I]-220,206,440,5,Accents[I]);
                Text(Captions[I],Columns[I],250,29,Accents[I]);
                if (I==1) continue;
                Ring({Columns[I]-91,250},9,Accents[I],4,1,RingTheme.SideSegments(I/2));
                const int First=M.First(I/2);
                for (int K=0; K<M.TeamSize; ++K)
                {
                    const float Y=Cards.SeatTop+K*Cards.SeatStep;
                    const int Pick=Picks[First+K];
                    Text(DraftRole(Pick),Columns[I],Y-42,19,Slate);
                    if (Seats.DeviceAt(First+K)<0) Text(TEXT("CPU"),Columns[I],Y+18,30,Slate);
                }
            }
            int Middle=0;
            for (int D=0; D<5; ++D)
            {
                if (!Seats.Devices[D].Connected) continue;
                const int Seat=Seats.Seat(D);
                const float X=Columns[Seat<0 ? 1 : Seat/M.TeamSize*2];
                const float Y=Seat<0 ? 320+Middle++*75 : Cards.SeatTop+18+(Seat%M.TeamSize)*Cards.SeatStep;
                const FString Number=DeviceLabel(D);
                const FColor Hue=Seat<0 ? Slate : RingTheme.TeamPalette(M.TeamOf(Seat));
                Box(X-150,Y-29,300,58,Dim,.85f);
                Box(X-150,Y-29,5,58,Hue);
                Text(Number,X-107,Y,26,Hue);
                if (D==0)
                {
                    Box(X-63,Y-14,50,28,Hue);
                    for (int R=0; R<3; ++R)
                        for (int C=0; C<6; ++C) Box(X-59+C*7,Y-10+R*6,5,4,Navy);
                    Box(X-52,Y+8,28,3,Navy);
                }
                else
                {
                    Box(X-60,Y-12,44,23,Hue);
                    for (int K : {-1,1}) Line({X-38+K*16,Y-6},{X-38+K*22,Y+16},Hue,13);
                    Box(X-55,Y-2,12,4,Navy);
                    Box(X-51,Y-6,4,12,Navy);
                    Box(X-32,Y,5,5,Navy);
                    Box(X-26,Y-6,5,5,Navy);
                }
                Text(D ? FString::Printf(TEXT("PAD %d"),D) : FString(TEXT("KEYBOARD")),X+63,Y,22);
            }
            FString Caption=Watching() ? TEXT("WATCH") : TEXT("QUICK PLAY");
            Caption+=Cards.FormatSuffix;
            if (Watching()) Caption+=TEXT("    /    CPU vs CPU");
            Text(Caption,800,723,32,Gold);
            Text(Watching()?TEXT("LEFT   JOIN HOME       RIGHT   JOIN AWAY       CENTER   SPECTATE"):
                 TEXT("LEFT / RIGHT   CHANGE TEAM       CENTER   SPECTATE       SOLO   FOLLOW THE BALL"),800,783,22);
            Text(Glyphs.Prompt(TEXT("ENTER / {A}   CHOOSE ATHLETES       ESC / {B}   BACK")),800,829,22,Slate);
            return;
        }
        if (Front==EFront::CourtSelect)
        {
            Text(TEXT("CHOOSE COURT"),800,130,42);
            Box(412,180,776,440,Navy);
            if (CourtPreviews[Venue]) DrawTexture(CourtPreviews[Venue],416*S,184*S,768*S,432*S,0,0,1,1);
            Text(TEXT("<"),342,391,49,Gold);
            Text(TEXT(">"),1258,391,49,Gold);
            Text(CourtNames[Venue],800,662,42,Gold);
            for (int I=0; I<M.PlayerCount(); ++I)
            {
                const int J=Picks[I];
                const float X=Cards.CourtLeft+I*Cards.CourtStep;
                Box(X,715,Cards.CourtWidth,75,Navy);
                Box(X,715,5,75,RingTheme.TeamPalette(M.TeamOf(I)));
                if (FacePool[J]) DrawTexture(FacePool[J],(X+12)*S,717*S,70*S,70*S,30.f/310,0,250.f/310,1);
                Text(HeroUI::DisplayName(*Heroes[J].Row),X+Cards.NameOffset,739,Cards.NameSize,RingTheme.TeamPalette(M.TeamOf(I)));
                Text(DraftRole(J),X+Cards.NameOffset,768,18,Slate);
            }
            Text(Glyphs.Prompt(TEXT("LEFT / RIGHT   COURT       ENTER / {A}   TIP OFF       ESC / {B}   BACK")),800,844,23);
            return;
        }
        if (Front==EFront::Loading)
        {
            Text(CourtNames[Venue],800,H*.27f,47,Gold);
            auto Names=[&](int SideIndex)
            {
                TArray<FString> TeamNames;
                for (int K=0; K<M.TeamSize; ++K)
                    TeamNames.Add(HeroUI::DisplayName(*Heroes[Picks[M.First(SideIndex)+K]].Row));
                return FString::Join(TeamNames,TEXT(" + "));
            };
            for (int Team:{0,1})
            {
                const float X=800+(Team ? Cards.LoadingOffset : -Cards.LoadingOffset);
                Text(Team ? TEXT("AWAY") : TEXT("HOME"),X,H*.33f,22,RingTheme.TeamPalette(Team));
                Ring({X-52,H*.33f},7,RingTheme.TeamPalette(Team),4,1,RingTheme.SideSegments(Team));
            }
            Text(Names(0),800-Cards.LoadingOffset,H*.38f,Cards.LoadingSize,HomeInk);
            Text(TEXT("VS"),800,H*.38f,22,Slate);
            Text(Names(1),800+Cards.LoadingOffset,H*.38f,Cards.LoadingSize,AwayInk);
            const auto& Tips=FLoadingTips::For(GetWorld()->GetGameInstance());
            Box(210,H*.53f,1180,H*.30f,Navy,.84f);
            Text(Tips.Heading,800,H*.60f,30,Gold);
            Tips.Draw(Canvas,Glyphs);
            Text(Glyphs.IsPad() ? Glyphs.Prompt(TEXT("{Y}   NEXT TIP       {A}   TIP OFF       {B}   BACK")) : TEXT("Q   NEXT TIP       ENTER   TIP OFF       ESC   BACK"),
                 800,H*.89f,20,Slate);
            Text(TEXT("LOADING"),800,H*.95f,17);
            return;
        }
        Text(TEXT("CIRCUIT 1 \u00B7 RIMBREAKERS"),800,H*.26f,43);
        const float Step=1260.f/FMath::Max(1,Arenas.Num()-1);
        for (int I=0; I<Arenas.Num(); ++I)
        {
            V2 Pt(Arenas.Num()==1 ? 800 : 170+Step*I,H*.52+(I%2 ? 44 : -44));
            if (I) Line(Pt-V2(Step,I%2 ? 88 : -88),Pt,Dim,5);
            Ring(Pt,17,I==Venue ? Gold : Slate,5,1,4);
            Text(CourtNames[I],Pt.X,Pt.Y+(I%2 ? 44 : -44),20,I==Venue ? Gold : White);
        }
        Text(Glyphs.IsPad() ? Glyphs.Prompt(TEXT("D-PAD   COURT      {A}   CHOOSE DUO      {B}   BACK")) :
                   TEXT("LEFT / RIGHT   COURT      ENTER   CHOOSE DUO      ESC   BACK"),800,H*.83f,22);
        return;
    }
    const FColor LossColor=Hex(TEXT("FF4D5A"));
    FTrioCues TrioCues;
    // Optional roster still is taken after the match report, outside regulation.
    if (Menu || (M.Harness && Regulation.Finished && !Capture.IsEmpty() &&
                 FParse::Param(FCommandLine::Get(),TEXT("menustill"))))
    {
        if (!Menu && !Saved.Contains(TEXT("Menu")) && !FScreenshotRequest::IsScreenshotRequested())
        {
            FScreenshotRequest::RequestScreenshot(Capture / TEXT("Menu.png"),false,false);
            Saved.Add(TEXT("Menu"));
        }
        DrawHeroDraft();
        return;
    }

    ++HudFrames;
    int CardsDrawn=0;
    bool ScoreDrawn=false;
    ON_SCOPE_EXIT { if(CardsDrawn!=M.PlayerCount() || !ScoreDrawn) ++HudSwaps; };
    int Home = M.Human >= 0 ? M.Human : 0;
    int Control = M.Human >= 0 ? M.Selected : (M.Team == Home ? M.Owner : 0);
    if (M.LocalTeams)
    {
        for (int I=0; I<M.PlayerCount(); ++I)
            if (CourtDriver(I)>=0) { Control=I; break; }
        if (CourtDriver(M.Owner)>=0) Control=M.Owner;
    }
    auto TeamColor = [&](int I) { return RingTheme.TeamPalette(M.TeamOf(I)); };
    auto Plate = [&](V2 At, float Width, float Height, FColor C = Navy) {
        Box(At.X - Width / 2, At.Y - Height / 2, Width, Height, C, .94f);
    };

    // Do not stack the possession trail, impact burst and skill dots on a contested catch.
    bool TightCatch = false;
    for (int J=0; J<M.PlayerCount(); ++J)
        if (J != M.Owner && V2::Distance(Where(M.A[J].P,.12),Where(M.A[M.Owner].P,.12)) < 135)
            TightCatch = true;
    // Leave the contact silhouette clear through hit-stop and the first
    // hand-width of separation. The ball itself carries the impact squash.
    const bool AtPalm=M.Swat.Active(M) && M.Elapsed<.065f;
    const bool Spilled=M.Phase==EPlay::Loose && !M.LooseMove.IsNone();
    if (Spilled)
    {
        // Mark the live ball separately from the projected floor target.
        const V2 Start=Screen(M.A[M.Last].LastFumble.Release*100);
        const V2 ToBall=BB-Start;
        if (ToBall.Size()>22)
        {
            const V2 End=BB-ToBall.GetSafeNormal()*16;
            Line(Start,End,Navy,7);
            Line(Start,End,LossColor,3);
        }
        Ring(BB,15,Navy,7);
        Ring(BB,15,LossColor,3);
    }
    else if (PossessionFlash > 0 && !TightCatch && !M.StopLeft && !AtPalm)
    {
        for (int J = 1; J < BallTrail.Num(); ++J)
            Line(Screen(BallTrail[J - 1] * 100), Screen(BallTrail[J] * 100), TeamColor(M.Owner), J * 1.8f);
        Ring(BB, 15 + PossessionFlash * 32, Navy, 9);
        Ring(BB, 15 + PossessionFlash * 32, TeamColor(M.Owner), 5);
    }
    // The four-tick white sight belongs exclusively to a pass receiver.
    const bool Landing=M.Phase==EPlay::Loose ||
        (M.Phase==EPlay::Dunk && M.Sky && M.Duration-M.Elapsed<=T.LandingCue);
    if (Landing || M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk)
    {
        // Chalk rebound landing cue on the floor. The receiver sight uses
        // outward ticks and the rebound mark has only short inward ticks.
        const V2 Spot=Landing ? M.Goal : M.ReboundSpot;
        const double RadiusM=RingTheme.DiameterCm*.01*102/256;
        auto FloorPoint=[&](int K,double Scale=1.)
        {
            return Where(Spot+V2(RadiusM*Scale,0).GetRotated(K*10.),.08);
        };
        bool Covered=false;
        for (int I:M.Players())
            Covered |= V2::Distance(M.A[I].P,Spot)<2*RadiusM;
        for (int K=0;!Covered && K<36;++K)
        {
            Line(FloorPoint(K),FloorPoint(K+1),White,2,.68f);
            if (K%9==0) Line(FloorPoint(K),FloorPoint(K,.77),White,3,.8f);
        }
    }
    auto GapToBall=[&](int I) {return V2::Distance(M.A[I].P,M.A[M.Owner].P);};
    const int Closest = M.NearestOpponent(M.Owner);
    const float Reach=M.Wide(M.Owner)?T.RepeatPokeRangeM:T.StealRange;
    bool Defending=!Auto && (M.LocalTeams ? M.Team!=M.TeamOf(Control) : M.Team!=Home);
    bool CanPoke=Defending && M.Window(M.Owner) && M.A[Control].Free() &&
        GapToBall(Control)<=Reach && M.Facing(M.A[Control],M.A[M.Owner].P) &&
        (M.Phase==EPlay::Tell?M.Window(M.Owner,T.Poke):M.Wide(M.Owner)?
         M.A[M.Owner].CrossAge+T.Poke<=M.MoveTiming(M.A[M.Owner].MoveClip).RepeatExposureSEnd:M.A[M.Owner].Exposed>=T.Poke);
    bool Switch=Defending && !CanPoke && Control!=Closest && GapToBall(Control)>Reach &&
                GapToBall(Closest)<=T.HandRange;
    const auto DefenderKeys=CourtDriver(Control)>=0 ? FCourtGlyphs::ForDevice(CourtDriver(Control)) : Glyphs;
    const FString DefenseHint=CanPoke ? (DefenderKeys.IsPad()?DefenderKeys.Prompt(TEXT("{X}  POKE NOW")):TEXT("SPACE  POKE NOW")) :
        Switch ? (DefenderKeys.IsPad()?DefenderKeys.Prompt(TEXT("{A}  SWITCH")):TEXT("E  SWITCH")) :
        GapToBall(Control)<=T.HandRange ? (DefenderKeys.IsPad()?DefenderKeys.Prompt(TEXT("{LT}  STANCE")):TEXT("CTRL  STANCE")) : TEXT("CLOSE OUT");
    const bool Warning=M.Phase==EPlay::Tell;
    const bool ShowGrade=TopGrade.Alpha(Age)>0 && M.Phase!=EPlay::Final && !Splash.Active();
    const bool CompactClock=(CourtView.IsBehindPlay() || Warning || ShowGrade) && M.Time<=10;
    const float WarnX=CompactClock ? CourtFeedback::WarningX : 800.f;
    if (Warning && M.TeamSize!=3)
    {
        V2 At = Where(M.Origin, .12);
        V2 End = Where(M.Goal, T.RimHeight);
        for (int N = 0; N < 24; N += 2)
        {
            auto ArcPoint = [&](float U) {
                return FMath::Lerp(BB, End, U) - V2(0, 100 * FMath::Sin(PI * U));
            };
            Line(ArcPoint(N / 24.f), ArcPoint((N + 1) / 24.f), ReadyTint[M.Owner], 4);
        }
        Ring(At, 100, Navy, 9, .57);
        Ring(At, 100, Gold, 4, .57);
        Ring(At, 100 * (1 - M.Elapsed / M.Duration), White, 7, .57);
    }
    // The scoring team has already flipped during the net and bounce.
    const double IronDistance = FMath::Min(
        FVector::Dist(VisualBall, FVector(M.Rim(0), T.RimHeight)),
        FVector::Dist(VisualBall, FVector(M.Rim(1), T.RimHeight)));
    const bool FallingThrough = M.Phase == EPlay::Inbound && M.Resetting && M.ScoredReset && !M.Elapsed;
    bool ShowingShotGlow=false;
    const float Halo = (FallingThrough || AtPalm) ? 0.f : FMath::SmoothStep(.68, 1.65, IronDistance);
    auto InPaint = [&](V2 Point) {
        return FMath::Min(V2::Distance(Point,M.Rim(0)), V2::Distance(Point,M.Rim(1))) < 3.5;
    };
    if (M.After > 0 && Halo > .5f && !TightCatch && !M.StopLeft)
    {
        V2 Start = Where(M.Ghost, 1.45);
        for (int J = 1; J <= 8; J++)
            Ring(FMath::Lerp(Start, BB, J / 9.), J + 4, M.Ultimate ? Gold : RingTheme.TeamPalette(M.Team), 3);
    }
    TArray<FBox2D> Occupied;
    auto Reserve = [&](V2 At, V2 Half) { Occupied.Add(FBox2D(At - Half, At + Half)); };
    Reserve(BB, V2(27, 27));
    if (Warning)
        Reserve({WarnX,CourtFeedback::WarningY},{CourtFeedback::Width/2,CourtFeedback::Height/2});
    if (CompactClock) Reserve({CourtFeedback::ClockX,CourtFeedback::ClockY},{100,100});
    else if ((M.Time<=10) || HoldingScore()) Reserve({800,205},{132,108});
    const FChipLayout Chips(RingTheme,M.TeamSize);
    auto StripAt=[&](int I) {
        const int Team=M.TeamOf(I);
        const V2 Corner=Chips.Corner(Team,I-M.First(Team));
        return FBox2D(Corner/1.2,V2(Corner.X+Chips.Width,Chips.Bottom())/1.2);
    };
    const float ChipBottom=StripAt(M.First(0)).Max.Y;
    const bool ShowShotLine=ShotDebug && M.IsPlayer(ShotActor) && Age>=ShotAt && Age-ShotAt<2.5f &&
        M.Phase!=EPlay::Final && !M.Paused && !Splash.Active();
    if (ShowShotLine)
    {
        const int ShotSide=M.TeamOf(ShotActor);
        const float Width=FMath::Clamp(ShotLine.Len()*9.f+36.f,320.f,646.f);
        const float X=ShotSide ? W-22-Width : 22.f;
        const float Y=ChipBottom+42;
        const float Opacity=1-FMath::SmoothStep(2.3f,2.5f,Age-ShotAt);
        Box(X,Y,Width,34,Navy,.93f*Opacity);
        Box(ShotSide ? X+Width-5 : X,Y,5,34,RingTheme.TeamPalette(ShotSide),Opacity);
        Text(ShotLine,X+Width*.5f,Y+17,FMath::Min(19.f,(Width-26)*2.1f/ShotLine.Len()),White,Opacity);
        Reserve({X+Width*.5f,Y+17},{Width*.5f,17});
    }
    const float EdgeTop=ChipBottom+33;
    const V2 BannerAt(BB.X>800 ? 264 : 1336,ChipBottom+53+(ShowShotLine ? 64 : 0));
    const bool ShowUltimate = M.Pop>0 && M.SuperPop;
    const bool StopComic=M.TeamSize==3 && ActionBanners.StopAlpha(Age)>0;
    const bool Comic=M.TeamSize==3 && ActionBanners.Active.Defensive() ? StopComic :
        ActionBanners.Active.Kind!=EActionBanner::None && BannerNow()-ActionBanners.Active.Started<2.2f;
    // The comic slot owns credited steals, including same-step Ultimate replacements.
    const bool StealComic=M.TeamSize==3 && (M.Message=="STEAL" || M.Message=="RUSH STEAL");
    const FString NoticeText=M.Notice>0 && !StealComic ? FCourtRead::Notice(M.Message,
        M.SuperPop ? M.Banner : FString(),Comic) : FString();
    const bool ShowNotice=!NoticeText.IsEmpty();
    if (ShowUltimate)
        Reserve({BB.X>800 ? 290. : 1310.,H-107.},{250,50});
    else if (ShowNotice)
        Reserve(BannerAt,{204,38});
    auto Controlled=[&](int I) { return Seats.Enabled ? CourtDriver(I)>=0 : !Auto && I==M.Selected; };
    const FBox2D FloorArea(V2(40,EdgeTop),V2(W-40,H-40));
    {
        FTrioCues::FFrame Frame;
        Frame.Intent=M.LocalTeams && M.IsPlayer(M.Owner) ? M.Script[M.Owner] : Intent;
        Frame.FloorArea=FloorArea;
        Frame.Score=FBox2D(V2(497,28),V2(1103,101));
        Frame.Occupied=&Occupied;
        for (int I:M.Players())
        {
            Frame.Controlled[I]=Controlled(I);
            Frame.Feet[I]=Where(M.A[I].P,.12);
            Frame.Strip[I]=StripAt(I);
        }
        TrioCues=FTrioCues::Layout(M,Frame);
    }
    auto CrownAt=[&](int I)
    {
        V2 Pixel;
        const auto* Body=Players[I].Get();
        const FVector Head=Body && Body->DoesSocketExist(TEXT("head")) ?
            Body->GetSocketLocation(TEXT("head"))+FVector(0,0,28*Body->GetComponentScale().X) : FVector(M.A[I].P,M.Height(I))*100+FVector(0,0,M.Data[I].HeightInches*2.54);
        if (!PlayerOwner->ProjectWorldLocationToScreen(Head,Pixel))
        {
            const FVector Delta=Head-Cam->GetActorLocation();
            Pixel={Canvas->SizeX*.5+(Delta|Cam->GetActorRightVector()),Canvas->SizeY*1.5};
        }
        return Pixel*(1920./Canvas->SizeX);
    };
    const bool Rail=CourtView.IsBehindPlay();
    const int ContainedBy=M.ContainingDefender(M.Owner);
    const auto Reads=TrioSkills::LeftMargin(M);
    bool Carried = M.Phase == EPlay::Carry || M.Phase == EPlay::Tell || M.Phase == EPlay::Dunk;
    for (int I = 0; I<M.PlayerCount(); I++)
    {
        auto &P = M.A[I];
        V2 Feet = Where(P.P, .12), Top = Where(P.P, M.Height(I) + 2.18);
        const FColor C=RingTheme.TeamPalette(M.TeamOf(I));
        // Only local control arrows project off-screen athletes, in the marker pass below.
        if (!FloorArea.IsInsideOrOn(Feet)) continue;
        if (Reads.Mask & (1<<I))
        {
            const V2 Predicted=Where(Reads.Projected[I],.08);
            Ring(Predicted,25,Navy,6,.5);
            Ring(Predicted,25,Mint,3,.5);
        }
        if (I==ContainedBy && M.IsLockedDown(I) && Controlled(I))
        {
            const V2 Spot=Where(M.LockdownSpot(I),.08);
            Ring(Spot,17,Navy,6,.5);
            Ring(Spot,17,C,3,.5);
        }
        Reserve(Feet, V2(49, 25));
        Reserve((Feet + Top) * .5, V2(35, FMath::Abs(Feet.Y - Top.Y) * .5));
        const double Radius = FMath::Clamp(V2::Distance(Feet, Top) * .20, 20., 41.);
        const bool PaintTraffic = InPaint(P.P);
        bool Crowded=false;
        for (int J=0; J<M.PlayerCount(); ++J)
            Crowded |= I!=J && V2::Distance(Feet,Where(M.A[J].P,.12))<Radius*2+20;
        const bool Traffic = Crowded || PaintTraffic;
        if (Impact[I] > 0 && !P.Down && !TightCatch && !M.StopLeft && !(Traffic && P.Sealed))
        {
            const V2 Center = P.Sealed ? Feet : BB;
            for (int J = 0; J < 8; ++J)
            {
                V2 Ray = V2(1, 0).GetRotated(45 * J);
                Line(Center + Ray * (56 - 110 * Impact[I]), Center + Ray * 58, Gold, 26 * Impact[I]);
            }
        }
    }
    bool HaloActive=false;
    // The ball can remain visible above the floor safe area after the shooter leaves it.
    // Keep the athlete overlays in the culled pass and project the halo independently.
    for (int I:M.Players())
    {
        const auto& P=M.A[I];
        // A step-back keeps advancing its pose after the release input is final.
        const auto Cue=P.ShotCue();
        const float Since=Age-ShotAt;
        const bool Feedback=I==ShotActor && Since>=0 && Since<.18f && Controlled(I) &&
            ReleaseBand!=FShotGrade::EBand::Untimed;
        if ((Cue!=EShotCue::None && P.LayButton<0) || Feedback)
        {
            HaloActive=true;
            const bool Layup=Cue==EShotCue::Layup;
            const V2 Center=BB;
            if (!Ball || !Cam || BB.X<0 || BB.Y<0 || BB.X>=W || BB.Y>=H) continue;
            const V2 HaloOrigin=BB*S;
            const V2 EdgePixel=V2(Project(VisualBall*100+Cam->GetActorRightVector()*Ball->Bounds.BoxExtent.X));
            const double ProjectedBall=V2::Distance(HaloOrigin,EdgePixel);
            if (!FMath::IsFinite(ProjectedBall) || ProjectedBall<=0) continue;
            const double BallPixels=ShotHaloSize.Read(I,CourtView.IsBehindPlay(),ProjectedBall);
            const double ReachPixels=ShotMeter::Reach(BallPixels);
            const double Outer=(BallPixels+ReachPixels)/S;
            Reserve(Center,V2(Outer,Outer));
            const float MeterTime=Layup ? P.LayElapsed : P.Hold;
            const auto LiveGrade=Feedback ? ShotOpenness::FWindows{} : ShotOpenness::LiveWindows(M,I);
            const auto Glow=Feedback ? ShotMeter::ReleaseGlow(ReleaseBand) :
                ShotMeter::HoldGlow(LiveGrade,MeterTime);
            const FColor GradeInk=ShotMeter::Ink(Glow);
#if WITH_EDITOR
            if (M.Harness && FParse::Param(FCommandLine::Get(),TEXT("MeterProof")))
            {
                const TCHAR* GlowCamera=CourtView.IsBehindPlay()?TEXT("BehindPlay"):TEXT("Broadcast");
                const TCHAR* GlowName=Glow==ShotMeter::EGlow::Green ? TEXT("GREEN") :
                    Glow==ShotMeter::EGlow::Yellow ? TEXT("YELLOW") : TEXT("RED");
                if (Feedback)
                    COURT_REPORT(TEXT("METER FLASH seed=%d frame=%d grade=%s rgb=%d,%d,%d camera=%s x=%.2f y=%.2f radius=%.2f fade=%.2f ball=%.2f"),
                        Seed,Regulation.Frame,GlowName,int(GradeInk.R),int(GradeInk.G),int(GradeInk.B),
                        GlowCamera,HaloOrigin.X,HaloOrigin.Y,BallPixels,ReachPixels,ProjectedBall);
                else if (FParse::Param(FCommandLine::Get(),TEXT("MeterProofHold")))
                    COURT_REPORT(TEXT("METER GLOW seed=%d frame=%d hold=%.6f grade=%s radius=%.2f fade=%.2f camera=%s x=%.2f y=%.2f target=%.6f green=%.6f good=%.6f ball=%.2f"),
                        Seed,Regulation.Frame,MeterTime,GlowName,BallPixels,ReachPixels,
                        GlowCamera,HaloOrigin.X,HaloOrigin.Y,LiveGrade.TargetS,LiveGrade.GreenS,LiveGrade.GoodS,ProjectedBall);
            }
#endif
            const float Peak=Feedback ? .70f*(1-FMath::SmoothStep(.09f,.18f,Since)) : .65f;
            ShowingShotGlow=true;
            DrawShotHalo(Canvas,HaloOrigin,BallPixels,ReachPixels,GradeInk,Peak);
            if (Feedback) continue;
            if (M.RejectTime && I == Control && FloorArea.IsInsideOrOn(Where(P.P,.12)))
            {
                V2 Below = Center + V2(0, 110);
                Reserve(Below, V2(88, 16));
                Plate(Below, 176, 32);
                Text(M.Reason, Below.X, Below.Y, 21, Gold);
            }
        }
    }
    if (!HaloActive) ShotHaloSize.Reset();
    if (Carried)
    {
        V2 At = Where(M.A[M.Owner].P, .12);
        if (M.Clock < 4 && V2::Distance(M.A[M.Owner].P,M.Rim(M.Team))>3.5)
            for (int J = 0; J < M.Clock * 15; J++)
            {
                auto Pt = [&](int K) { return At + V2(58 * cos(K * PI / 30), 32 * sin(K * PI / 30)); };
                Line(Pt(J), Pt(J + 1), Alert, 5);
            }
    }
    else
    {
        if (!ShowingShotGlow && Halo > 0)
        {
            Ring(BB,19,Navy,5,1,36,Halo);
            Ring(BB,19,Gold,3,1,36,Halo);
        }
    }
    if (!ShowingShotGlow && M.TickCue > 0 && Halo > .5f)
        Ring(BB, 28 + (T.Flash - M.TickCue) * 90, M.Perfect ? Mint : White, 4);
    // A ground-plane check foreshortens to a few pixels on the far wing.
    // Anchor one constant-size check to the receiver sight, outside the athlete's feet.
    if (TrioCues.Oop && PassReticle.Target==TrioCues.Preview() && M.IsPlayer(PassReticle.Target))
    {
        const V2 Sight=Where(PassReticle.Position,.03);
        if (FloorArea.IsInsideOrOn(Sight))
        {
            const V2 CheckAt=Sight+V2(Sight.X>W-85 ? -39 : 39,-13);
            Ring(CheckAt,8,Navy,17);
            Ring(CheckAt,16,RingTheme.Gold,2);
            Line(CheckAt+V2(-9,0),CheckAt+V2(-3,6),RingTheme.Gold,5);
            Line(CheckAt+V2(-4,6),CheckAt+V2(9,-8),RingTheme.Gold,5);
        }
    }
    // A receiver preview never changes the routed selection.
    for (int D=0;D<FCourtSeats::DeviceCount;++D)
    {
        const int I=Seats.Enabled ? Seats.SelectedFor(D) : D==0 && !Auto ? M.Selected : INDEX_NONE;
        const float Alpha=CompactHUD.Names[D].Read(I,Age,RingTheme);
        if (Alpha<=0 || !M.IsPlayer(I) || M.Phase==EPlay::Final) continue;
        const V2 Feet=Where(M.A[I].P,.12);
        if (!FloorArea.IsInsideOrOn(Feet)) continue;
        const FString Name=HeroUI::DisplayName(M.Data[I]);
        const float Half=Name.Len()*6.f+11;
        const V2 At(FMath::Clamp(Feet.X,Half+6.,W-Half-6.),FMath::Min(Feet.Y+50.*Players[I]->GetComponentScale().X,H-19.));
        Box(At.X-Half,At.Y-13,Half*2,26,Navy,.82f*Alpha);
        Box(At.X-Half,At.Y+11,Half*2,2,RingTheme.TeamPalette(M.TeamOf(I)),Alpha);
        Text(Name,At.X,At.Y,18,White,Alpha);
    }
    ProtectBall = BB.Y < 310;
    if ((ShowUltimate || ShowNotice) && M.Phase != EPlay::Final)
    {
        float X = BannerAt.X;
        float Y = BannerAt.Y;
        if (ShowUltimate)
            NamePop(S, H, BB.X <= 800);
        else
        {
            FColor Trim = ReadyTint[M.Actor];
            for (int K = -25; K <= 25; K++)
                Box(X - 184 - K * .28, Y + K, 368, 1.5, Navy);
            Line({X - 192, Y + 26}, {X + 177, Y + 26}, Trim, 5);
            Text(NoticeText, X, Y, 28, White);
        }
    }
    for (int J = 0; J < 2; J++)
    {
        int Team = J;
        FColor C = TeamColor(M.First(Team));
        if (Team == M.Team)
        {
            float Dock = 530;
            bool Danger = M.Clock < 4;
            Plate(V2(Dock, 64), 66, 72, Danger ? Alert : Navy);
            Box(Dock - 33, 28, 66, 4, C);
            Text(TEXT("BALL"), Dock, 48, 19);
            Text(Danger ? FString::Printf(TEXT("%.1f"), M.Clock)
                        : FString::FromInt(FMath::CeilToInt(M.Clock)),
                 Dock, 77, 34, Danger ? White : Gold);
        }
        int TeamDriver=INDEX_NONE;
        const auto TeamKeys=TeamGlyphs(Team,&TeamDriver);
        const bool HumanTeam=!Auto && M.IsPlayer(TeamDriver);
        for (int K = 0; K < M.TeamSize; K++)
        {
            int I = M.First(Team) + K;
            CompactHUD.Chip(Canvas,RingTheme,M,I,ResultFaces.IsValidIndex(I) ? ResultFaces[I].Get() : Portraits[I].Get(),
                Controlled(I),TrioCues.Highlight(I),HumanTeam,
                CourtDriver(I)>=0 ? FCourtGlyphs::ForDevice(CourtDriver(I)) : TeamKeys,
                Age,Inputs.Blink(Age-Inputs.UltimateAt[I]));
            const auto At=StripAt(I).GetCenter();
            if (Fumbles[I].Remaining>0 || LegChips[I].Alpha>0)
            {
                const bool Loss=Fumbles[I].Remaining>0;
                const float Alpha=Loss ? 1.f : LegChips[I].Alpha;
                const float X=At.X;
                Box(X-60,ChipBottom,120,20,Navy,Alpha);
                Text(Loss ? TEXT("FUMBLE") : TEXT("HEAVY LEGS"),X,ChipBottom+10,15,LossColor,Alpha);
                if (!Loss) for (int K2=0;K2<LegChips[I].Pips;++K2)
                    Box(X-13+10*K2,ChipBottom+20,7,4,LossColor,Alpha);
            }
            ++CardsDrawn;
        }
    }
    // The game clock and scores stay above the world wash.
    if (Splash.Active())
    {
        ProtectBall=false;
        DrawRect(FLinearColor::Black.CopyWithNewOpacity(.36f*Splash.Strength()),0,0,Canvas->SizeX,Canvas->SizeY);
        DrawTexture(LegendVeil,0,0,Canvas->SizeX,Canvas->SizeY,0,0,1,1,
                    FLinearColor(FColor(153,153,153)).CopyWithNewOpacity(Splash.Strength()));
    }
    for (int J = 0; J < 2; J++)
    {
        int Team = J;
        float X = (Team ? 974 : 626)+33.3333f;
        FColor C = TeamColor(M.First(Team));
        Plate(V2(X, 64), 178, 72);
        Box(X - 89, 96, 178, 5, C);
        Text(Team ? TEXT("AWAY") : TEXT("HOME"), X + (J ? 39 : -39), 70, 21, C);
        Ring(V2(X + (J ? 39 : -39), 46), 7, C, 4, 1, RingTheme.SideSegments(Team));
        Text(FString::FromInt(M.Score[Team]), X + (J ? -42 : 42), 64, 52);
    }
    if (!DrawCountdown())
    {
        const int Sec = FMath::Max(0,FMath::CeilToInt(M.Time));
        Plate(V2(833.3333, 64), 166, 72);
        Text((M.OT>1 ? FString::Printf(TEXT("%dOT "), M.OT) : M.OT ? FString(TEXT("OT ")) : FString()) + FString::Printf(TEXT("%d:%02d"), Sec / 60, Sec % 60),
             833.3333, 64, 48, White);
    }
    if (FCompactHUD::ShowsPower(M) && !Splash.Active() && M.Phase!=EPlay::Final)
        for (int Team:{0,1})
        {
            int Athlete=INDEX_NONE;
            const auto PowerKeys=TeamGlyphs(Team,&Athlete);
            CompactHUD.Power(Canvas,RingTheme,M,Team,Athlete,PowerKeys,Age,Inputs.Blink(Age-Inputs.PowerAt[Team]));
        }
    ScoreDrawn=true;
    ProtectBall = false;
    // Track arcing shots above the fixed broadcast view without moving the clock.
    if (!Splash.Active() && BB.Y < (Descending ? 145 : 22) &&
        (M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk || M.Phase==EPlay::Pass))
    {
        const float X = FMath::Clamp(float(BB.X), 48.f, W-48);
        const float Y = Descending ? FMath::Max(16.f, float(BB.Y)-44) : 16.f;
        const float Sign = Descending ? 1.f : -1.f;
        const FColor Tint = Descending ? Mint : Gold;
        // Do not paint the plate across the clock or the returning ball.
        float BadgeX = BB.Y >= -14 && BB.Y < 59 ? X + (X < W/2 ? 72 : -72) : X;
        const float Clearance=M.Time<=10 ? 148.f : 134.f;
        if (FMath::Abs(BadgeX - W*.5f) < Clearance)
            BadgeX = BadgeX < W*.5f ? W*.5f - Clearance : W*.5f + Clearance;
        Plate({BadgeX,Y},90,28);
        for (int Wing : {-1,1})
            Line({BadgeX-28,Y+Sign*6},{BadgeX-28+Wing*9,Y-Sign*5},Tint,4);
        Text(Descending ? TEXT("DOWN") : TEXT("BALL"),BadgeX+10,Y,18,Tint);
    }
    if (ShowGrade) TopGrade.Draw(Canvas,Age,Warning);
    if (Splash.Active()) DrawLegendarySplash();
    if (StopComic && (Splash.Active() || M.Phase==EPlay::Final)) DrawActionBanner();
    else if (!Splash.Active() && M.Phase != EPlay::Final)
    {
        const float ComicHeight=DrawActionBanner();
#if WITH_EDITOR
        if (SkillAtlas && M.Harness) DrawSkillBanners(BB*S,ComicHeight);
#endif
        if (!Auto && !M.Paused && (!M.Harness || FParse::Param(FCommandLine::Get(),TEXT("ShowInputs"))))
        {
            // Keep the lane clear. Score the normal dock and two positions above POWER
            // in the same virtual coordinates as the controller and control arrows.
            const double Bottom=Canvas->SizeY*1920./Canvas->SizeX;
            const double Margin=RingTheme.BarMargin+RingTheme.BarHeight+RingTheme.PowerClearance;
            V2 Offset{};
            int BestCost=MAX_int32;
            for (int Dock:{0,-1,1})
            {
                const V2 Shift(Dock*640,Dock ? -Margin : 0.);
                const V2 Center=V2(960,Bottom-100)+Shift;
                int Cost=Dock ? 1 : ComicHeight>0 ? 100 : 0;
                if (StopComic && Dock && (ActionBanners.StopDock-.5f)*Dock>0) Cost+=100;
                if (Dock)
                    for (const auto& Call:SkillBanners.Slots[Dock>0 ? 1 : 0])
                        if (Call.Visible(M.Live)) Cost+=50;
                auto Covers=[&](V2 Point){
                    const V2 Delta=Point*1.2-Center;
                    return FMath::Abs(Delta.X)<215 && FMath::Abs(Delta.Y)<155;
                };
                if (Covers(BB)) Cost+=15;
                for (int I:M.Players())
                    if (Covers(Where(M.A[I].P,.12))) Cost+=Controlled(I) || TrioCues.Highlight(I) ? 8 : 3;
                if (Cost<BestCost) { BestCost=Cost; Offset=Shift; }
                if (!Cost) break;
            }
            Inputs.Draw(Canvas,RingTheme,Age,Offset);
        }
    }
    else if (ActionBanners.HasBuzzer()) DrawActionBanner();
    if (M.Phase!=EPlay::Final && !Splash.Active())
    {
        TArray<V2,TInlineAllocator<4>> Placed;
        const V2 Extent(1920,Canvas->SizeY*1920./Canvas->SizeX);
        for (int I:M.Players())
        {
            const int Device=Controlled(I) ? (Seats.Enabled ? CourtDriver(I) : 0) : INDEX_NONE;
            const float Pop=CompactHUD.Markers[I].Scale(Device,Age);
            if (!Pop) continue;
            V2 Aim;
            const V2 HeadAt=CrownAt(I);
            V2 At=FCompactHUD::FControlMarker::Anchor(HeadAt,Extent,Chips.Bottom(),RingTheme,Aim);
            for (const V2& Other:Placed)
                if (FMath::Abs(At.X-Other.X)<62 && FMath::Abs(At.Y-Other.Y)<52)
                {
                    At.X+=At.X>Extent.X*.5 ? -68 : 68;
                    Aim=(HeadAt-At).GetSafeNormal();
                }
            const bool Swat=M.Swat.Active(M);
            if (Swat || M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk || M.StopLeft>0)
            {
                const auto& Contact=Swat ? M.Swat : M.PendingBlock;
                const V2 Orb=BB*1.2;
                V2 Palm=Orb;
                if (M.IsPlayer(Contact.Player) && Players[Contact.Player])
                {
                    const FName Socket=Contact.Left ? TEXT("ball_socket_l") : TEXT("ball_socket_r");
                    Palm=Screen(Players[Contact.Player]->GetSocketLocation(Socket))*1.2;
                }
                FCompactHUD::FControlMarker::ClearContact(At,Aim,HeadAt,Extent,Orb,Palm);
            }
            Placed.Add(At);
            CompactHUD.Arrow(Canvas,RingTheme,M.TeamOf(I),At,Aim,
                Seats.Enabled ? DeviceLabel(Device) : FString(TEXT("P1")),Pop*(Rail ? 1.f : 1.05f));
        }
    }
    if (M.TeamSize==3)
    {
        const V2 Extent(1920,Canvas->SizeY*1920./Canvas->SizeX);
        auto& Bubble=CompactHUD.Call;
        if (M.IsPlayer(Bubble.Handler) && Bubble.Opacity(Age)>0)
            Bubble.Draw(Canvas,CrownAt(Bubble.Handler),BB*1.2,Extent,
                ShowGrade ? FMath::Max(Chips.Bottom(),FTopGrade::Bottom(Warning)+8) : Chips.Bottom(),Age,
                TauntArt.IsValidIndex(Bubble.Icon) ? TauntArt[Bubble.Icon].Get() : nullptr);
    }
    // Last gameplay layer. Neither the clock pop, notices nor comic art can mask a counter.
    if (Warning && !M.LegendaryFrozen())
    {
        constexpr float Y=CourtFeedback::WarningY;
        const bool Open=M.Window(M.Owner);
        const FColor CueInk=Open ? Mint : White;
        const float Left=WarnX-CourtFeedback::Width/2;
        Plate({WarnX,Y},CourtFeedback::Width,CourtFeedback::Height);
        Box(Left,Y-CourtFeedback::Height/2,6,CourtFeedback::Height,TeamColor(M.Owner));
        Text(M.Data[M.Owner].UltimateName.ToUpper(),WarnX-48,Y-17,26,White);
        Text(FString::Printf(TEXT("%.2f"),FMath::Max(0.f,M.Duration-M.Elapsed)),WarnX+173,Y-17,27,Gold);
        Box(Left+18,Y+1,CourtFeedback::Width-36,2,Dim);
        Text(Defending ? DefenseHint : Open ? TEXT("POKE WINDOW") : TEXT("ULTIMATE"),WarnX,Y+20,23,CueInk);
    }
#if WITH_EDITOR
    if (CourtView.HeldS>0)
    {
        const V2 HeldPlayerPos=M.A[CourtView.Runner].P;
        const V2 RunnerAt=Where(HeldPlayerPos,.1);
        if (RunnerAt.X>0 && RunnerAt.X<W && RunnerAt.Y>0 && RunnerAt.Y<H)
            Ring(RunnerAt,37,Gold,4,.55);
        // World-space progress remains visible while looking across the rail.
        Text(Glyphs.Prompt(TEXT("{LS} DOWN   /   HELD")),800,H-58,23,Gold);
        Box(682,H-31,236,3,White);
        Box(799,H-36,2,13,White);
        Box(794+236*HeldPlayerPos.X/M.T.Length,H-36,12,13,Gold);
    }
#endif
    if (M.Paused)
    {
        if (!Kinetic) DrawGuide(Control);
        return;
    }
    if (M.Phase == EPlay::Final && !HoldingScore())
    {
        Box(0, 0, W, H, Navy, .48f);
        Logo(1400,258,204);
        Box(425, H / 2 - 140, 750, 280, Navy);
        if (BrandStills) BrandStill(TEXT("Results"));
        Text(TEXT("FINAL   /   QUICK MATCH"), 800, H / 2 - 95, 29, Gold);
        const auto Result=FTrioCues::Summarize(M,M.BoxScore);
        FString Winners;
        if (Result.Winner!=INDEX_NONE)
            for (int I:M.TeamPlayers(Result.Winner))
            {
                if (!Winners.IsEmpty()) Winners+=TEXT(" + ");
                Winners+=HeroUI::DisplayName(M.Data[I]);
            }
        Text(Winners.IsEmpty()?FString(Result.Title()):Winners+TEXT(" WIN"),800,H/2-31,DraftLayout().WinnerSize);
        Text(FString::Printf(TEXT("%d    -    %d"), M.Score[0], M.Score[1]), 800, H / 2 + 34, 57);
        Text(Auto  ? TEXT("AUTOPLAY COMPLETE")
             : Glyphs.IsPad() ? Glyphs.Prompt(TEXT("{A}   REMATCH     {X}   CHANGE TEAMS     {B}   MAIN MENU"))
                   : TEXT("ENTER   REMATCH     X   CHANGE TEAMS     ESC   MAIN MENU"),
             800, H / 2 + 100, 24, Gold);
        return;
    }
}
void ACourtHUD::NamePop(float S, float H, bool Right)
{
    const float AgeS = 1.17f - M.Pop;
    const float Slide = FMath::Square(FMath::Clamp(1-AgeS/.12f,0.f,1.f)) +
                        FMath::Square(FMath::Clamp((AgeS-.92f)/.25f,0.f,1.f));
    const float X = Right ? 1060 + Slide*550 : 40 - Slide*550;
    const float Y = H-157, FaceX = Right ? X+400 : X;
    const float TitleX = Right ? X+200 : X+300;
    const FColor Hue = ReadyTint[M.Star];
    DrawRect(Ink(Navy,.97f),X*S,Y*S,500*S,100*S);
    DrawRect(Ink(Hue),X*S,(Y+96)*S,500*S,4*S);
    if (Portraits[M.Star]) DrawTexture(Portraits[M.Star],FaceX*S,Y*S,100*S,96*S,.08f,0,.84f,1);
    auto Caption = [&](FString Str, float At, float Size, FColor Tint) {
        auto Font = FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(8.f,Size*S));
        Font.FontObject = GEngine->GetLargeFont();
        FCanvasTextItem Item(V2(TitleX*S,(Y+At)*S),FText::FromString(Str),Font,Ink(Tint));
        Item.bCentreX = Item.bCentreY = true;
        Canvas->DrawItem(Item);
    };
    Caption(HeroUI::DisplayName(M.Data[M.Star])+TEXT("    /    ULTIMATE"),24,14,Hue);
    Caption(M.Banner,60,FMath::Min(26.f,420.f/FMath::Max(1,M.Banner.Len())),White);
}

void ACourtHUD::BeginHomeHandles()
{
    auto& CastState=HomeCast;
    if (CastState.Scene || Players.IsEmpty() || BrandStills) return;
    CastState=FHomeHandles{};
    CastState.Random.Initialize(int32(FPlatformTime::Cycles()));
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(),TEXT("HomeHandleCheck"))) CastState.Random.Initialize(19);
#endif
    // The behind-play camera clips everything in front of the broadcast rail.
    auto* CameraComponent=CastChecked<UCourtCameraComponent>(Cam->GetCameraComponent());
    CastState.NearCm=CameraComponent->CourtNearCm;
    CameraComponent->CourtNearCm=-1;
    CastState.Camera=Cam->GetActorTransform();
    CastState.Lens=Cam->GetCameraComponent()->FieldOfView;
    CastState.Scene=MakeShared<FMatch>();
    // Load expects both team slots. Only slot zero gets a visual binding.
    const auto ShowcaseCards=FTeamSelect::CinematicPool(Heroes);
    const FName Hero=Pool[ShowcaseCards[CastState.Random.RandHelper(ShowcaseCards.Num())]].Id;
    const FName Lineup[]={Hero,Hero};
    CastState.Scene->TeamSize=1;
    CastState.Scene->Load(Lineup);
    Swap(M,*CastState.Scene);
    M.Phase=EPlay::Carry;
    M.Dribbling=true;
    BindAthlete(0);
    auto& Lead=M.A[0];
    Lead.Left=Lead.StrongLeft;
    Lead.Face=V2(-1,-1).GetSafeNormal();
    Lead.P=-Lead.Face*5.35;
    M.Owner=0;
    M.Ball=Lead.P;
    CastState.Beat={CastState.Random.FRand(),Lead.Left,Lead.Left};
    for (int I=1;I<Players.Num();++I)
    {
        Players[I]->SetVisibility(false);
        if (Hair[I]) Hair[I]->SetVisibility(false);
    }
    const FVector Eye(0,0,147);
    const FVector Aim(Lead.P*100,99);
    Cam->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation()+FRotator(0,9,0));
    CameraComponent->SetFieldOfView(41);
    Swap(M,*CastState.Scene);
    TickHomeHandles(0);
}

void ACourtHUD::EndHomeHandles()
{
    if (!HomeCast.Scene) return;
    HomeCast.Scene.Reset();
    BindAthlete(0);
    for (int I=1;I<Players.Num();++I)
    {
        Players[I]->SetVisibility(true);
        if (Hair[I]) Hair[I]->SetVisibility(true);
    }
    CastChecked<UCourtCameraComponent>(Cam->GetCameraComponent())->CourtNearCm=HomeCast.NearCm;
    Cam->SetActorTransform(HomeCast.Camera);
    Cam->GetCameraComponent()->SetFieldOfView(HomeCast.Lens);
}

void ACourtHUD::TickHomeHandles(float Dt)
{
    auto& Show=HomeCast;
    // Only lend the visual pipeline this presentation state. No simulation,
    // kit, input, team selection or gameplay random stream advances here.
    Swap(M,*Show.Scene);
    ON_SCOPE_EXIT { Swap(M,*Show.Scene); };
    Dt=FMath::Min(Dt,.05f);
    M.Live+=Dt;
    Show.Age+=Dt;
    auto& Clock=M.HandleBeat;
    auto& Lead=M.A[0];
    auto& Pump=Show.Beat;
    if (!Clock.Playing() && Show.Age>.38f && FMath::Abs(Pump.Phase-.5f)<.04f)
    {
        bool Exit=false;
        const FName Take=Show.Choose(Lead.Left,Exit,Clock.Study);
        const float Hz=HandleRhythm::Takes[HandleRhythm::Find(Take)].ReturnCross ?
            DoubleCrossTiming::Hz() : CarryBounce::Rate(0);
        Clock.Tick(Take,0,Pump.Phase,Hz,0,Lead.Left,Exit,M.T.HandleMoveTimeScale);
        ++Show.Visits;
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(),TEXT("HomeHandleCheck")))
            UE_LOG(LogTemp,Display,TEXT("HOME HANDLES visit=%d hero=%s take=%s"),Show.Visits,
                *M.Data[0].Id.ToString(),*Take.ToString());
#endif
    }
    if (Clock.Playing())
    {
        Clock.Tick(Clock.Clip,Clock.LastAge+Dt,Pump.Phase,Clock.Hz,Dt,Clock.EntryLeft,Clock.ExitLeft);
        Lead.Left=Clock.Left();
        Pump={Clock.Phase(),Lead.Left,Lead.Left};
        if (!Clock.Playing())
        {
            Clock={};
            Show.Age=0;
        }
    }
    else Pump.Advance(Dt,0,Lead.Left,Lead.Left);
    M.DribbleBeat=Pump;
    VisualBall=FVector(Lead.P,1);
    Animate(0,Dt);
    Ball->SetWorldLocation(VisualBall*100);
}


void ACourtHUD::OpenFront(EFront Page)
{
#if WITH_EDITOR
    if (FrontJourney)
        UE_LOG(LogTemp,Display,TEXT("U1 MENU from=%d to=%d focus=%d confirm=%d extra=%d back=%d"),
            int(Front),int(Page),HomeChoice,int(Seats.Confirm),int(Seats.Extra),int(Seats.Cancel));
#endif
    EndHomeHandles();
    if (Reveal)
    {
        Reveal->StopWalk();
        Reveal->RemoveFromParent();
        Reveal=nullptr;
    }
    if (Page==EFront::Home)
    {
        HomeControls=QuitPrompt=PauseMore=false;
        if (Front==EFront::Press) HomeChoice=0;
        M.TeamSize=FTrioFront::PerTeam;
        if (CourtView.TeamSize!=M.TeamSize) CourtView.Load(M.TeamSize);
        ResetPicks();
        Seats.Reset(M.TeamSize);
        Seats.Enabled=false;
        DraftError.Reset();
    }
    if (Page==EFront::Draft && IsTrio() && Front!=EFront::CourtSelect)
    {
        Selection={};
        Selection.HomePad=Seats.DeviceAt(0)>=0 ? Seats.DeviceAt(0) : Seats.MenuDevice;
        Selection.AwayPad=Seats.Enabled ? Seats.DeviceAt(M.TeamSize) : INDEX_NONE;
        if (Selection.HomePad==Selection.AwayPad) Selection.AwayPad=INDEX_NONE;
        DraftError.Reset();
    }
    if (Page==EFront::Draft && Front==EFront::CourtSelect && IsTrio())
    {
        Selection.Ready[0]=false;
        Selection.Ready[1]=Selection.CPU();
    }
    Front=Page;
    if (Page==EFront::Home && !ReducedMotion && !BrandStills) BeginHomeHandles();
    FrontTime=0;
    Menu=Front!=EFront::Game;
    if (Page==EFront::Loading) FLoadingTips::For(GetWorld()->GetGameInstance()).Next(M.TeamSize);
    if (Menu && !TitleBackground)
    {
        FString Path;
        if (GConfig->GetString(TEXT("Title"),TEXT("Background"),Path,GGameIni))
            TitleBackground=LoadObject<UTexture2D>(nullptr,*Path);
    }
    if (Page==EFront::Press)
    {
        Reveal=CreateWidget<UTitleReveal>(PlayerOwner,UTitleReveal::StaticClass());
        Reveal->Prepare();
        Reveal->AddToViewport();
        if (WalkSeen || (ReducedMotion && !BrandStills)) FrontTime=3.2f;
        else Reveal->PlayWalk();
        WalkSeen=true;
        WalkClock=FrontTime;
        Reveal->Seek(WalkClock-1.5f);
    }
}

void ACourtHUD::BrandStill(const TCHAR* Label,bool IncludeUI)
{
    if (Saved.Contains(Label) || FScreenshotRequest::IsScreenshotRequested()) return;
    FScreenshotRequest::RequestScreenshot(Capture / (FString(Label)+TEXT(".png")),IncludeUI,false);
    Saved.Add(Label);
}

bool ACourtHUD::TickFront(float Dt)
{
    if (Front==EFront::Game) return false;
    FrontTime+=Dt;
    if (HomeCast.Scene) TickHomeHandles(Dt);
#if WITH_EDITOR
    if (HomeCast.Scene && FParse::Param(FCommandLine::Get(),TEXT("HomeHandleCheck")))
    {
        if (HomeCast.Visits>=5 && !HomeCast.Scene->HandleBeat.Playing())
        {
            UE_LOG(LogTemp,Display,TEXT("HOME HANDLES complete visits=%d"),HomeCast.Visits);
            OpenFront(EFront::Game);
        }
        return true;
    }
#endif
    auto Tap=[&](FKey KeyCode){return Seats.AcceptMenuKey(KeyCode) && PlayerOwner->WasInputKeyJustPressed(KeyCode);};
    Pad=Seats.MenuDevice>0;
    const bool Select=Seats.Confirm || Seats.Start || Tap(EKeys::Gamepad_FaceButton_Bottom) || Tap(EKeys::Gamepad_Special_Right);
    const bool Back=Seats.Cancel || Tap(EKeys::Gamepad_FaceButton_Right);
    // A press that opened one page must not also select the next one.
    if (!BrandStills && FrontTime<.18f && Front!=EFront::Press) return true;
    if (Front==EFront::Press)
    {
        const bool Decoding=Reveal->Player!=nullptr;
        const float PreviousClock=WalkClock;
        WalkClock=Reveal->WalkTime(FrontTime);
        // Align an optional recording with the start of the logo assembly.
        if (PreviousClock<1.5f && WalkClock>=1.5f && WalkClock<3.f)
            FrontAudio::Play(this,FrontAudio::ECue::ShardSnap,WalkClock-1.5f);
        if (Decoding && !Reveal->Player) FrontTime=WalkClock;
        if (BrandStills)
        {
            if (WalkClock>=.7f && WalkClock<1.5f) BrandStill(TEXT("Walk"),true);
            if (WalkClock>=2.03f && WalkClock<2.5f) BrandStill(TEXT("Assembly"),true);
            if (WalkClock>=3.22f) BrandStill(TEXT("PressStart"),true);
            if (WalkClock>=3.5f) { OpenFront(EFront::Home); return true; }
        }
        else if ((Select || Tap(EKeys::SpaceBar)) && !PlayerOwner->IsInputKeyDown(EKeys::LeftAlt) &&
                 !PlayerOwner->IsInputKeyDown(EKeys::RightAlt))
        {
            if (WalkClock<3.f)
            {
                FrontAudio::SkipLogo();
                Reveal->StopWalk();
                WalkClock=FrontTime=3.2f;
            }
            else
            {
                FrontAudio::Play(this,FrontAudio::ECue::PressStart);
                OpenFront(EFront::Home);
                return true;
            }
        }
        Reveal->Seek(WalkClock-1.5f);
        return true;
    }
    if (BrandStills && FParse::Param(FCommandLine::Get(),TEXT("TrioFrontStills")))
    {
        // Exercise the actual painters, then restore the original harness before tipoff.
        const TCHAR* Shot=Front==EFront::Home ? (HomeChoice ? TEXT("TrioWatch") : TEXT("TrioQuickPlay")) :
            Front==EFront::Controllers ? TEXT("TrioControllers") : Front==EFront::Draft ? TEXT("TrioDraft") :
            Front==EFront::CourtSelect ? TEXT("TrioCourt") : TEXT("TrioLoading");
        if (FrontTime>.2f) BrandStill(Shot,Front==EFront::Home);
        if (FrontTime<.45f || !Saved.Contains(Shot) || FScreenshotRequest::IsScreenshotRequested()) return true;
        if (Front==EFront::Home && !HomeChoice) { HomeChoice=1; FrontTime=0; }
        else if (Front==EFront::Home)
        {
            HomeChoice=0;
            Seats.Devices[0].Connected=true;
            Seats.Enabled=true;
            Seats.Move(0,-1);
            Cursor=1;
            OpenFront(EFront::Controllers);
        }
        else if (Front==EFront::Controllers) OpenFront(EFront::Draft);
        else if (Front==EFront::Draft) OpenFront(EFront::CourtSelect);
        else if (Front==EFront::CourtSelect) OpenFront(EFront::Loading);
        else
        {
            M.TeamSize=2;
            Seats.Enabled=false;
            Seats.Reset(M.TeamSize);
            ResetPicks();
            CourtView.Load(M.TeamSize);
            OpenFront(EFront::Game);
        }
        return true;
    }
    if (BrandStills)
    {
        if (FrontTime>.15f)
            BrandStill(Front==EFront::Home ? TEXT("Title") : Front==EFront::Circuit ? TEXT("Circuit") : TEXT("Loading"),Front==EFront::Home);
        // Optional soak covers the real opening-to-loop handoff, without seeking audio.
        const bool Soak=Front==EFront::Home && FParse::Param(FCommandLine::Get(),TEXT("brandmusiccheck"));
        if (FrontTime>(Soak ? 112.f : .38f))
            OpenFront(Front==EFront::Home ? EFront::Circuit : Front==EFront::Circuit ? EFront::Loading : EFront::Game);
        return true;
    }
    if (Front==EFront::Loading)
    {
        if(Back)
        {
            FrontAudio::Play(this,FrontAudio::ECue::Back);
            OpenFront(EFront::CourtSelect);
            return true;
        }
        if (Seats.Extra)
        {
            FrontAudio::Play(this,FrontAudio::ECue::Flip);
            FLoadingTips::For(GetWorld()->GetGameInstance()).Next(M.TeamSize);
            FrontTime=0;
            return true;
        }
        if (FrontTime>=5.f || Select)
        {
            TravelToCourt();
        }
        return true;
    }
    if (Front==EFront::Draft && IsTrio())
    {
        TickTeamSelect(Dt);
        return true;
    }
    if (HomeControls)
    {
        if (Back) HomeControls=false;
        else ControlsPage.Navigate(Seats.DX);
        return true;
    }
    if (QuitPrompt)
    {
        if (Seats.DY) QuitChoice=1-QuitChoice;
        if (Back || (Select && !QuitChoice)) QuitPrompt=false;
        else if (Select) UKismetSystemLibrary::QuitGame(this,PlayerOwner,EQuitPreference::Quit,false);
        return true;
    }
    if (Back)
    {
        FrontAudio::Play(this,FrontAudio::ECue::Back);
        OpenFront(Front==EFront::Home ? EFront::Press :
                  Front==EFront::CourtSelect ? EFront::Draft :
                  Front==EFront::Draft && !IsExhibition() ? EFront::Controllers :
                  EFront::Home);
        return true;
    }
    if (Front==EFront::Controllers)
    {
        if (Select)
        {
            FrontAudio::Play(this,FrontAudio::ECue::Select);
            if(!Watching()) Seats.Continue=false;
            Side=int(!Seats.HasHuman(0) && Seats.HasHuman(1));
            Cursor=1+M.First(Side);
            OpenFront(EFront::Draft);
        }
        return true;
    }
    if (Front==EFront::Draft)
    {
        const int Count=M.PlayerCount();
        Cursor=1+(Cursor-1+Seats.DY+Count)%Count;
        if (Seats.DX)
        {
            DraftError.Reset();
            FTrioFront::Cycle(Picks,Count,Cursor-1,Seats.DX,16);
        }
        if (Seats.Extra && ShuffleMask())
            FrontAudio::Play(this,ShuffleDraft() ? FrontAudio::ECue::Shuffle : FrontAudio::ECue::Back);
        if (Select)
        {
            if (!DraftIssue().IsEmpty()) FrontAudio::Play(this,FrontAudio::ECue::Back);
            else
            {
                FrontAudio::Play(this,FrontAudio::ECue::Equip);
                if (IsExhibition()) TravelToCourt();
                else OpenFront(EFront::CourtSelect);
            }
        }
        else if (Seats.DX) FrontAudio::Play(this,FrontAudio::ECue::Flip);
        else if (Seats.DY) FrontAudio::Play(this,FrontAudio::ECue::Move);
        return true;
    }
    if (Front==EFront::CourtSelect)
    {
        if (Select) FrontAudio::Play(this,FrontAudio::ECue::Select);
        else if (Seats.DX) FrontAudio::Play(this,FrontAudio::ECue::Move);
        Venue=(Venue+Seats.DX+Arenas.Num())%Arenas.Num();
        if (Select) OpenFront(EFront::Loading);
        return true;
    }
    if (Tap(EKeys::Gamepad_FaceButton_Bottom) || Tap(EKeys::Gamepad_DPad_Down) || Tap(EKeys::Gamepad_DPad_Up)) Pad=true;
    if (Tap(EKeys::Enter) || Tap(EKeys::Up) || Tap(EKeys::Down)) Pad=false;
    if (Front==EFront::Home)
    {
        if (Select) FrontAudio::Play(this,FrontAudio::ECue::Select);
        else if (Seats.DY) FrontAudio::Play(this,FrontAudio::ECue::Move);
        HomeChoice=FTrioFront::HomeFocus(HomeChoice,Seats.DY);
        // The plain six-pick exhibition is a shortcut within Quick Play.
        // Confirm keeps the full controller, draft and venue journey.
        if (IsTrio() && HomeChoice==0 && Seats.Extra)
        {
            Seats.Reset(M.TeamSize);
            Seats.Enabled=false;
            Side=0;
            Cursor=1;
            FrontAudio::Play(this,FrontAudio::ECue::Select);
            OpenFront(EFront::Draft);
            return true;
        }
        if (Select || Seats.ChangeTeams)
        {
            if (Seats.ChangeTeams)
            {
                const auto* ActiveViewport=GetWorld()->GetGameViewport()->Viewport;
                DisplayRow=0;
                PendingCamera=CourtView.Mode;
                PendingHighlight=CourtView.Highlight.Enabled;
                PendingReducedMotion=ReducedMotion;
                PendingEasy=FGameDifficulty::IsEasyDifficulty();
                PendingFlat=FlatStroke!=nullptr;
                PendingShotDebug=ShotDebug;
                Windowed=ActiveViewport->GetWindowMode()==EWindowMode::Windowed;
                for (int J=0; J<UE_ARRAY_COUNT(DisplaySizes); ++J)
                    if (DisplaySizes[J]==ActiveViewport->GetSizeXY()) ResolutionIndex=J;
                OpenFront(EFront::Display);
            }
            else if (HomeChoice==2)
            {
                ControlsPage={};
                HomeControls=true;
            }
            else if (HomeChoice==3)
            {
                QuitChoice=0;
                QuitPrompt=true;
            }
            else
            {
                Seats.Reset(M.TeamSize);
                Seats.Enabled=true;
                Seats.Continue=false;
                Seats.Paused=false;
                Seats.Row=0;
                if (!HomeChoice)
                {
                    Seats.Move(Seats.MenuDevice,-1);
                    if (IsTrio())
                        for (int D=1;D<FCourtSeats::DeviceCount;++D)
                            if (D!=Seats.MenuDevice && Seats.Devices[D].Connected) { Seats.Move(D,1); break; }
                }
                OpenFront(EFront::Controllers);
            }
        }
    }
    else if (Front==EFront::Display)
    {
        const int Row=Seats.DY, Dir=Seats.DX;
        constexpr int RowCount=UKineticMenu::SettingCount;
        DisplayRow=(DisplayRow+Row+RowCount)%RowCount;
        if (Select) FrontAudio::Play(this,FrontAudio::ECue::Select);
        else if (Row || Dir) FrontAudio::Play(this,FrontAudio::ECue::Move);
        if (!DisplayRow && (Dir || Select)) Windowed=!Windowed;
        if (DisplayRow==1 && (Dir || Select))
        {
            constexpr int Count=UE_ARRAY_COUNT(DisplaySizes);
            ResolutionIndex=(ResolutionIndex+(Dir ? Dir : 1)+Count)%Count;
        }
        if (DisplayRow==2 && (Dir || Select)) PendingCamera=FCourtCamera::Other(PendingCamera);
        if (DisplayRow==3 && (Dir || Select)) PendingFlat=!PendingFlat;
        if (DisplayRow==4 && (Dir || Select)) PendingShotDebug=!PendingShotDebug;
        if (DisplayRow==5 && (Dir || Select)) PendingHighlight=!PendingHighlight;
        if (DisplayRow==6 && (Dir || Select)) PendingReducedMotion=!PendingReducedMotion;
        if (DisplayRow==7 && (Dir || Select)) PendingEasy=!PendingEasy;
        if (DisplayRow==RowCount-1 && Select)
        {
            FGameDifficulty::Apply(*GConfig,GGameUserSettingsIni,PendingEasy);
            ReducedMotion=PendingReducedMotion;
            GConfig->SetBool(TEXT("Rimbreakers"),TEXT("ReducedMotion"),ReducedMotion,GGameUserSettingsIni);
            CourtView.Highlight.Enabled=PendingHighlight;
            GConfig->SetBool(TEXT("Rimbreakers"),TEXT("HighlightCamera"),PendingHighlight,GGameUserSettingsIni);
            ShotDebug=PendingShotDebug;
            GConfig->SetBool(TEXT("Rimbreakers"),TEXT("ShotDebug"),ShotDebug,GGameUserSettingsIni);
            ApplyArtStyle(PendingFlat);
            GConfig->SetBool(TEXT("Rimbreakers"),TEXT("FlatCel"),FlatStroke!=nullptr,GGameUserSettingsIni);
            SetCameraMode(PendingCamera);
            auto* Settings=UGameUserSettings::GetGameUserSettings();
            Settings->SetScreenResolution(DisplaySizes[ResolutionIndex]);
            Settings->SetFullscreenMode(Windowed ? EWindowMode::Windowed : EWindowMode::Fullscreen);
            Settings->ApplyResolutionSettings(false);
            Settings->ConfirmVideoMode();
            Settings->SaveSettings();
            GConfig->SetBool(TEXT("Rimbreakers"),TEXT("SavedDisplay"),true,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
            OpenFront(EFront::Home);
        }
    }
    else if (Front==EFront::Circuit)
    {
        int Dir=(Tap(EKeys::Right)||Tap(EKeys::D)||Tap(EKeys::Gamepad_DPad_Right))-
                (Tap(EKeys::Left)||Tap(EKeys::A)||Tap(EKeys::Gamepad_DPad_Left));
        if (Select) FrontAudio::Play(this,FrontAudio::ECue::Travel);
        else if (Dir) FrontAudio::Play(this,FrontAudio::ECue::NodeSelect);
        Venue=(Venue+Dir+Arenas.Num())%Arenas.Num();
        if (Select) OpenFront(EFront::Controllers);
    }
    return true;
}

void ACourtHUD::ResetPicks()
{
    const auto& Cards=DraftLayout();
    for (int I=0;I<FMatch::MaxPlayers;++I) Picks[I]=Cards.Defaults[I];
}

TArray<FName> ACourtHUD::PickIds() const
{
    TArray<FName> Ids;
    for (int I=0;I<M.PlayerCount();++I) Ids.Add(Pool[Picks[I]].Id);
    return Ids;
}

FString ACourtHUD::DraftIssue() const
{
    if (!DraftError.IsEmpty()) return DraftError;
    return FTrioFront::ValidateLineup(PickIds(),M.TeamSize);
}

void ACourtHUD::TravelToCourt()
{
    FTrioFront::FTravel Game;
    Game.TeamSize=M.TeamSize;
    Game.Lineup=PickIds();
    if (!IsExhibition()) Game.Seats=Seats.Encode();
    Game.Seed=Seed;
    Game.Side=Side;
    Game.ContinueWatch=!IsExhibition() && Seats.Continue && Watching();
    FString Options;
    if (!FTrioFront::BuildTravel(Game,Options,DraftError))
    {
        Cursor=1;
        Seats.Paused=M.Paused=false;
        OpenFront(EFront::Draft);
        return;
    }
    const FName Destination=IsExhibition() ? FName(TEXT("/Game/Court_Exhibition")) : FName(Arenas[Venue]);
    UGameplayStatics::OpenLevel(this,Destination,true,Options);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeavyLegsChipTest,"T3.HUD.HeavyLegsChip",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FHeavyLegsChipTest::RunTest(const FString&)
{
    FHeavyLegsChip Chip;
    TestTrue(TEXT("Initially hidden"),Chip.Alpha==0 && Chip.Pips==0);
    for (int Count : {1,2,3,2,1})
    {
        Chip.Update(Count,1.f/60);
        TestTrue(TEXT("Immediate stack changes"),Chip.Pips==Count && Chip.Alpha==1);
    }
    Chip.Update(0,FHeavyLegsChip::FadeS*.5f);
    TestTrue(TEXT("Last pip fades with chip"),Chip.Pips==1 && FMath::IsNearlyEqual(Chip.Alpha,.5f));
    Chip.Update(2,1.f/60);
    TestTrue(TEXT("New stacks interrupt fade"),Chip.Pips==2 && Chip.Alpha==1);
    Chip.Update(0,FHeavyLegsChip::FadeS);
    TestTrue(TEXT("Cleared"),Chip.Pips==0 && Chip.Alpha==0);
    return true;
}
#endif
