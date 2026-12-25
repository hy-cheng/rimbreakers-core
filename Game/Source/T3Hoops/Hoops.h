#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Match.h"
#include "CourtAudio.h"
#include "Regulation.h"
#include "ArmAudit.h"
#include "OffBallHands.h"
#include "PaintPair.h"
#include "PlayHighlights.h"
#include "GoalRock.h"
#include "SeatLobby.h"
#include "ControlsGuide.h"
#include "TrioFront.h"
#include "TeamSelect.h"
#include "CourtFrameProfile.h"
#include "HeavyLegsChip.h"
#include "CourtFeedback.h"
#include "CourtRead.h"
#include "CompactHUD.h"
#include "CourtTiming.h"
#include "SkillBanner.h"
#include "LegendarySplash.h"
#include "CourtHeadroom.h"
#include "InputDisplay.h"
#include "HomeHandles.h"
#include "ShotMeter.h"
#include "TopGrade.h"
#include "Hoops.generated.h"

UCLASS()
class AHoopsMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    AHoopsMode();
};

UCLASS()
class ACourtHUD : public AHUD
{
    GENERATED_BODY()
  public:
    ACourtHUD();
    bool IsTrio() const { return M.TeamSize==FTrioFront::PerTeam; }
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void DrawHUD() override;

  private:
    enum class EFront { Game, Press, Home, Circuit, Controllers, Draft, CourtSelect, Loading, Display };
    EFront Front=EFront::Game;
    UPROPERTY() TObjectPtr<class UTitleReveal> Reveal;
    UPROPERTY() TObjectPtr<class UTexture2D> TitleBackground;
    UPROPERTY() TObjectPtr<class UTexture2D> BrandLogo;
    UPROPERTY() TObjectPtr<class UKineticMenu> Kinetic;
    bool HomeControls=false, QuitPrompt=false, PauseMore=false;
    int QuitChoice=0;
    void SyncKinetic();
    int HomeChoice=0, DisplayRow=0, ResolutionIndex=1;
    void LoadArtStyle();
    void ApplyArtStyle(bool Flat);
    bool PendingFlat=false, PendingHighlight=true, PendingReducedMotion=false, PendingEasy=false;
    bool ShotDebug=false, PendingShotDebug=false;
    int ShotActor=INDEX_NONE;
    float ShotAt=-100;
    FShotGrade::EBand ReleaseBand=FShotGrade::EBand::Untimed;
    FString ShotLine;
    FTopGrade TopGrade;
    ShotMeter::FHaloSize ShotHaloSize;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FlatStroke;
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> StandardSlots;
    bool Windowed=true, WalkSeen=false;
    float WalkClock=0;
    FHomeHandles HomeCast;
    void BindAthlete(int I);
    void BeginHomeHandles();
    void EndHomeHandles();
    void TickHomeHandles(float Dt);
    float FrontTime=0;
    bool BrandStills=false, ReducedMotion=false;
    void OpenFront(EFront Page);
    bool TickFront(float Dt);
    void BrandStill(const TCHAR* Label,bool IncludeUI=false);
    FSeatLobby Seats;
    int CourtDriver(int I) const
    {
        if (!Seats.Enabled || !M.IsPlayer(I)) return INDEX_NONE;
        return Seats.Driver(I);
    }
    bool TickLocal(float Dt);
    int ShuffleMask() const;
    bool ShuffleDraft();
    bool RandomMatchup();
    void TravelToCourt();
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> TauntArt;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> BannerArt;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> UltimateBannerArt;
    FCourtRead GuardRead;
    FCompactHUD CompactHUD;
    FPlayerRingTheme RingTheme;
    FPassReticle PassReticle;
    FPlayerRing AthleteRings[FMatch::MaxPlayers];
    FActionBannerQueue ActionBanners;
    void LoadActionBanners();
    void BindActionBanners();
    void UpdateActionBanners(const FActionBanner& Before,int Possession);
    FString BuzzerTag;
    float BannerNow() const { return M.Live+(M.Phase==EPlay::Final ? Age-FinalAt : 0.f); }
    void AdvanceActionBanners();
    float DrawActionBanner();
    UPROPERTY() TObjectPtr<UTexture2D> SkillAtlas;
    FSkillBanners SkillBanners;
    FLegendarySplash Splash;
    UPROPERTY() TObjectPtr<UTexture2D> LegendBand;
    UPROPERTY() TObjectPtr<UTexture2D> LegendVeil;
    UPROPERTY() TObjectPtr<UTexture2D> LegendMarks;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> LegendArt;
    void InitLegendarySplash();
    void UI_LegendaryUltimate(int32 Athlete);
    void TickLegendarySplash(float Dt);
    void DrawLegendarySplash();
    bool LocalSide(int Team) const
    {
        return Seats.Enabled ? Seats.HasHuman(Team) : !Auto && Team==M.Human;
    }
#if WITH_EDITOR
    bool LegendProof=false;
#endif
    void DrawSkillBanners(V2 BallPixel, float ComicHeight);
#if WITH_EDITOR
    int BannerFrame = 0;
    void RecordActionBanner();
#endif
    FCourtMix Mix;
    UPROPERTY() TObjectPtr<UTexture2D> CountdownAtlas;
    void InitCountdown();
    void StartCountdown();
    void CountdownSecond(int32 Second);
    bool DrawCountdown();
    int CountdownTick=-1;
    float HornAt=-100, FinalAt=-100;
    bool HoldingScore() const { return M.Phase==EPlay::Final && (Age-FinalAt<1.85f || ActionBanners.HasBuzzer()); }
#if WITH_EDITOR
    void RecordCountdown();
    bool FrontJourney=false,JourneyResultsDrawn=false;
    void TickFrontJourney(float Dt);
    int CountdownFrame=0;
    FDelegateHandle CountdownCapture;
#endif
    FRegulation Regulation;
    bool Menu = true, Auto = false, Pad = false, Showcase = false;
    int HudFrames=0, HudSwaps=0;
    double CameraOffset=0;
    bool IsExhibition() const { return FTrioFront::IsExhibition(M.TeamSize,Seats.Enabled); }
    FString DraftError;
    FCourtGlyphs TeamGlyphs(int Team,int* Athlete=nullptr) const;
    FCourtGlyphs ActiveGlyphs() const
    {
        return FCourtGlyphs::ForDevice((Menu || Seats.Enabled) ? Seats.MenuDevice : (Pad ? INDEX_NONE : 0),PlayerOwner);
    }
    bool Watching() const { return Seats.Watching(); }
    FString DeviceLabel(int Device) const { return Seats.Label(Device); }
    FString DraftIssue() const;
    const FTrioFront::FLayout& DraftLayout() const { return FTrioFront::Layout(M.TeamSize); }
    void ResetPicks();
    TArray<FName> PickIds() const;
    int Picks[FMatch::MaxPlayers]{};
    int Cursor=0, Venue=0, Loaded=0;
    // Keep paths, labels and optional hero textures aligned by registry index.
    TArray<FString> Arenas, CourtNames;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> CourtPreviews;
    FName Draft[FMatch::MaxPlayers];
    FHeavyLegsChip LegChips[FMatch::MaxPlayers];
    CourtFeedback::FFumble Fumbles[FMatch::MaxPlayers];
    void DrawResults();
    FTeamSelect Selection;
    void TickTeamSelect(float Dt);
    void DrawHeroDraft();
    void DrawHeroArt(UTexture2D* Image, const FAthleteRow& Row, V2 Corner, V2 Size, float Stroke, FLinearColor Edge);
    struct FHeroInfo
    {
        const FAthleteRow* Row=nullptr;
        FString Body, PositionHint;
        int32 Rarity=0;
        float LegendaryFocus=.5f;
        FLinearColor Tint;
    };
    FHeroInfo Heroes[17];
    UPROPERTY() TObjectPtr<UDataTable> HeroRoster;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> HeroArt;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> ResultFaces;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> MonoFaces;
    UPROPERTY() TArray<TObjectPtr<class UTexture2D>> FacePool;
    int Side = 0, Seed = 73, MatchLength = 0, Frames = 0;
    float EndDelay = 0, Age = 0;
    FString Capture, Movie;
    TSet<FString> Saved;
    UPROPERTY() TObjectPtr<class ACameraActor> Cam;
    UPROPERTY() TObjectPtr<AActor> Arena;
    UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Geometry;
    UPROPERTY() TMap<FColor, TObjectPtr<UMaterialInstanceDynamic>> Palette;
    UPROPERTY() TArray<TObjectPtr<class USkeletalMeshComponent>> Players;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> AwayCloth;
    UPROPERTY() TMap<FName, TObjectPtr<class UAnimSequence>> Clips;
    FString ClipFolder[FMatch::MaxPlayers];
    FName Playing[FMatch::MaxPlayers];
    FArmAudit ArmAudit[FMatch::MaxPlayers];
    float PoseAge[FMatch::MaxPlayers]{};
    FTrioMotion::FPlayback TrioPlayback[FMatch::MaxPlayers];
    FVector HeadLocal[FMatch::MaxPlayers]{};
    UPROPERTY() TArray<TObjectPtr<class UPoseableMeshComponent>> Hair;
    FTransform HeadBind[FMatch::MaxPlayers];
    TArray<V2> SpringAngle[FMatch::MaxPlayers], SpringVelocity[FMatch::MaxPlayers];
    V2 Coat[FMatch::MaxPlayers]{}, CoatV[FMatch::MaxPlayers]{};
    double SpringPose(int I,float Dt,bool Legacy=false);
#if WITH_EDITOR
    bool ReplaySprings();
    int32 SpringFrame=0;
    TArray<FString> SpringTakes;
#endif
    TWeakObjectPtr<class USpotLightComponent> Key;
    bool Profile = false;
    int UnitFrames = 0;
    FCourtFrameProfile FrameProfile;
    FCourtTiming CourtTime;
    double AutoTime = 0;
    double UnitMS = 0, GameMS = 0, RenderMS = 0, GpuMS = 0;
    int ReviewIndex = -1;
    UStaticMeshComponent *Arcs[FMatch::MaxPlayers][24]{};
    friend struct FPadSweep;
    FCommands Intent;
    FPadRaw PadRaw;
    FInputDisplay Inputs;
    FControlsPager ControlsPage;
    FCommands PollDirect();
    bool DebugHud = false;
    int ShotKey = -1, SkillKey = -1;
    void NamePop(float Scale, float Height, bool Right);
    V2 Focus{}, FollowTarget{}, FilteredGround{}, CameraVelocity{};
    bool TraceCamera = false;
    float SkillChanged[FMatch::MaxPlayers]{}, Fired[FMatch::MaxPlayers]{};
    bool WasSpent[FMatch::MaxPlayers]{};
    float ReadySince[FMatch::MaxPlayers]{}, BreathS=1.25f, SweepS=1.1f, SparkS=.9f, BurstS=.6f;
    UPROPERTY() TArray<TObjectPtr<class UTexture2D>> Portraits;
    FColor ReadyTint[FMatch::MaxPlayers];
    float GroundFilterS = .22f;
    float HeightM = 9, PitchDeg = 28, FovDeg = 54, DampingS = .32f, DeadZoneM = .42f;
    float PossessionFlash = 0, Impact[FMatch::MaxPlayers]{};
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PressureMeshes;
    float OrbitalSwish=-1;
    FVector SwishPoint{};
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Suction;
    TArray<FVector> BallTrail;
    FVector VisualBall{};
    FVector GripReleaseOffset{};
    int GripOwner=INDEX_NONE;
    float GripReleaseAge=-1;
    FVector TomahawkReleaseCm[FMatch::MaxPlayers]{};
    V2 RimApproach[FMatch::MaxPlayers]{};
    FVector FinishGripCm[FMatch::MaxPlayers]{};
    bool Descending = false;
    void Animate(int I, float Dt);
    void ReviewFrame();
    FCourtCamera CourtView;
    FCourtInput DirectSticks;
    ECourtCameraMode PendingCamera=ECourtCameraMode::Broadcast;
    FCameraBasis ActiveBasis() const;
    void SetCameraMode(ECourtCameraMode Mode);
    void TrackBehindPlay(float Dt);
    void ApplyDunkHighlight(float Dt);
#if WITH_EDITOR
    void DunkHighlightProof(int Case);
#endif
#if WITH_EDITOR
    void BehindPlayProof(float Dt);
    void MeasureCamera();
#endif
    FCourtHeadroom Headroom;
    FVector AirCameraEye(FVector Base, float Dt);
    void TrackCamera(float Dt);
    UStaticMeshComponent *Ball = nullptr;
    UStaticMeshComponent *Shape(int Kind, FVector Location, FVector Size, FColor Color, float Yaw = 0);
    void Court();
    void InstallGoals();
    void AnimateGoal(float Dt);
    UPROPERTY() TArray<TObjectPtr<class UPoseableMeshComponent>> Goals;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Dust;
    UPROPERTY() TArray<TObjectPtr<class UPoseableMeshComponent>> RigParts;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Debris;
    FOffBallHands HandsLayer;
    FPaintPair PaintPair;
    void RepairGoal();
    FGoalRock Rock;
    float GoalAge=-1, MonsterPowerM=5;
    int GoalSide=0;
    bool DunkHit=false,Monster=false;
    void TickMatch(float Dt, FCommands Input);
    void Pose(float Dt);
    void Record();
    FPlayHighlights Highlights;
    int ActivePower = -1;
    // UHT stores reflected offsets in uint16. Keep the large plain match last.
    FMatch M;
};
