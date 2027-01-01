#pragma once
#include "CoreMinimal.h"
#include "CourtHeight.h"
#include "UltimateTiming.h"
#include "HiddenRatings.h"
#include "HeroStyle.h"
#include "ChargeRules.h"
#include "TrioMotion.h"
#include <cmath>

// Opt in per action. An unconfigured row keeps the ordinary reaction rules.
struct FBlockOverride
{
    bool Late=false;
    float LiftScale=1;
    float ReachScale=1;
    float ClosingMps=0;
};

// Starts only. Keep the rule with its card when a different player equips it.
struct FUltimateActivation
{
    enum class EPossession : uint8 { Unspecified, Either, Offense, Defense, Invalid };
    enum class ERole : uint8 { Any, Ballhandler, OffBall };
    enum class EZone : uint8 { Anywhere, Frontcourt, Paint, InsideArc, StrictInsideArc, OutsideArc, Inherit };
    enum class EBasket : uint8 { Attacking, Opponent, Own };

    EPossession Possession = EPossession::Unspecified;
    ERole Role = ERole::Any;
    EZone Zone = EZone::Anywhere;
    float MinM = 0;
    float MaxM = 0; // Zero leaves the upper distance open.
    EBasket Basket = EBasket::Attacking;
    float ArcMarginM = 0;
    float MaxBeyondM = 0;
    EZone ManualZone = EZone::Inherit;

    bool Configured() const { return Possession != EPossession::Unspecified; }
    bool Valid() const
    {
        if (!Configured())
            return Role==ERole::Any && Zone==EZone::Anywhere && Basket==EBasket::Attacking &&
                ManualZone==EZone::Inherit && MinM==0 && MaxM==0 && ArcMarginM==0 && MaxBeyondM==0;
        return Possession<=EPossession::Defense && Role<=ERole::OffBall && Basket<=EBasket::Own &&
            Zone<EZone::Inherit && ManualZone<=EZone::Inherit &&
            !(Possession==EPossession::Defense && Role==ERole::Ballhandler) &&
            std::isfinite(MinM) && std::isfinite(MaxM) && std::isfinite(ArcMarginM) && std::isfinite(MaxBeyondM) &&
            MinM>=0 && MaxM>=0 && (MaxM==0 || MaxM>=MinM) && ArcMarginM>=0 && MaxBeyondM>=0 &&
            (Zone==EZone::OutsideArc || (ArcMarginM==0 && MaxBeyondM==0));
    }
};

struct FAthleteRow
{
    FHeroStyle Style;
    FHiddenRatings Hidden;
    // The body, strong hand and LT signature moves (ids from [SigMoves] in DefaultGame.ini).
    bool ForwardRig = false;
    bool LeftHanded = false;
    FName SigX;
    FName SigA;
    FName SigB;
    FName SigY;
    // Unassigned for walk-ons. The bake binds both textures from this one identity.
    FName StarArchetype;
    FString JerseyNumber;
    int32 HeightInches=0;
    float UltimatePokeStartS {};
    float UltimatePokeEndS {};
    bool UltimateMirrored {}; // Fades to the other side.
    FString UltimatePrimary {};
    FUltimateActivation UltimateActivation {};
    FUltimateTiming UltimateTiming;
    float Tier1Gain {};
    float UltimateMinM {};
    float UltimateMaxM {};
    float UltimatePlantExtraM {}; // Additional gather and takeoff radius for the caller only.
    float UltimateRelayS {};
    float UltimateCatchS {};
    float CinemaRate {};
    float CinemaSlowWallS {};
    float BreakRadiusM {};
    float BreakResetWallS {};
    float BreakHoldWallS {};
    float BreakGetUpS {};
    float UltimateArcM {};
    float UltimateDriftS {};
    float UltimateApexReleaseS {};
    float UltimateWaveM {};
    float MoveTravelM {};
    float CinemaSlowAtS {};
    float CinemaWaveWallS {};
    float UltimateMinLateralM {};
    float UltimateGetUpS {};
    float UltimateRangeM {};
    float UltimateHitS {};
    float MoveSpeedMps {};
    float CinemaBeatWallS {};
    float MoveDot {};
    float MoveReachM {};
    FString UltimateAnswers {};
    float UltimateMinLengthM {};
    float UltimateThreatM {};
    float MoveRangeM {};
    float MoveAngleDeg {};
    float UltimatePartnerRimM {};
    bool UltimatePartnerScores {};
    float MoveDistanceM {};
    float UltimateWindowS {};
    float UltimateTakeoffS {};
    float MoveReturnS {};
    float MoveRadiusM {};
    float MoveRecoveryS {};
    float UltimateArmS {};
    float MovePlantS {};
    float MoveSpeedScale {};
    float UltimateLeadM {};

    FName Id {};
    const FHiddenRatings& Ratings() const { return Hidden; }
    int CourtInches() const
    {
        const int Inches=Ratings().CourtInches;
        return Inches>0 ? Inches : HeightInches;
    }
    // Compare actual players on the court. A missing measurement on
    // either side gives no height advantage in either direction.
    int InchesOver(const FAthleteRow& Other) const
    {
        return CourtHeight::Difference(CourtInches(),Other.CourtInches());
    }
    // Use the current mark for a seal and the other cutter for a pick.
    bool InteriorFit(const FAthleteRow* Other) const
    {
        return Power>=70 || (Other && InchesOver(*Other)>=3);
    }
    int InsideShot() const { const auto& R=Ratings(); return R.Zone(R.Close,Finish,R.BaseFinish); }
    int MidShot() const { const auto& R=Ratings(); return R.Zone(R.Mid,Range,R.BaseRange); }
    int ArcShot() const { const auto& R=Ratings(); return R.Zone(R.Long,Range,R.BaseRange); }
    int BestJumper() const { return FMath::Max(MidShot(),ArcShot()); }
    // Which passive the player holds. Dealt like an Ultimate, so None in base play.
    const FName& SkillKit() const { return SignatureClip; }
    FName Archetype {};
    FName Tier1StatA {};
    FName Tier1StatB {};
    int32 Pace {};
    int32 Handle {};
    bool UseRatedHandle {};
    bool AppliesHandlePenalty(bool forward) const { return forward && !UseRatedHandle; }
    int32 Finish {};
    int32 Range {};
    int32 Steal {};
    int32 Block {};
    int32 Vertical = 50;
    float VerticalBonusM() const {
        return (FMath::Clamp(Vertical,0,99)-50)*(.45f/49.f);
    }
    int32 Power {};

    float PosterEdge(const FAthleteRow& Defender) const
    {
        return FMath::Clamp(.25f*(Power-Defender.Power)+.15f*(Finish-60),-12.f,12.f);
    }
    float ContestBonus(bool Paint) const
    {
        return FMath::Clamp(.003f*((Paint ? Block : Steal)-60),-.10f,.10f);
    }
    int32 UltimateCost {};
    int32 UltimatePoints {};
    float UltimateRadiusM {};
    float UltimateTellS {};
    float UltimateFlightS {};
    // Animation keys stay stable when card copy changes.
    FName SignatureClip {};
    FName UltimateClip {};
    FString UltimateName {};
    FName Trigger;
    FString UltimateTrigger {};
    FString UltimateEffect {};
    FString UltimateCounterplay {};
    FBlockOverride MoveBlock;
    FBlockOverride UltimateBlock;
    FString ReplacesMove;
    FString DisplayName {};
    FString FullName {}; // Credits and biographies only.
    FString SignatureName {};
};

namespace HeroUI
{
    inline FString DisplayName(const FAthleteRow& Hero,bool Uppercase=true)
    {
        if (!Uppercase) return Hero.DisplayName;
        return Hero.DisplayName.ToUpper().Replace(TEXT("\u00e8"),TEXT("\u00c8"),ESearchCase::CaseSensitive);
    }
}

struct FHoopsDecision
{
    float Hz{};
    float PerceptionS{};
    float MinHoldS{};
    float SwitchGain{};
    float RolloutS{};
    float RolloutStepS{};
    float ReleaseMarginS{};
    float ArrivalM{};
    float SprintBeyondM{};
    float SprintReserve{};
    float RatingScale{};
};

struct FHoopsDrive
{
    float PowerEdge{};
    float TurboEdge{};
    float CushionM{};
    float ApproachS{};
    float HipRoomM{};
    TArray<float> AnglesDeg{};
    float PlantBufferM{};
    float BoundaryBufferM{};
    float FullSpaceM{};
    float ValueBase{};
    float ValueProgress{};
    float ValueClearance{};
    float ValueWeakMark{};
    float ValueFinish{};
    float ValueScreen{};
    float ValueCreateSkill{};
    float ValueReset{};
    float CrossMinPct{};
    float BaitStopM{};
    float BaitMaxS{};
    float CrossMaxPerTouch{};
    float MoveMinHandle{};
    float EliteHandle{};
    float MoveLossCost{};
    float MoveLowScale{};
    float MoveMidScale{};
    float MoveEliteScale{};
    float TrapGain{};
    float ChainMaxMoves{};
    float ChainGain{};
    float RangeWeight{};
    float FinishWeight{};
    float PowerWeight{};
    float TurboWeight{};
    float PassWeight{};
    float MovePointsPerM{};
    float DriveTimeCost{};
    float ChainHandle{};
    float MoveGainM{};
    float MoveNoviceGainM{};
    float MoveSideMin{};
    float HelpCorridorM{};
    float MoveProgressWeight{};
    float MoveSpaceWeight{};
    float MoveMaxGapM{};
};

struct FHoopsShot
{
    TArray<float> EvByTimeS{};
    float DesperationBelowS{};
    float OrdinaryThreeMaxM{};
    float MinThreeP{};
    float LateMinThreeP{};
    float BlockRisk{};
    float FinishHoldS{};
    float FinishPreference{};
    float OpenPreference{};
    float LateGameS{};
    float BestLookByS{};
    float LastReleaseBufferS{};
};

struct FHoopsPass
{
    float OpenM{};
    float PressureM{};
    float RiskBufferM{};
    float MaxRisk{};
    float AheadM{};
    float BreakAdvantageS{};
    float OutletWindowS{};
    float CatchReachM{};
    float ReturnLockS{};
    float ValueOpen{};
    float ValuePressure{};
    float ValueCut{};
    float ValueCreateSkill{};
    float ValueFlightPerS{};
    float OopAppetite{};
    float OopMinForecast{};
    float OopReadHz{};
    float OopSoftCap{};
};

struct FHoopsPartner
{
    float SetRangeM{};
    float ProbeS{};
    float SwingS{};
    float AttackS{};
    float PopEdge{};
    TArray<float> SpotsMCorner{};
    TArray<float> SpotsMWing{};
    TArray<float> SpotsMTop{};
    TArray<float> SpotsMDunker{};
    float SpaceM{};
    float LaneClearM{};
    float HoldS{};
    float LeakWidthM{};
    float DenyLaneM{};
    float DenyLeadM{};
    float DenyS{};
    float WatchS{};
    float CutS{};
    float CutCooldownS{};
    float CoveredS{};
    float VOutM{};
    float VOutS{};
    float VInM{};
    float VInS{};
    float CallClearS{};
    float CallS{};
    float CallCooldownS{};
    float ScreenForwardM{};
    float ScreenSideM{};
    float ApproachS{};
    float SetFeetS{};
    float ScreenHoldS{};
    float ScreenCooldownS{};
    float HipTimeS{};
    float OutletDepthM{};
};

struct FHoopsDefense
{
    float SwitchM{};
    float MatchWeightS{};
    float ShooterGapM{};
    float LowGapM{};
    float FakeChance{};
    float FakeHoldS{};
    float FakePower{};
    float FakeFreshFuel{};
    float FakePowerBonus{};
    float FakeTiredScale{};
    float BiteChance{};
    float BiteGuardPivot{};
    float BiteGuardSlope{};
    float BiteThreatRange{};
    float BiteThreatBonus{};
    float BiteMin{};
    float BiteMax{};
    float TiredDriveBonus{};
    float BravadoChallengeRate = .85f;
    float CloseoutDistanceM{};
    float AngleStrength{};
    float CushionM{};
    float PaceExtraM{};
    float HandleExtraM{};
    float ShooterTrimM{};
    float ShooterRange{};
    float MinCushionM{};
    float RecoveredM{};
    float RecoverErrorM{};
    float CloseoutGapM{};
    float DenyFraction{};
    float HelpInM{};
    float HelpOutM{};
    float HelpDepthM{};
    float HelpMaxS{};
    float HelpCooldownS{};
    float BoxOffsetM{};
};

struct FHoopsAbility
{
    float PrimeFraction{};
    float ClutchHoldMaxS{};
    float MeterStart{};
    float MeterCost{};
    float MeterBankOverflow{};
    float MeterRechargeDelayS{};
    float MeterShared{};
    float MeterMake{};
    float MeterAssist{};
    float MeterPerfect{};
    float MeterStop{};
    float MeterDefensiveBoard{};
    float MeterForcedStumble{};
    float MeterAssistWindowS{};
};

struct FHoopsVerification
{
    float LengthS{};
    float SimulationHz{};
    float Seed{};
    float SnapToleranceM{};
};

struct FHoopsSharedReference
{
    float MovementSprint{};
    float MovementAccelMps2{};
    float MovementDampingPerS{};
    float MovementSmallDeltaMps{};
    float MovementTurnDegPerS{};
    float ClockPossessionS{};
    float ClockOffensiveBoardS{};
    float ShotBankPct{};
    TArray<float> ShotBankDistanceM{};
    TArray<float> ShotBankAngleDeg{};
    float ShotLayBasePct{};
    float ShotLayScale{};
    float ShotLayContestMax{};
    float ShotLayContestMin{};
    float ShotLayContestPivot{};
    float ShotLayContestSlope{};
    float ShotLayDistanceM{};
    float ShotLayPerM{};
    float ShotLayMaxPct{};
    float PassLeadS{};
    float PassLeadCapM{};
    float PassMinFlightS{};
    float PassSpeedMpsChest{};
    float PassSpeedMpsBounce{};
    float PassSpeedMpsLob{};
    TArray<float> PassChest{};
    TArray<float> PassBounce{};
    TArray<float> PassLob{};
    TArray<float> PassJumpLob{};
    float CrossMinPct{};
};

struct FHandleBand
{
    int32 From=0;
    int32 Through=0;
    float StartPct=0;
    float EndPct=0;
};

struct FHandleBranch
{
    FName Source;
    FName Destination;
    float DurationS=0;
    float ResumeS=0;
    TArray<FVector2D> GuardRoot;
    TArray<FVector2D> ForwardRoot;
    FVector2D Sample(bool Forward,float Age) const
    {
        const auto& Track=Forward ? ForwardRoot : GuardRoot;
        const float Frame=FMath::Clamp(Age/DurationS,0.f,1.f)*(Track.Num()-1);
        const int N=FMath::FloorToInt(Frame);
        return FMath::Lerp(Track[N],Track[FMath::Min(N+1,Track.Num()-1)],Frame-N);
    }
};

struct FMoveTiming
{
    float DurationS=0;
    float GatherS=0;
    float SetupBounceS=0;
    FVector2D SpinExitM{};
    float FumbleS=0;
    float SellS=0;
    float BiteAtS=0;
    float BiteStart(float PlantS) const { return FMath::Max(SellS,BiteAtS-PlantS); }
    float ChainCancelStartS=0;
    float ChainCancelEndS=0;
    FVector ExitMps{};
    FVector FumbleSpawn{};
    FVector ForwardSpawn{};
    float BallRadiusM=0;
    float BounceRestitution=0;
    FName FumbleClip;
    float FumbleDurationS=0;
    // Legacy handle clips transfer hands. TimingV2 imports this from the take.
    bool bSwitchesHand=true;
    float BreakResolveS=0;
    float FirstExposureSStart=0;
    float FirstExposureSEnd=0;
    float RepeatExposureSStart=0;
    float RepeatExposureSEnd=0;
    float LayTime=0;
    float LaneOpenS=.18f;
    float ClipDurationS=0;
    float ReleaseS=0;
    TArray<FVector2D> Root;

    // Coordinates along and perpendicular to the intended displacement.
    FVector2D Travel(float Seconds) const
    {
        const float U=FMath::Clamp(Seconds/(ReleaseS>0 ? LayTime : DurationS),0.f,1.f);
        if (Root.IsEmpty()) return FVector2D(U,0);
        const float Sample=U*(Root.Num()-1);
        const int A=FMath::FloorToInt(Sample);
        return FMath::Lerp(Root[A],Root[FMath::Min(A+1,Root.Num()-1)],Sample-A);
    }
    float Progress(float Seconds) const { return Travel(Seconds).X; }
};

struct FStepBackProfile
{
    FName Clip;
    bool LeftPush=false;
    bool Staggered=false;
    float HopStartS=0;
    float LandS=0;
    float ShotReleaseS=0;
    float ContactS=0;
    float DurationS=0;
    float HopDistanceM=0;
    FVector2D HopDisplacementM{};
    TArray<FVector> Root;
    FVector GuardSocket{};
    FVector ForwardSocket{};
    float GatherScale=1;
    float AuthoredAge(float Age) const
    {
        const float Gather=FMath::Min(Age,HopStartS);
        return Gather/GatherScale+(Age-Gather);
    }
    FVector Sample(float Age) const
    {
        const float Frame=FMath::Clamp(AuthoredAge(Age)/AuthoredAge(DurationS),0.f,1.f)*(Root.Num()-1);
        const int K=FMath::FloorToInt(Frame);
        return FMath::Lerp(Root[K],Root[FMath::Min(K+1,Root.Num()-1)],Frame-K);
    }
};

struct FDefenderReaction
{
    float WrongPlantS=0;
    float RecoverStart=0;
    float RecoverEnd=0;
    TArray<FVector> Root;
    FVector Sample(float Age) const
    {
        const float Frame=FMath::Clamp(Age/RecoverEnd,0.f,1.f)*(Root.Num()-1);
        const int K=FMath::FloorToInt(Frame);
        return FMath::Lerp(Root[K],Root[FMath::Min(K+1,Root.Num()-1)],Frame-K);
    }
};

// Visual responses have Court markers but no gameplay root or recovery lock.
struct FDefenderVisual
{
    FName Clip;
    TMap<FName,float> Cues;
};

struct FDefenderReads
{
    float HandleMargin=0;
    float AnkleBreakerPct=0;
    float FakeSideSpeedMps=0;
    float LateralDotMin=0;
    TArray<FName> Beaten;
    TArray<FName> TotallyBit;
    TArray<FName> Euro;
    TMap<FName,FDefenderReaction> Profiles;
    TMap<FName,FDefenderVisual> Visual;
};

struct FSpinRules
{
    bool Enabled=true;
    float ArcDeg=0;
    float MaxS=0;
    float FlickBufferS=0;
    float ArrowGapS=0;
    float Neutral=0;
    float StraightDeg=0;
    float ReverseToleranceDeg=0;
    float MaxStepDeg=0;
    float MarkCorrectionDeg=0;
    TArray<FName> Clockwise;
    TArray<FName> Counter;
};

struct FCourtRules
{
    int32 Schema = 0;
    FChargeRules Specials;
    FSpinRules Spin;
    FDefenderReads DefenderReads;
    float HandleMoveTimeScale=1;
    void InitializeMoveTiming();
    TMap<FName,FStepBackProfile> StepBacks;
    float StepStickMinimum=0;
    float StepAwayDot=0;
    float StepSideDeadZone=0;
    float StaggeredSpeedMps=0;
    TArray<FHandleBand> HandleBands;
    float FumbleGravity=0;
    float FumbleFreeS=0;
    TSet<FName> FumbleClips;
    TMap<FName,FHandleBranch> HandleBranches;
    TMap<FName,FMoveTiming> MoveTiming;
    TMap<FName,FTrioTiming> Trio;
    FMoveTiming DefaultTiming;
    FHoopsDecision Decision;
    FHoopsDrive Drive;
    FHoopsShot Shot;
    FHoopsPass Pass;
    FHoopsPartner Partner;
    FHoopsDefense Defense;
    FHoopsAbility Ability;
    FHoopsVerification Verification;
    FHoopsSharedReference SharedReference;
    float Cone = .5f;
    float Gap = .80f;
    float PlantSpeed = .5f;
    float PlantTime = .25f;
    float Stumble = .4f;
    float Separate = 1.2f;
    float Poke = .12f;
    float Exposure = .30f;
    float Slow = .35f;
    float Fake = .15f;
    float AssistTime = 3;
    float Crash = 8;
    float Outlet = 5;
    float Retreat = .60f;
    float TeamDelay = 2;
    float Sparks = .3f;
    float Trail = .25f;
    float Denial = .6f;
    float BankLift = 1.0f;
    int32 MeterMax = 100;
    int32 Shared = 5;
    int32 MakeAward = 25;
    int32 AssistAward = 20;
    int32 PerfectAward = 10;
    int32 StopAward = 25;
    int32 BoardAward = 15;
    int32 ChargeAward = 10;
    float Length = 24.0f;
    float Width = 14.0f;
    float RimInset = 1.5f;
    float RimHeight = 3.05f;
    float Arc = 6.0f;
    float Inside = 2.0f;
    float Outside = 3.0f;
    float Regulation = 90.0f;
    float Possession = 12.0f;
    float SecondChance = 6.0f;
    float Inbound = 1.0f;
    float MaxTurbo = 100.0f;
    float SprintCost = 20.0f;
    float Regen = 15.0f;
    float RegenDelay = 0.75f;
    float Sprint = 1.3f;
    float Speed = 4.0f;
    float PaceScale = 0.03f;
    float PassSpeed = 14.0f;
    float DunkRadius = 5.5f;
    float DunkCost = 20.0f;
    float DunkTime = 0.9f;
    float LandingBlend = .20f;
    float RoofZone = 3.0f;
    float MaxHold = 0.95f;
    float Perfect = 0.55f;
    float Window = 0.06f;
    float Late = 0.15f;
    float Close = 3.0f;
    float BaseMake = 35.0f;
    float RatingScale = 0.6f;
    float Bonus = 12.0f;
    float Penalty = 20.0f;
    float Deep = 12.0f;
    float Contest = 20.0f;
    float ContestRadius = 1.4f;
    float MinMake = 5.0f;
    float MaxMake = 100.0f;
    float Jump = 0.65f;
    float Land = 0.3f;
    float BlockStart = 0.15f;
    float BlockEnd = 0.45f;
    float Reach = 0.7f;
    float BlockScale = 0.005f;
    float BlockPowerScale = 0.003f;
    float Rebound = 1.2f;
    float StealRange = 1.3f;
    float Miss = 0.55f;
    float Intercept = 0.35f;
    float InterceptScale = 0.006f;
    float InputMin = 0.45f;
    float TravelM = 0.9f;
    float DurationS{};
    float CooldownS = 0.8f;
    float TargetRangeM = 1.65f;
    float BreakBasePct = 45.0f;
    float HandleMinusGuardScale = 0.65f;
    float BreakMinPct = 10.0f;
    float BreakMaxPct = 80.0f;
    float RepeatPenaltyPoints = 30.0f;
    float RepeatMinPct = 10.0f;
    float RepeatMaxPct = 80.0f;
    float ResetGapS = 1.8f;
    float IdleResetS = 2.0f;
    float IdleMaxMps = 0.2f;
    float RepeatPokeRangeM = 1.65f;
    float RepeatPokeHalfAngleDeg = 80.0f;
    float BreakResolveS{};
    float StumbleS = 0.35f;
    float StumbleSpeedScale = 0.25f;
    float BonusStepM = 0.45f;
    float BonusStepS = 0.12f;
    float FirstExposureSStart = 0.15f;
    float FirstExposureSEnd = 0.25f;
    float RepeatExposureSStart = 0.05f;
    float RepeatExposureSEnd = 0.38f;
    float ReadTime = 0.15f;
    float FakeTime = 0.32f;
    float Under = 1.25f;
    float BigRadius = 3.2f;
    float SmallRadius = 1.85f;
    float OpenGap = 1.75f;
    float Lane = 1.1f;
    float DriveSpeed = 1.5f;
    float FadeTravel = 0.75f;
    float FadeTime = 0.3f;
    float FadePenalty = 16.f;
    float FadeReach = .45f;
    float FadeSpecialPenalty = 10.f;
    float FadeSpecialReach = .8f;
    float LayTime = 0.38f;
    float LayTravel = 1.65f;
    float LayFlight = 0.5f;
    float HandRange = 1.85f;
    float PalmTime = 0.35f;
    float LobSpeed = 9.5f;
    float BounceSpeed = 11.5f;
    float SealTime = 0.12f;
    float SealBonus = 20.0f;
    float PairRange = 1.6f;
    float Guide = 0.18f;
    float HeightEdge = 0.35f;
    float ImpactHold = 0.24f;
    float Recovery = 0.4f;
    float RailCount = 3.0f;
    float RailBoost = 25.0f;
    float Freeze = 0.15f;
    float Dilation = 0.3f;
    float Help = 3.0f;
    float Body = 0.62f;
    float JumpLift = .95f;
    float JumpSpeed = 3.0f;
    float ShotTime = 0.82f;
    float ShotLift = 2.1f;
    float BounceTime = 0.68f;
    float BounceRange = 2.3f;
    float Hand = 2.25f;
    float Pressure = 1.75f;
    float Open = 2.2f;
    float Wing = 4.0f;
    float Notice = 1.15f;
    float Shake = 0.18f;
    float Flash = 0.22f;
    float PassHeight = 1.35f;
    float InboundHeight = 1.3f;
    float HandOffset = .25f;
};

// The host owns the active roster and quick-match rules for one process.
namespace RimBridge {
class RosterTable {
    std::unordered_map<int32, FAthleteRow> rows;
    TArray<FName> names;
public:
    void AddRow(FName name, const FAthleteRow& row) {
        if (rows.insert_or_assign(name.RawIndex(), row).second) names.Add(name);
    }
    FAthleteRow* FindRow(FName name) {
        auto it = rows.find(name.RawIndex());
        return it == rows.end() ? nullptr : &it->second;
    }
    const FAthleteRow* FindRow(FName name) const {
        auto it = rows.find(name.RawIndex());
        return it == rows.end() ? nullptr : &it->second;
    }
    // File order. A Start without a lineup plays the first six.
    TArray<FName> GetRowNames() const { return names; }
};
inline std::unique_ptr<RosterTable> GRosterTable;
inline std::unique_ptr<FCourtRules> GRules;
}
