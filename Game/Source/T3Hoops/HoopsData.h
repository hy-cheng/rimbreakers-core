#pragma once
#include "CoreMinimal.h"
#include "UltimateTiming.h"
#include "HiddenRatings.h"
#include "HeroStyle.h"
#include "ChargeRules.h"
#include "TrioMotion.h"

// Opt in per action. An unconfigured row keeps the ordinary reaction rules.
struct FBlockOverride
{
    bool Late=false;
    float LiftScale=1;
    float ReachScale=1;
    float ClosingMps=0;
};

struct FAbilityCopy
{
    FString ShortDesc;
    FString LongDesc;
    FString UseWhen;
};

struct FAthleteRow
{
    FHeroStyle Style;
    FHiddenRatings Hidden;
    // Unassigned for walk-ons. The bake binds both textures from this one identity.
    FName StarArchetype;
    FString JerseyNumber;
    int32 HeightInches=0;
    FAbilityCopy SignatureCopy;
    FAbilityCopy UltimateCopy;
    float Version {};
    FString SignatureParameter {};
    float UltimatePokeStartS {};
    float UltimatePokeEndS {};
    bool UltimateGuaranteed {};
    bool UltimateMirrored {}; // Fades to the other side.
    FString UltimatePrimary {};
    FUltimateTiming UltimateTiming;
    float Tier1Gain {};
    float SkillShotClockS {};
    FString SignatureArchetype {};
    FString SignatureAI {};
    float SignaturePoints {};
    float SignatureFlightS {};
    float SignatureCircleS {};
    FString SignatureSpectacle {};
    FString SignatureCounterplay {};
    float SignatureBudget {};
    float SignatureImpact {};
    float SignatureReliability {};
    float SignatureDurationFactor {};
    float SignatureAreaFactor {};
    float SignatureCounterCost {};
    float SignatureSetupCost {};
    FString UltimateArchetype {};
    float UltimateMinM {};
    float UltimateMaxM {};
    FString UltimateAI {};
    float UltimateRelayS {};
    float UltimateCatchS {};
    FString UltimateSpectacle {};
    float UltimateBudget {};
    float UltimateImpact {};
    float UltimateReliability {};
    float UltimateDurationFactor {};
    float UltimateAreaFactor {};
    float UltimateCounterCost {};
    float UltimateSetupCost {};
    FString MoveName {};
    FString MoveArchetype {};
    float MoveInwardMps {};
    float MoveTargetM {};
    FString MoveTrigger {};
    FString MoveAI {};
    FString MoveEffect {};
    FString MoveSpectacle {};
    FString MoveCounterplay {};
    float MoveBudget {};
    float MoveImpact {};
    float MoveReliability {};
    float MoveDurationFactor {};
    float MoveAreaFactor {};
    float MoveCounterCost {};
    float MoveSetupCost {};
    float KitBudget {};
    float CinemaRelayS {};
    float CinemaFlightS {};
    float CinemaLiftM {};
    float CinemaCatchS {};
    float CinemaRate {};
    float CinemaSlowWallS {};
    float CinemaSpinDeg {};
    float BreakRadiusM {};
    float BreakHitWallS {};
    float BreakSagM {};
    float BreakDetachWallS {};
    float BreakFloorWallS {};
    float BreakClearWallS {};
    float BreakResetWallS {};
    float BreakHoldWallS {};
    float BreakGetUpS {};
    float BreakInboundS {};
    float GlobalSlowImmunityS {};
    float GlobalBoardCapM {};
    float GlobalPassCapMps {};
    float GlobalRatingCap {};
    float GlobalTurboCap {};
    float GlobalMeterDelayS {};
    bool GlobalBankOverflow {};
    float GlobalPokeReachM {};
    float GlobalPokeAngleDeg {};
    float GlobalPokeContactS {};
    float GlobalWhiffS {};
    float GlobalDefenseCastS {};
    float GlobalUltCost {};
    float GlobalSkillCost {};
    float SkillPlantS {};
    float SignatureRadiusM {};
    float SignaturePredictS {};
    float SignatureCenterS {};
    float SignatureStepM {};
    float SignatureAngleDeg {};
    float SignatureTravelS {};
    FString UltimateMode {};
    FString UltimateKnockdown {};
    bool UltimateBreakHoop {};
    bool UltimateNewVFX {};
    float UltimateArcM {};
    float UltimateDriftS {};
    float UltimateApexReleaseS {};
    float UltimateWaveM {};
    float MoveTravelM {};
    float CinemaRiseS {};
    float CinemaHangS {};
    float CinemaSlowAtS {};
    float CinemaApexReleaseS {};
    float CinemaDriftS {};
    float CinemaWaveWallS {};
    float SkillDurationS {};
    float SignatureMinM {};
    float SignatureMaxM {};
    float SignatureGlassFraction {};
    float UltimateMinLateralM {};
    float UltimatePanelS {};
    float UltimateGlassS {};
    float UltimateIronS {};
    float MoveMinM {};
    float MoveMaxM {};
    float MoveMinDeg {};
    float MoveMaxDeg {};
    float MoveGlassFraction {};
    float MoveChancePp {};
    float SkillLimit {};
    float SignatureTellS {};
    float SignatureBiteM {};
    float SignatureSpeedScale {};
    float UltimateFallS {};
    float UltimateGetUpS {};
    float UltimateGuardAfterUpS {};
    float UltimateRangeM {};
    float UltimateHitS {};
    float MoveSpeedMps {};
    float MoveRecoilM {};
    float MoveStumbleS {};
    float MoveResetM {};
    float CinemaBeatWallS {};
    float CinemaCutWallS {};
    float CinemaSlowAtWallS {};
    float SignatureReachM {};
    float MoveDot {};
    float MoveReachM {};
    float MoveStartS {};
    float MoveEndS {};
    float SignatureRecoveryS {};
    FString UltimateAnswers {};
    float UltimateMinLengthM {};
    bool UltimateNeedsReceiver {};
    float CinemaOutletWallS {};
    float UltimateThreatM {};
    bool UltimateNeedsPlant {};
    float MoveSetS {};
    float MoveRank {};
    float CinemaHitWallS {};
    float SkillRangeM {};
    float SkillHoldS {};
    float SignatureRangeM {};
    float SignatureMarkM {};
    float SignatureLoadS {};
    float SignatureReleaseS {};
    float MoveRangeM {};
    float MoveAngleDeg {};
    FString CinemaVoice {};
    FString CinemaPalette {};
    float SignatureSpeedMps {};
    float SignatureOopM {};
    float UltimatePartnerRimM {};
    bool UltimatePartnerScores {};
    float MoveDistanceM {};
    float SignatureWindowS {};
    float UltimateWindowS {};
    float UltimateInwardMps {};
    bool UltimateOwnHalf {};
    float UltimateTakeoffS {};
    float SignatureRiseS {};
    float SignatureApexM {};
    float SignatureFallS {};
    float UltimateMidlineM {};
    float UltimatePlantS {};
    float UltimateApexM {};
    float UltimateApexS {};
    float MoveReturnS {};
    float SignatureDurationS {};
    float SignatureContestPp {};
    float SignatureBrakeM {};
    float MoveRadiusM {};
    float SignatureMissS {};
    bool UltimateNeedsTrail {};
    float MoveRecoveryS {};
    float SignatureHelpM {};
    float SignatureSlowPct {};
    float UltimateHelpM {};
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
    int InsideShot() const { const auto& R=Ratings(); return R.Zone(R.Close,Finish,R.BaseFinish); }
    int MidShot() const { const auto& R=Ratings(); return R.Zone(R.Mid,Range,R.BaseRange); }
    int ArcShot() const { const auto& R=Ratings(); return R.Zone(R.Long,Range,R.BaseRange); }
    int BestJumper() const { return FMath::Max(MidShot(),ArcShot()); }
    FName SignatureKit {};
    // Which regular skill and passive the player holds. Dealt like an Ultimate, so None in base play.
    const FName& SkillKit() const { return SignatureClip; }
    bool MidrangeFade() const { return UltimatePrimary=="DoubleSpinFade" && Ratings().PullUp>=90; }
    FName Archetype {};
    FName SkillType {};
    FName SignatureUnit {};
    FName SkillUnit {};
    FName Tier1StatA {};
    FName Tier1StatB {};
    int32 Pace {};
    int32 Handle {};
    int32 StatBudget {};
    bool UseRatedHandle {};
    bool AppliesHandlePenalty(bool forward) const { return forward && !UseRatedHandle; }
    int32 RatingBudget() const { return StatBudget ? StatBudget : (SignatureKit.IsNone() ? 420 : 430); }
    int32 Finish {};
    int32 Range {};
    int32 Steal {};
    int32 Block {};
    int32 Power {};

    float PosterEdge(const FAthleteRow& Defender) const
    {
        return FMath::Clamp(.25f*(Power-Defender.Power)+.15f*(Finish-60),-12.f,12.f);
    }
    float ContestBonus(bool Paint) const
    {
        return FMath::Clamp(.003f*((Paint ? Block : Steal)-60),-.10f,.10f);
    }
    int32 SignatureCost {};
    int32 SignatureUsesPerPossession {};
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
    FBlockOverride SignatureBlock;
    FBlockOverride UltimateBlock;
    float SignatureValue {};
    float SkillValue {};
    float Tier3SignatureValue {};
    FString ReplacesMove;
    FString DisplayName {};
    FString FullName {}; // Credits and biographies only.
    FString Personality {};
    FString Playstyle {};
    FString SignatureName {};
    FString SignatureInput {};
    FString SignatureEffect {};
    FString SkillName {};
    FString SkillEffect {};
    FString TraitDesc {};
    FString Tier1 {};
    FString Tier2 {};
    FString Tier3 {};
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
    float DenyMaxM{};
    float DenyFraction{};
    float HelpInM{};
    float HelpOutM{};
    float HelpDepthM{};
    float HelpMaxS{};
    float HelpCooldownS{};
    float ReachSpacingS{};
    float PostWhiffRecoverS{};
    float BoxOffsetM{};
};

struct FHoopsAbility
{
    float SkillLossToleranceEV{};
    float PrimeFraction{};
    float ClutchFillS{};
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
    float Matches{};
    float LengthS{};
    float SimulationHz{};
    float Seed{};
    float LiveToleranceS{};
    TArray<FName> Lineup{};
    float SnapToleranceM{};
    float MaxSnaps{};
    float MaxSetDrives{};
    float MaxLowEV{};
    float MaxHopelessThrees{};
    float MaxMissedBreaks{};
    float MinBreakCompletion{};
    float MinTeamPoints{};
    float MaxMargin{};
    float MinSkillRate{};
    float MinUltPerTeam{};
    float TargetMedianWindowToFireS{};
    float SoftMedianSetupS{};
    float MaxSkippedUltWindows{};
};

struct FHoopsSharedReference
{
    float MovementBaseMps{};
    float MovementPaceScale{};
    float MovementSprint{};
    float MovementAccelMps2{};
    float MovementDampingPerS{};
    float MovementSmallDeltaMps{};
    float MovementTurnDegPerS{};
    float MovementSprintCostPerS{};
    float MovementPlantS{};
    float MovementPlantMaxMps{};
    float MovementGapM{};
    float MovementSeparationM{};
    float ClockPossessionS{};
    float ClockOffensiveBoardS{};
    float ClockHardCircuitS{};
    float ShotInside{};
    float ShotOutside{};
    float ShotUnderM{};
    float ShotCloseM{};
    float ShotArcM{};
    float ShotBasePct{};
    float ShotRatingScale{};
    float ShotDeepPerM{};
    float ShotContestPct{};
    float ShotContestM{};
    float ShotPalmM{};
    float ShotFaceDeg{};
    float ShotFadePct{};
    float ShotBankPct{};
    TArray<float> ShotBankDistanceM{};
    TArray<float> ShotBankAngleDeg{};
    float ShotRailBoost{};
    float ShotMinPct{};
    float ShotMaxPct{};
    float ShotPerfectS{};
    float ShotPerfectWindowS{};
    float ShotLateS{};
    float ShotBonusPct{};
    float ShotPenaltyPct{};
    float ShotReadS{};
    float ShotMaxHoldS{};
    float ShotLayBasePct{};
    float ShotLayScale{};
    float ShotLayLegacyBasePct{};
    float ShotLayLegacyScale{};
    float ShotLayContestMax{};
    float ShotLayContestMin{};
    float ShotLayContestPivot{};
    float ShotLayContestSlope{};
    float ShotLayDistanceM{};
    float ShotLayPerM{};
    float ShotLayMaxPct{};
    float ShotLayDelayS{};
    float ShotDunkS{};
    float ShotPowerCost{};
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
    float PassPickM{};
    float PassStealScale{};
    float PassOopM{};
    float PassInwardMps{};
    float CrossBasePct{};
    float CrossScale{};
    float CrossRepeatPenalty{};
    float CrossMinPct{};
    float CrossMaxPct{};
    float CrossTargetM{};
    float CrossRepeatS{};
    float CrossDurationS{};
    TArray<float> CrossFirstExposureS{};
    TArray<float> CrossRepeatExposureS{};
    float CrossRepeatPokeM{};
    float CrossRepeatAngleDeg{};
    float DefensePokeS{};
    float DefensePokeM{};
    float DefenseCatchExposureS{};
    float DefenseWhiffS{};
    float DefenseJumpS{};
    float DefenseLandS{};
    TArray<float> DefenseBlockS{};
    float DefenseReachM{};
    float DefenseBlockScale{};
    float DefensePowerScale{};
    float DefenseFadeScale{};
    float AbilitySkillCost{};
    float AbilityTellS{};
    TArray<float> AbilityTellExposureS{};
    float AbilityMarginCatchS{};
    TArray<float> AbilityCometM{};
    float AbilityRushRangeM{};
    float AbilityRoofZoneM{};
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
    TSet<FName> LeftHanded;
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
    float ChargeSpeed = 2;
    float Recoil = .35f;
    float Stumble = .4f;
    float Separate = 1.2f;
    float Poke = .12f;
    float Exposure = .30f;
    float Slow = .35f;
    float Protection = .55f;
    float RushWarn = .2f;
    float RushTime = .15f;
    float Fake = .15f;
    float CrossTime = .30f;
    float SlideTime = .25f;
    float CometMin = 7;
    float CometMax = 9;
    float CornerTime = .8f;
    float SatelliteMin = 8;
    float RivalNear = 1.5f;
    float SegmentMin = .2f;
    float AssistTime = 3;
    float CameraLag = .2f;
    float RimWeight = .4f;
    float SafeFraction = .8f;
    float CutDepth = 2;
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
    float DunkLift = 2.6f;
    float LandingBlend = .20f;
    float HudClearance = .16f;
    float LandingCue = 0.45f;
    float CatchWindow = 0.6f;
    float RoofZone = 3.0f;
    float RushRange = 2.5f;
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
    float Miss = 0.90f;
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
    float PokeContactS = 0.12f;
    float AiReactionS = 0.15f;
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
    float FadePenalty = 10.0f;
    float FadeReach = 0.8f;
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
    float TellStart = 0.3f;
    float TellEnd = 0.55f;
    float ScreenCooldown = 3.0f;
    float Recovery = 0.4f;
    float Immunity = 2.0f;
    float RailCount = 3.0f;
    float RailBoost = 25.0f;
    float Freeze = 0.15f;
    float Dilation = 0.3f;
    float Punch = 0.1f;
    float Help = 3.0f;
    float Body = 0.62f;
    float JumpLift = 1.25f;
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
    float Zoom = 39.0f;
    float CameraDistance = 18.0f;
    float CameraHeight = 14.0f;
    float StepSpeed = 10.0f;
    float PassHeight = 1.35f;
    float InboundHeight = 1.3f;
    float HandOffset = .25f;
    float WingDepth = .42f;
};

// The host owns the active roster and quick-match rules for one process.
namespace RimBridge {
class RosterTable {
    std::unordered_map<int32, FAthleteRow> rows;
    TArray<FName> names;
public:
    TArray<FName> Exhibition; // Six slots for a Start without a lineup. Empty means the first six rows.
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
    TArray<FName> GetRowNames() const { return names; }
};
inline std::unique_ptr<RosterTable> GRosterTable;
inline std::unique_ptr<FCourtRules> GRules;
}
