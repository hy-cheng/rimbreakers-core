#pragma once
#include "Commandlets/Commandlet.h"
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "UltimateTiming.h"
#include "HiddenRatings.h"
#include "ChargeRules.h"
#include "TrioMotion.h"
#include "HoopsData.generated.h"

// Opt in per action. An unconfigured row keeps the ordinary reaction rules.
USTRUCT()
struct FBlockOverride
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) bool Late=false;
    UPROPERTY(EditAnywhere) float LiftScale=1;
    UPROPERTY(EditAnywhere) float ReachScale=1;
    UPROPERTY(EditAnywhere) float ClosingMps=0;
};

USTRUCT()
struct FAbilityCopy
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) FString ShortDesc;
    UPROPERTY(EditAnywhere) FString LongDesc;
    UPROPERTY(EditAnywhere) FString UseWhen;
};

USTRUCT(BlueprintType)
struct FAthleteRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) bool bIsBoss=false;
    bool InPublicPool() const { return !bIsBoss; }
    // Unassigned for walk-ons. The bake binds both textures from this one identity.
    UPROPERTY(EditAnywhere) FName StarArchetype;
    UPROPERTY() TObjectPtr<class UTexture2D> StarBadge;
    UPROPERTY() TObjectPtr<class UTexture2D> StarFloor;
    UPROPERTY(EditAnywhere) FString JerseyNumber;
    UPROPERTY(EditAnywhere) int32 HeightInches=0;
    UPROPERTY(EditAnywhere) FAbilityCopy SignatureCopy;
    UPROPERTY(EditAnywhere) FAbilityCopy UltimateCopy;
    UPROPERTY(EditAnywhere) float Version {};
    UPROPERTY(EditAnywhere) FString SignatureParameter {};
    UPROPERTY(EditAnywhere) float UltimatePokeStartS {};
    UPROPERTY(EditAnywhere) float UltimatePokeEndS {};
    UPROPERTY(EditAnywhere) bool UltimateGuaranteed {};
    UPROPERTY(EditAnywhere) FString UltimatePrimary {};
    UPROPERTY() FUltimateTiming UltimateTiming;
    UPROPERTY(EditAnywhere) float Tier1Gain {};
    UPROPERTY(EditAnywhere) float SkillShotClockS {};
    UPROPERTY(EditAnywhere) FString SignatureArchetype {};
    UPROPERTY(EditAnywhere) FString SignatureAI {};
    UPROPERTY(EditAnywhere) float SignaturePoints {};
    UPROPERTY(EditAnywhere) float SignatureFlightS {};
    UPROPERTY(EditAnywhere) float SignatureCircleS {};
    UPROPERTY(EditAnywhere) FString SignatureSpectacle {};
    UPROPERTY(EditAnywhere) FString SignatureCounterplay {};
    UPROPERTY(EditAnywhere) float SignatureBudget {};
    UPROPERTY(EditAnywhere) float SignatureImpact {};
    UPROPERTY(EditAnywhere) float SignatureReliability {};
    UPROPERTY(EditAnywhere) float SignatureDurationFactor {};
    UPROPERTY(EditAnywhere) float SignatureAreaFactor {};
    UPROPERTY(EditAnywhere) float SignatureCounterCost {};
    UPROPERTY(EditAnywhere) float SignatureSetupCost {};
    UPROPERTY(EditAnywhere) FString UltimateArchetype {};
    UPROPERTY(EditAnywhere) float UltimateMinM {};
    UPROPERTY(EditAnywhere) float UltimateMaxM {};
    UPROPERTY(EditAnywhere) FString UltimateAI {};
    UPROPERTY(EditAnywhere) float UltimateRelayS {};
    UPROPERTY(EditAnywhere) float UltimateCatchS {};
    UPROPERTY(EditAnywhere) FString UltimateSpectacle {};
    UPROPERTY(EditAnywhere) float UltimateBudget {};
    UPROPERTY(EditAnywhere) float UltimateImpact {};
    UPROPERTY(EditAnywhere) float UltimateReliability {};
    UPROPERTY(EditAnywhere) float UltimateDurationFactor {};
    UPROPERTY(EditAnywhere) float UltimateAreaFactor {};
    UPROPERTY(EditAnywhere) float UltimateCounterCost {};
    UPROPERTY(EditAnywhere) float UltimateSetupCost {};
    UPROPERTY(EditAnywhere) FString MoveName {};
    UPROPERTY(EditAnywhere) FString MoveArchetype {};
    UPROPERTY(EditAnywhere) float MoveInwardMps {};
    UPROPERTY(EditAnywhere) float MoveTargetM {};
    UPROPERTY(EditAnywhere) FString MoveTrigger {};
    UPROPERTY(EditAnywhere) FString MoveAI {};
    UPROPERTY(EditAnywhere) FString MoveEffect {};
    UPROPERTY(EditAnywhere) FString MoveSpectacle {};
    UPROPERTY(EditAnywhere) FString MoveCounterplay {};
    UPROPERTY(EditAnywhere) float MoveBudget {};
    UPROPERTY(EditAnywhere) float MoveImpact {};
    UPROPERTY(EditAnywhere) float MoveReliability {};
    UPROPERTY(EditAnywhere) float MoveDurationFactor {};
    UPROPERTY(EditAnywhere) float MoveAreaFactor {};
    UPROPERTY(EditAnywhere) float MoveCounterCost {};
    UPROPERTY(EditAnywhere) float MoveSetupCost {};
    UPROPERTY(EditAnywhere) float KitBudget {};
    UPROPERTY(EditAnywhere) float CinemaRelayS {};
    UPROPERTY(EditAnywhere) float CinemaFlightS {};
    UPROPERTY(EditAnywhere) float CinemaLiftM {};
    UPROPERTY(EditAnywhere) float CinemaCatchS {};
    UPROPERTY(EditAnywhere) float CinemaRate {};
    UPROPERTY(EditAnywhere) float CinemaSlowWallS {};
    UPROPERTY(EditAnywhere) float CinemaSpinDeg {};
    UPROPERTY(EditAnywhere) float BreakRadiusM {};
    UPROPERTY(EditAnywhere) float BreakHitWallS {};
    UPROPERTY(EditAnywhere) float BreakSagM {};
    UPROPERTY(EditAnywhere) float BreakDetachWallS {};
    UPROPERTY(EditAnywhere) float BreakFloorWallS {};
    UPROPERTY(EditAnywhere) float BreakClearWallS {};
    UPROPERTY(EditAnywhere) float BreakResetWallS {};
    UPROPERTY(EditAnywhere) float BreakHoldWallS {};
    UPROPERTY(EditAnywhere) float BreakGetUpS {};
    UPROPERTY(EditAnywhere) float BreakInboundS {};
    UPROPERTY(EditAnywhere) float GlobalSlowImmunityS {};
    UPROPERTY(EditAnywhere) float GlobalBoardCapM {};
    UPROPERTY(EditAnywhere) float GlobalPassCapMps {};
    UPROPERTY(EditAnywhere) float GlobalRatingCap {};
    UPROPERTY(EditAnywhere) float GlobalTurboCap {};
    UPROPERTY(EditAnywhere) float GlobalMeterDelayS {};
    UPROPERTY(EditAnywhere) bool GlobalBankOverflow {};
    UPROPERTY(EditAnywhere) float GlobalPokeReachM {};
    UPROPERTY(EditAnywhere) float GlobalPokeAngleDeg {};
    UPROPERTY(EditAnywhere) float GlobalPokeContactS {};
    UPROPERTY(EditAnywhere) float GlobalWhiffS {};
    UPROPERTY(EditAnywhere) float GlobalDefenseCastS {};
    UPROPERTY(EditAnywhere) float GlobalUltCost {};
    UPROPERTY(EditAnywhere) float GlobalSkillCost {};
    UPROPERTY(EditAnywhere) float SkillPlantS {};
    UPROPERTY(EditAnywhere) float SignatureRadiusM {};
    UPROPERTY(EditAnywhere) float SignaturePredictS {};
    UPROPERTY(EditAnywhere) float SignatureCenterS {};
    UPROPERTY(EditAnywhere) float SignatureStepM {};
    UPROPERTY(EditAnywhere) float SignatureAngleDeg {};
    UPROPERTY(EditAnywhere) float SignatureTravelS {};
    UPROPERTY(EditAnywhere) FString UltimateMode {};
    UPROPERTY(EditAnywhere) FString UltimateKnockdown {};
    UPROPERTY(EditAnywhere) bool UltimateBreakHoop {};
    UPROPERTY(EditAnywhere) bool UltimateNewVFX {};
    UPROPERTY(EditAnywhere) float UltimateArcM {};
    UPROPERTY(EditAnywhere) float UltimateDriftS {};
    UPROPERTY(EditAnywhere) float UltimateApexReleaseS {};
    UPROPERTY(EditAnywhere) float UltimateWaveM {};
    UPROPERTY(EditAnywhere) float MoveTravelM {};
    UPROPERTY(EditAnywhere) float CinemaRiseS {};
    UPROPERTY(EditAnywhere) float CinemaHangS {};
    UPROPERTY(EditAnywhere) float CinemaSlowAtS {};
    UPROPERTY(EditAnywhere) float CinemaApexReleaseS {};
    UPROPERTY(EditAnywhere) float CinemaDriftS {};
    UPROPERTY(EditAnywhere) float CinemaWaveWallS {};
    UPROPERTY(EditAnywhere) float SkillDurationS {};
    UPROPERTY(EditAnywhere) float SignatureMinM {};
    UPROPERTY(EditAnywhere) float SignatureMaxM {};
    UPROPERTY(EditAnywhere) float SignatureGlassFraction {};
    UPROPERTY(EditAnywhere) float UltimateMinLateralM {};
    UPROPERTY(EditAnywhere) float UltimatePanelS {};
    UPROPERTY(EditAnywhere) float UltimateGlassS {};
    UPROPERTY(EditAnywhere) float UltimateIronS {};
    UPROPERTY(EditAnywhere) float MoveMinM {};
    UPROPERTY(EditAnywhere) float MoveMaxM {};
    UPROPERTY(EditAnywhere) float MoveMinDeg {};
    UPROPERTY(EditAnywhere) float MoveMaxDeg {};
    UPROPERTY(EditAnywhere) float MoveGlassFraction {};
    UPROPERTY(EditAnywhere) float MoveChancePp {};
    UPROPERTY(EditAnywhere) float SkillLimit {};
    UPROPERTY(EditAnywhere) float SignatureTellS {};
    UPROPERTY(EditAnywhere) float SignatureBiteM {};
    UPROPERTY(EditAnywhere) float SignatureSpeedScale {};
    UPROPERTY(EditAnywhere) float UltimateFallS {};
    UPROPERTY(EditAnywhere) float UltimateGetUpS {};
    UPROPERTY(EditAnywhere) float UltimateGuardAfterUpS {};
    UPROPERTY(EditAnywhere) float UltimateRangeM {};
    UPROPERTY(EditAnywhere) float UltimateHitS {};
    UPROPERTY(EditAnywhere) float MoveSpeedMps {};
    UPROPERTY(EditAnywhere) float MoveRecoilM {};
    UPROPERTY(EditAnywhere) float MoveStumbleS {};
    UPROPERTY(EditAnywhere) float MoveResetM {};
    UPROPERTY(EditAnywhere) float CinemaBeatWallS {};
    UPROPERTY(EditAnywhere) float CinemaCutWallS {};
    UPROPERTY(EditAnywhere) float CinemaSlowAtWallS {};
    UPROPERTY(EditAnywhere) float SignatureReachM {};
    UPROPERTY(EditAnywhere) float MoveDot {};
    UPROPERTY(EditAnywhere) float MoveReachM {};
    UPROPERTY(EditAnywhere) float MoveStartS {};
    UPROPERTY(EditAnywhere) float MoveEndS {};
    UPROPERTY(EditAnywhere) float SignatureRecoveryS {};
    UPROPERTY(EditAnywhere) FString UltimateAnswers {};
    UPROPERTY(EditAnywhere) float UltimateMinLengthM {};
    UPROPERTY(EditAnywhere) bool UltimateNeedsReceiver {};
    UPROPERTY(EditAnywhere) float CinemaOutletWallS {};
    UPROPERTY(EditAnywhere) float UltimateThreatM {};
    UPROPERTY(EditAnywhere) bool UltimateNeedsPlant {};
    UPROPERTY(EditAnywhere) float MoveSetS {};
    UPROPERTY(EditAnywhere) float MoveRank {};
    UPROPERTY(EditAnywhere) float CinemaHitWallS {};
    UPROPERTY(EditAnywhere) float SkillRangeM {};
    UPROPERTY(EditAnywhere) float SkillHoldS {};
    UPROPERTY(EditAnywhere) float SignatureRangeM {};
    UPROPERTY(EditAnywhere) float SignatureMarkM {};
    UPROPERTY(EditAnywhere) float SignatureLoadS {};
    UPROPERTY(EditAnywhere) float SignatureReleaseS {};
    UPROPERTY(EditAnywhere) float MoveRangeM {};
    UPROPERTY(EditAnywhere) float MoveAngleDeg {};
    UPROPERTY(EditAnywhere) FString CinemaVoice {};
    UPROPERTY(EditAnywhere) FString CinemaPalette {};
    UPROPERTY(EditAnywhere) float SignatureSpeedMps {};
    UPROPERTY(EditAnywhere) float SignatureOopM {};
    UPROPERTY(EditAnywhere) float UltimatePartnerRimM {};
    UPROPERTY(EditAnywhere) bool UltimatePartnerScores {};
    UPROPERTY(EditAnywhere) float MoveDistanceM {};
    UPROPERTY(EditAnywhere) float SignatureWindowS {};
    UPROPERTY(EditAnywhere) float UltimateWindowS {};
    UPROPERTY(EditAnywhere) float UltimateInwardMps {};
    UPROPERTY(EditAnywhere) bool UltimateOwnHalf {};
    UPROPERTY(EditAnywhere) float UltimateTakeoffS {};
    UPROPERTY(EditAnywhere) float SignatureRiseS {};
    UPROPERTY(EditAnywhere) float SignatureApexM {};
    UPROPERTY(EditAnywhere) float SignatureFallS {};
    UPROPERTY(EditAnywhere) float UltimateMidlineM {};
    UPROPERTY(EditAnywhere) float UltimatePlantS {};
    UPROPERTY(EditAnywhere) float UltimateApexM {};
    UPROPERTY(EditAnywhere) float UltimateApexS {};
    UPROPERTY(EditAnywhere) float MoveReturnS {};
    UPROPERTY(EditAnywhere) float SignatureDurationS {};
    UPROPERTY(EditAnywhere) float SignatureContestPp {};
    UPROPERTY(EditAnywhere) float SignatureBrakeM {};
    UPROPERTY(EditAnywhere) float MoveRadiusM {};
    UPROPERTY(EditAnywhere) float SignatureMissS {};
    UPROPERTY(EditAnywhere) bool UltimateNeedsTrail {};
    UPROPERTY(EditAnywhere) float MoveRecoveryS {};
    UPROPERTY(EditAnywhere) float SignatureHelpM {};
    UPROPERTY(EditAnywhere) float SignatureSlowPct {};
    UPROPERTY(EditAnywhere) float UltimateHelpM {};
    UPROPERTY(EditAnywhere) float UltimateArmS {};
    UPROPERTY(EditAnywhere) float MovePlantS {};
    UPROPERTY(EditAnywhere) float MoveSpeedScale {};
    UPROPERTY(EditAnywhere) float UltimateLeadM {};

    UPROPERTY(EditAnywhere) FName Id {};
    // Expansion players keep their own identity, ratings and Ultimate. Only
    // the shared regular skill and its passive use this kit's mechanics.
    const FHiddenRatings& Ratings() const { return FHiddenRatings::Get(Id); }
    int CourtInches() const
    {
        const int Inches=Ratings().CourtInches;
        return Inches>0 ? Inches : HeightInches;
    }
    int InsideShot() const { const auto& R=Ratings(); return R.Zone(R.Close,Finish,R.BaseFinish); }
    int MidShot() const { const auto& R=Ratings(); return R.Zone(R.Mid,Range,R.BaseRange); }
    int ArcShot() const { const auto& R=Ratings(); return R.Zone(R.Long,Range,R.BaseRange); }
    int BestJumper() const { return FMath::Max(MidShot(),ArcShot()); }
    UPROPERTY(EditAnywhere) FName SignatureKit {};
    const FName& SkillKit() const { return SignatureKit.IsNone() ? Id : SignatureKit; }
    bool MidrangeFade() const { return UltimatePrimary=="DoubleSpinFade" && Ratings().PullUp>=90; }
    UPROPERTY(EditAnywhere) FName Archetype {};
    UPROPERTY(EditAnywhere) FName SkillType {};
    UPROPERTY(EditAnywhere) FName SignatureUnit {};
    UPROPERTY(EditAnywhere) FName SkillUnit {};
    UPROPERTY(EditAnywhere) FName Tier1StatA {};
    UPROPERTY(EditAnywhere) FName Tier1StatB {};
    UPROPERTY(EditAnywhere) int32 Pace {};
    UPROPERTY(EditAnywhere) int32 Handle {};
    UPROPERTY(EditAnywhere) int32 StatBudget {};
    UPROPERTY(EditAnywhere) bool UseRatedHandle {};
    bool AppliesHandlePenalty(bool forward) const { return forward && !UseRatedHandle; }
    int32 RatingBudget() const { return StatBudget ? StatBudget : (SignatureKit.IsNone() ? 420 : 430); }
    UPROPERTY(EditAnywhere) int32 Finish {};
    UPROPERTY(EditAnywhere) int32 Range {};
    UPROPERTY(EditAnywhere) int32 Steal {};
    UPROPERTY(EditAnywhere) int32 Block {};
    UPROPERTY(EditAnywhere) int32 Power {};

    float PosterEdge(const FAthleteRow& Defender) const
    {
        return FMath::Clamp(.25f*(Power-Defender.Power)+.15f*(Finish-60),-12.f,12.f);
    }
    float ContestBonus(bool Paint) const
    {
        return FMath::Clamp(.003f*((Paint ? Block : Steal)-60),-.10f,.10f);
    }
    UPROPERTY(EditAnywhere) int32 SignatureCost {};
    UPROPERTY(EditAnywhere) int32 SignatureUsesPerPossession {};
    UPROPERTY(EditAnywhere) int32 UltimateCost {};
    UPROPERTY(EditAnywhere) int32 UltimatePoints {};
    UPROPERTY(EditAnywhere) float UltimateRadiusM {};
    UPROPERTY(EditAnywhere) float UltimateTellS {};
    UPROPERTY(EditAnywhere) float UltimateFlightS {};
    // Animation keys stay stable when card copy changes.
    UPROPERTY(EditAnywhere) FName SignatureClip {};
    UPROPERTY(EditAnywhere) FName UltimateClip {};
    UPROPERTY(EditAnywhere) FString UltimateName {};
    UPROPERTY(EditAnywhere) FName Trigger;
    UPROPERTY(EditAnywhere) FString UltimateTrigger {};
    UPROPERTY(EditAnywhere) FString UltimateEffect {};
    UPROPERTY(EditAnywhere) FString UltimateCounterplay {};
    UPROPERTY(EditAnywhere) FBlockOverride MoveBlock;
    UPROPERTY(EditAnywhere) FBlockOverride SignatureBlock;
    UPROPERTY(EditAnywhere) FBlockOverride UltimateBlock;
    UPROPERTY(EditAnywhere) float SignatureValue {};
    UPROPERTY(EditAnywhere) float SkillValue {};
    UPROPERTY(EditAnywhere) float Tier3SignatureValue {};
    UPROPERTY(EditAnywhere) FString ReplacesMove;
    UPROPERTY(EditAnywhere) FString DisplayName {};
    UPROPERTY(EditAnywhere) FString FullName {}; // Credits and biographies only.
    UPROPERTY(EditAnywhere) FString Personality {};
    UPROPERTY(EditAnywhere) FString Playstyle {};
    UPROPERTY(EditAnywhere) FString SignatureName {};
    UPROPERTY(EditAnywhere) FString SignatureInput {};
    UPROPERTY(EditAnywhere) FString SignatureEffect {};
    UPROPERTY(EditAnywhere) FString SkillName {};
    UPROPERTY(EditAnywhere) FString SkillEffect {};
    UPROPERTY(EditAnywhere) FString TraitDesc {};
    UPROPERTY(EditAnywhere) FString Tier1 {};
    UPROPERTY(EditAnywhere) FString Tier2 {};
    UPROPERTY(EditAnywhere) FString Tier3 {};
};

namespace HeroUI
{
    inline FString DisplayName(const FAthleteRow& Hero,bool Uppercase=true)
    {
        if (!Uppercase) return Hero.DisplayName;
        return Hero.DisplayName.ToUpper().Replace(TEXT("\u00e8"),TEXT("\u00c8"),ESearchCase::CaseSensitive);
    }
}

USTRUCT()
struct FHoopsDecision
{
    GENERATED_BODY()
    UPROPERTY() float Hz{};
    UPROPERTY() float PerceptionS{};
    UPROPERTY() float MinHoldS{};
    UPROPERTY() float SwitchGain{};
    UPROPERTY() float RolloutS{};
    UPROPERTY() float RolloutStepS{};
    UPROPERTY() float ReleaseMarginS{};
    UPROPERTY() float ArrivalM{};
    UPROPERTY() float SprintBeyondM{};
    UPROPERTY() float SprintReserve{};
    UPROPERTY() float RatingScale{};
};

USTRUCT()
struct FHoopsDrive
{
    GENERATED_BODY()
    UPROPERTY() float PowerEdge{};
    UPROPERTY() float TurboEdge{};
    UPROPERTY() float CushionM{};
    UPROPERTY() float ApproachS{};
    UPROPERTY() float HipRoomM{};
    UPROPERTY() TArray<float> AnglesDeg{};
    UPROPERTY() float PlantBufferM{};
    UPROPERTY() float BoundaryBufferM{};
    UPROPERTY() float FullSpaceM{};
    UPROPERTY() float ValueBase{};
    UPROPERTY() float ValueProgress{};
    UPROPERTY() float ValueClearance{};
    UPROPERTY() float ValueWeakMark{};
    UPROPERTY() float ValueFinish{};
    UPROPERTY() float ValueScreen{};
    UPROPERTY() float ValueCreateSkill{};
    UPROPERTY() float ValueReset{};
    UPROPERTY() float CrossMinPct{};
    UPROPERTY() float BaitStopM{};
    UPROPERTY() float BaitMaxS{};
    UPROPERTY() float CrossMaxPerTouch{};
    UPROPERTY() float MoveMinHandle{};
    UPROPERTY() float EliteHandle{};
    UPROPERTY() float MoveLossCost{};
    UPROPERTY() float MoveLowScale{};
    UPROPERTY() float MoveMidScale{};
    UPROPERTY() float MoveEliteScale{};
    UPROPERTY() float TrapGain{};
    UPROPERTY() float ChainMaxMoves{};
    UPROPERTY() float ChainGain{};
    UPROPERTY() float RangeWeight{};
    UPROPERTY() float FinishWeight{};
    UPROPERTY() float PowerWeight{};
    UPROPERTY() float TurboWeight{};
    UPROPERTY() float PassWeight{};
    UPROPERTY() float MovePointsPerM{};
    UPROPERTY() float DriveTimeCost{};
    UPROPERTY() float ChainHandle{};
    UPROPERTY() float MoveGainM{};
    UPROPERTY() float MoveNoviceGainM{};
    UPROPERTY() float MoveSideMin{};
    UPROPERTY() float HelpCorridorM{};
    UPROPERTY() float MoveProgressWeight{};
    UPROPERTY() float MoveSpaceWeight{};
    UPROPERTY() float MoveMaxGapM{};
};

USTRUCT()
struct FHoopsShot
{
    GENERATED_BODY()
    UPROPERTY() TArray<float> EvByTimeS{};
    UPROPERTY() float DesperationBelowS{};
    UPROPERTY() float OrdinaryThreeMaxM{};
    UPROPERTY() float MinThreeP{};
    UPROPERTY() float LateMinThreeP{};
    UPROPERTY() float BlockRisk{};
    UPROPERTY() float FinishHoldS{};
    UPROPERTY() float FinishPreference{};
    UPROPERTY() float OpenPreference{};
    UPROPERTY() float LateGameS{};
    UPROPERTY() float BestLookByS{};
    UPROPERTY() float LastReleaseBufferS{};
};

USTRUCT()
struct FHoopsPass
{
    GENERATED_BODY()
    UPROPERTY() float OpenM{};
    UPROPERTY() float PressureM{};
    UPROPERTY() float RiskBufferM{};
    UPROPERTY() float MaxRisk{};
    UPROPERTY() float AheadM{};
    UPROPERTY() float BreakAdvantageS{};
    UPROPERTY() float OutletWindowS{};
    UPROPERTY() float CatchReachM{};
    UPROPERTY() float ReturnLockS{};
    UPROPERTY() float ValueOpen{};
    UPROPERTY() float ValuePressure{};
    UPROPERTY() float ValueCut{};
    UPROPERTY() float ValueCreateSkill{};
    UPROPERTY() float ValueFlightPerS{};
    UPROPERTY() float OopAppetite{};
    UPROPERTY() float OopMinForecast{};
    UPROPERTY() float OopReadHz{};
    UPROPERTY() float OopSoftCap{};
};

USTRUCT()
struct FHoopsPartner
{
    GENERATED_BODY()
    UPROPERTY() float SetRangeM{};
    UPROPERTY() float ProbeS{};
    UPROPERTY() float SwingS{};
    UPROPERTY() float AttackS{};
    UPROPERTY() float PopEdge{};
    UPROPERTY() TArray<float> SpotsMCorner{};
    UPROPERTY() TArray<float> SpotsMWing{};
    UPROPERTY() TArray<float> SpotsMTop{};
    UPROPERTY() TArray<float> SpotsMDunker{};
    UPROPERTY() float SpaceM{};
    UPROPERTY() float LaneClearM{};
    UPROPERTY() float HoldS{};
    UPROPERTY() float LeakWidthM{};
    UPROPERTY() float DenyLaneM{};
    UPROPERTY() float DenyLeadM{};
    UPROPERTY() float DenyS{};
    UPROPERTY() float WatchS{};
    UPROPERTY() float CutS{};
    UPROPERTY() float CutCooldownS{};
    UPROPERTY() float CoveredS{};
    UPROPERTY() float VOutM{};
    UPROPERTY() float VOutS{};
    UPROPERTY() float VInM{};
    UPROPERTY() float VInS{};
    UPROPERTY() float CallClearS{};
    UPROPERTY() float CallS{};
    UPROPERTY() float CallCooldownS{};
    UPROPERTY() float ScreenForwardM{};
    UPROPERTY() float ScreenSideM{};
    UPROPERTY() float ApproachS{};
    UPROPERTY() float SetFeetS{};
    UPROPERTY() float ScreenHoldS{};
    UPROPERTY() float ScreenCooldownS{};
    UPROPERTY() float HipTimeS{};
    UPROPERTY() float OutletDepthM{};
};

USTRUCT()
struct FHoopsDefense
{
    GENERATED_BODY()
    UPROPERTY() float SwitchM{};
    UPROPERTY() float MatchWeightS{};
    UPROPERTY() float ShooterGapM{};
    UPROPERTY() float LowGapM{};
    UPROPERTY() float FakeChance{};
    UPROPERTY() float FakeHoldS{};
    UPROPERTY() float FakePower{};
    UPROPERTY() float FakeFreshFuel{};
    UPROPERTY() float FakePowerBonus{};
    UPROPERTY() float FakeTiredScale{};
    UPROPERTY() float BiteChance{};
    UPROPERTY() float BiteGuardPivot{};
    UPROPERTY() float BiteGuardSlope{};
    UPROPERTY() float BiteThreatRange{};
    UPROPERTY() float BiteThreatBonus{};
    UPROPERTY() float BiteMin{};
    UPROPERTY() float BiteMax{};
    UPROPERTY() float TiredDriveBonus{};
    UPROPERTY() float BravadoChallengeRate = .85f;
    UPROPERTY() float CloseoutDistanceM{};
    UPROPERTY() float AngleStrength{};
    UPROPERTY() float CushionM{};
    UPROPERTY() float PaceExtraM{};
    UPROPERTY() float HandleExtraM{};
    UPROPERTY() float ShooterTrimM{};
    UPROPERTY() float ShooterRange{};
    UPROPERTY() float MinCushionM{};
    UPROPERTY() float RecoveredM{};
    UPROPERTY() float RecoverErrorM{};
    UPROPERTY() float CloseoutGapM{};
    UPROPERTY() float DenyMaxM{};
    UPROPERTY() float DenyFraction{};
    UPROPERTY() float HelpInM{};
    UPROPERTY() float HelpOutM{};
    UPROPERTY() float HelpDepthM{};
    UPROPERTY() float HelpMaxS{};
    UPROPERTY() float HelpCooldownS{};
    UPROPERTY() float ReachSpacingS{};
    UPROPERTY() float PostWhiffRecoverS{};
    UPROPERTY() float BoxOffsetM{};
};

USTRUCT()
struct FHoopsAbility
{
    GENERATED_BODY()
    UPROPERTY() float SkillLossToleranceEV{};
    UPROPERTY() float PrimeFraction{};
    UPROPERTY() float ClutchFillS{};
    UPROPERTY() float ClutchHoldMaxS{};
    UPROPERTY() float MeterStart{};
    UPROPERTY() float MeterCost{};
    UPROPERTY() float MeterBankOverflow{};
    UPROPERTY() float MeterRechargeDelayS{};
    UPROPERTY() float MeterShared{};
    UPROPERTY() float MeterMake{};
    UPROPERTY() float MeterAssist{};
    UPROPERTY() float MeterPerfect{};
    UPROPERTY() float MeterStop{};
    UPROPERTY() float MeterDefensiveBoard{};
    UPROPERTY() float MeterForcedStumble{};
    UPROPERTY() float MeterAssistWindowS{};
};

USTRUCT()
struct FHoopsVerification
{
    GENERATED_BODY()
    UPROPERTY() float Matches{};
    UPROPERTY() float LengthS{};
    UPROPERTY() float SimulationHz{};
    UPROPERTY() float Seed{};
    UPROPERTY() float LiveToleranceS{};
    UPROPERTY() TArray<FName> Lineup{};
    UPROPERTY() float SnapToleranceM{};
    UPROPERTY() float MaxSnaps{};
    UPROPERTY() float MaxSetDrives{};
    UPROPERTY() float MaxLowEV{};
    UPROPERTY() float MaxHopelessThrees{};
    UPROPERTY() float MaxMissedBreaks{};
    UPROPERTY() float MinBreakCompletion{};
    UPROPERTY() float MinTeamPoints{};
    UPROPERTY() float MaxMargin{};
    UPROPERTY() float MinSkillRate{};
    UPROPERTY() float MinUltPerTeam{};
    UPROPERTY() float TargetMedianWindowToFireS{};
    UPROPERTY() float SoftMedianSetupS{};
    UPROPERTY() float MaxSkippedUltWindows{};
};

USTRUCT()
struct FHoopsSharedReference
{
    GENERATED_BODY()
    UPROPERTY() float MovementBaseMps{};
    UPROPERTY() float MovementPaceScale{};
    UPROPERTY() float MovementSprint{};
    UPROPERTY() float MovementAccelMps2{};
    UPROPERTY() float MovementDampingPerS{};
    UPROPERTY() float MovementSmallDeltaMps{};
    UPROPERTY() float MovementTurnDegPerS{};
    UPROPERTY() float MovementSprintCostPerS{};
    UPROPERTY() float MovementPlantS{};
    UPROPERTY() float MovementPlantMaxMps{};
    UPROPERTY() float MovementGapM{};
    UPROPERTY() float MovementSeparationM{};
    UPROPERTY() float ClockPossessionS{};
    UPROPERTY() float ClockOffensiveBoardS{};
    UPROPERTY() float ClockHardCircuitS{};
    UPROPERTY() float ShotInside{};
    UPROPERTY() float ShotOutside{};
    UPROPERTY() float ShotUnderM{};
    UPROPERTY() float ShotCloseM{};
    UPROPERTY() float ShotArcM{};
    UPROPERTY() float ShotBasePct{};
    UPROPERTY() float ShotRatingScale{};
    UPROPERTY() float ShotDeepPerM{};
    UPROPERTY() float ShotContestPct{};
    UPROPERTY() float ShotContestM{};
    UPROPERTY() float ShotPalmM{};
    UPROPERTY() float ShotFaceDeg{};
    UPROPERTY() float ShotFadePct{};
    UPROPERTY() float ShotBankPct{};
    UPROPERTY() TArray<float> ShotBankDistanceM{};
    UPROPERTY() TArray<float> ShotBankAngleDeg{};
    UPROPERTY() float ShotRailBoost{};
    UPROPERTY() float ShotMinPct{};
    UPROPERTY() float ShotMaxPct{};
    UPROPERTY() float ShotPerfectS{};
    UPROPERTY() float ShotPerfectWindowS{};
    UPROPERTY() float ShotLateS{};
    UPROPERTY() float ShotBonusPct{};
    UPROPERTY() float ShotPenaltyPct{};
    UPROPERTY() float ShotReadS{};
    UPROPERTY() float ShotMaxHoldS{};
    UPROPERTY() float ShotLayBasePct{};
    UPROPERTY() float ShotLayScale{};
    UPROPERTY() float ShotLayLegacyBasePct{};
    UPROPERTY() float ShotLayLegacyScale{};
    UPROPERTY() float ShotLayContestMax{};
    UPROPERTY() float ShotLayContestMin{};
    UPROPERTY() float ShotLayContestPivot{};
    UPROPERTY() float ShotLayContestSlope{};
    UPROPERTY() float ShotLayDistanceM{};
    UPROPERTY() float ShotLayPerM{};
    UPROPERTY() float ShotLayMaxPct{};
    UPROPERTY() float ShotLayDelayS{};
    UPROPERTY() float ShotDunkS{};
    UPROPERTY() float ShotPowerCost{};
    UPROPERTY() float PassLeadS{};
    UPROPERTY() float PassLeadCapM{};
    UPROPERTY() float PassMinFlightS{};
    UPROPERTY() float PassSpeedMpsChest{};
    UPROPERTY() float PassSpeedMpsBounce{};
    UPROPERTY() float PassSpeedMpsLob{};
    UPROPERTY() TArray<float> PassChest{};
    UPROPERTY() TArray<float> PassBounce{};
    UPROPERTY() TArray<float> PassLob{};
    UPROPERTY() TArray<float> PassJumpLob{};
    UPROPERTY() float PassPickM{};
    UPROPERTY() float PassStealScale{};
    UPROPERTY() float PassOopM{};
    UPROPERTY() float PassInwardMps{};
    UPROPERTY() float CrossBasePct{};
    UPROPERTY() float CrossScale{};
    UPROPERTY() float CrossRepeatPenalty{};
    UPROPERTY() float CrossMinPct{};
    UPROPERTY() float CrossMaxPct{};
    UPROPERTY() float CrossTargetM{};
    UPROPERTY() float CrossRepeatS{};
    UPROPERTY() float CrossDurationS{};
    UPROPERTY() TArray<float> CrossFirstExposureS{};
    UPROPERTY() TArray<float> CrossRepeatExposureS{};
    UPROPERTY() float CrossRepeatPokeM{};
    UPROPERTY() float CrossRepeatAngleDeg{};
    UPROPERTY() float DefensePokeS{};
    UPROPERTY() float DefensePokeM{};
    UPROPERTY() float DefenseCatchExposureS{};
    UPROPERTY() float DefenseWhiffS{};
    UPROPERTY() float DefenseJumpS{};
    UPROPERTY() float DefenseLandS{};
    UPROPERTY() TArray<float> DefenseBlockS{};
    UPROPERTY() float DefenseReachM{};
    UPROPERTY() float DefenseBlockScale{};
    UPROPERTY() float DefensePowerScale{};
    UPROPERTY() float DefenseFadeScale{};
    UPROPERTY() float AbilitySkillCost{};
    UPROPERTY() float AbilityTellS{};
    UPROPERTY() TArray<float> AbilityTellExposureS{};
    UPROPERTY() float AbilityMarginCatchS{};
    UPROPERTY() TArray<float> AbilityCometM{};
    UPROPERTY() float AbilityRushRangeM{};
    UPROPERTY() float AbilityRoofZoneM{};
};

USTRUCT()
struct FHandleBand
{
    GENERATED_BODY()
    UPROPERTY() int32 From=0;
    UPROPERTY() int32 Through=0;
    UPROPERTY() float StartPct=0;
    UPROPERTY() float EndPct=0;
};

USTRUCT()
struct FHandleBranch
{
    GENERATED_BODY()
    UPROPERTY() FName Source;
    UPROPERTY() FName Destination;
    UPROPERTY() float DurationS=0;
    UPROPERTY() float ResumeS=0;
    UPROPERTY() TArray<FVector2D> GuardRoot;
    UPROPERTY() TArray<FVector2D> ForwardRoot;
    FVector2D Sample(bool Forward,float Age) const
    {
        const auto& Track=Forward ? ForwardRoot : GuardRoot;
        const float Frame=FMath::Clamp(Age/DurationS,0.f,1.f)*(Track.Num()-1);
        const int N=FMath::FloorToInt(Frame);
        return FMath::Lerp(Track[N],Track[FMath::Min(N+1,Track.Num()-1)],Frame-N);
    }
};

USTRUCT()
struct FMoveTiming
{
    GENERATED_BODY()
    UPROPERTY() float DurationS=0;
    UPROPERTY() float GatherS=0;
    UPROPERTY() float SetupBounceS=0;
    UPROPERTY() FVector2D SpinExitM{};
    UPROPERTY() float FumbleS=0;
    UPROPERTY() float SellS=0;
    UPROPERTY() float BiteAtS=0;
    float BiteStart(float PlantS) const { return FMath::Max(SellS,BiteAtS-PlantS); }
    UPROPERTY() float ChainCancelStartS=0;
    UPROPERTY() float ChainCancelEndS=0;
    UPROPERTY() FVector ExitMps{};
    UPROPERTY() FVector FumbleSpawn{};
    UPROPERTY() FVector ForwardSpawn{};
    UPROPERTY() float BallRadiusM=0;
    UPROPERTY() float BounceRestitution=0;
    UPROPERTY() FName FumbleClip;
    UPROPERTY() float FumbleDurationS=0;
    // Legacy handle clips transfer hands. TimingV2 imports this from the take.
    UPROPERTY() bool bSwitchesHand=true;
    UPROPERTY() float BreakResolveS=0;
    UPROPERTY() float FirstExposureSStart=0;
    UPROPERTY() float FirstExposureSEnd=0;
    UPROPERTY() float RepeatExposureSStart=0;
    UPROPERTY() float RepeatExposureSEnd=0;
    UPROPERTY() float LayTime=0;
    UPROPERTY() float LaneOpenS=.18f;
    UPROPERTY() float ClipDurationS=0;
    UPROPERTY() float ReleaseS=0;
    UPROPERTY() TArray<FVector2D> Root;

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

USTRUCT()
struct FStepBackProfile
{
    GENERATED_BODY()
    UPROPERTY() FName Clip;
    UPROPERTY() bool LeftPush=false;
    UPROPERTY() bool Staggered=false;
    UPROPERTY() float HopStartS=0;
    UPROPERTY() float LandS=0;
    UPROPERTY() float ShotReleaseS=0;
    UPROPERTY() float ContactS=0;
    UPROPERTY() float DurationS=0;
    UPROPERTY() float HopDistanceM=0;
    UPROPERTY() FVector2D HopDisplacementM{};
    UPROPERTY() TArray<FVector> Root;
    UPROPERTY() FVector GuardSocket{};
    UPROPERTY() FVector ForwardSocket{};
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

USTRUCT()
struct FDefenderReaction
{
    GENERATED_BODY()
    UPROPERTY() float WrongPlantS=0;
    UPROPERTY() float RecoverStart=0;
    UPROPERTY() float RecoverEnd=0;
    UPROPERTY() TArray<FVector> Root;
    FVector Sample(float Age) const
    {
        const float Frame=FMath::Clamp(Age/RecoverEnd,0.f,1.f)*(Root.Num()-1);
        const int K=FMath::FloorToInt(Frame);
        return FMath::Lerp(Root[K],Root[FMath::Min(K+1,Root.Num()-1)],Frame-K);
    }
};

// Visual responses have Court markers but no gameplay root or recovery lock.
USTRUCT()
struct FDefenderVisual
{
    GENERATED_BODY()
    UPROPERTY() FName Clip;
    UPROPERTY() TMap<FName,float> Cues;
};

USTRUCT()
struct FDefenderReads
{
    GENERATED_BODY()
    UPROPERTY() float HandleMargin=0;
    UPROPERTY() float AnkleBreakerPct=0;
    UPROPERTY() float FakeSideSpeedMps=0;
    UPROPERTY() float LateralDotMin=0;
    UPROPERTY() TArray<FName> Beaten;
    UPROPERTY() TArray<FName> TotallyBit;
    UPROPERTY() TArray<FName> Euro;
    UPROPERTY() TMap<FName,FDefenderReaction> Profiles;
    UPROPERTY() TMap<FName,FDefenderVisual> Visual;
};

USTRUCT()
struct FSpinRules
{
    GENERATED_BODY()
    UPROPERTY() bool Enabled=true;
    UPROPERTY() float ArcDeg=0;
    UPROPERTY() float MaxS=0;
    UPROPERTY() float FlickBufferS=0;
    UPROPERTY() float ArrowGapS=0;
    UPROPERTY() float Neutral=0;
    UPROPERTY() float StraightDeg=0;
    UPROPERTY() float ReverseToleranceDeg=0;
    UPROPERTY() float MaxStepDeg=0;
    UPROPERTY() float MarkCorrectionDeg=0;
    UPROPERTY() TArray<FName> Clockwise;
    UPROPERTY() TArray<FName> Counter;
};

USTRUCT(BlueprintType)
struct FCourtRules : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY() int32 Schema = 0;
    UPROPERTY() FChargeRules Specials;
    UPROPERTY() FSpinRules Spin;
    UPROPERTY() FDefenderReads DefenderReads;
    UPROPERTY() float HandleMoveTimeScale=1;
    void InitializeMoveTiming();
    UPROPERTY() TMap<FName,FStepBackProfile> StepBacks;
    UPROPERTY() TSet<FName> LeftHanded;
    UPROPERTY() float StepStickMinimum=0;
    UPROPERTY() float StepAwayDot=0;
    UPROPERTY() float StepSideDeadZone=0;
    UPROPERTY() float StaggeredSpeedMps=0;
    UPROPERTY() TArray<FHandleBand> HandleBands;
    UPROPERTY() float FumbleGravity=0;
    UPROPERTY() float FumbleFreeS=0;
    UPROPERTY() TSet<FName> FumbleClips;
    UPROPERTY() TMap<FName,FHandleBranch> HandleBranches;
    UPROPERTY() TMap<FName,FMoveTiming> MoveTiming;
    UPROPERTY() TMap<FName,FTrioTiming> Trio;
    FMoveTiming DefaultTiming;
    UPROPERTY() FHoopsDecision Decision;
    UPROPERTY() FHoopsDrive Drive;
    UPROPERTY() FHoopsShot Shot;
    UPROPERTY() FHoopsPass Pass;
    UPROPERTY() FHoopsPartner Partner;
    UPROPERTY() FHoopsDefense Defense;
    UPROPERTY() FHoopsAbility Ability;
    UPROPERTY() FHoopsVerification Verification;
    UPROPERTY() FHoopsSharedReference SharedReference;
    UPROPERTY(EditAnywhere) float Cone = .5f;
    UPROPERTY(EditAnywhere) float Gap = .80f;
    UPROPERTY(EditAnywhere) float PlantSpeed = .5f;
    UPROPERTY(EditAnywhere) float PlantTime = .25f;
    UPROPERTY(EditAnywhere) float ChargeSpeed = 2;
    UPROPERTY(EditAnywhere) float Recoil = .35f;
    UPROPERTY(EditAnywhere) float Stumble = .4f;
    UPROPERTY(EditAnywhere) float Separate = 1.2f;
    UPROPERTY(EditAnywhere) float Poke = .12f;
    UPROPERTY(EditAnywhere) float Exposure = .30f;
    UPROPERTY(EditAnywhere) float Slow = .35f;
    UPROPERTY(EditAnywhere) float Protection = .55f;
    UPROPERTY(EditAnywhere) float RushWarn = .2f;
    UPROPERTY(EditAnywhere) float RushTime = .15f;
    UPROPERTY(EditAnywhere) float Fake = .15f;
    UPROPERTY(EditAnywhere) float CrossTime = .30f;
    UPROPERTY(EditAnywhere) float SlideTime = .25f;
    UPROPERTY(EditAnywhere) float CometMin = 7;
    UPROPERTY(EditAnywhere) float CometMax = 9;
    UPROPERTY(EditAnywhere) float CornerTime = .8f;
    UPROPERTY(EditAnywhere) float SatelliteMin = 8;
    UPROPERTY(EditAnywhere) float RivalNear = 1.5f;
    UPROPERTY(EditAnywhere) float SegmentMin = .2f;
    UPROPERTY(EditAnywhere) float AssistTime = 3;
    UPROPERTY(EditAnywhere) float CameraLag = .2f;
    UPROPERTY(EditAnywhere) float RimWeight = .4f;
    UPROPERTY(EditAnywhere) float SafeFraction = .8f;
    UPROPERTY(EditAnywhere) float CutDepth = 2;
    UPROPERTY(EditAnywhere) float Crash = 8;
    UPROPERTY(EditAnywhere) float Outlet = 5;
    UPROPERTY(EditAnywhere) float Retreat = .60f;
    UPROPERTY(EditAnywhere) float TeamDelay = 2;
    UPROPERTY(EditAnywhere) float Sparks = .3f;
    UPROPERTY(EditAnywhere) float Trail = .25f;
    UPROPERTY(EditAnywhere) float Denial = .6f;
    UPROPERTY(EditAnywhere) float BankLift = 1.0f;
    UPROPERTY(EditAnywhere) int32 MeterMax = 100;
    UPROPERTY(EditAnywhere) int32 Shared = 5;
    UPROPERTY(EditAnywhere) int32 MakeAward = 25;
    UPROPERTY(EditAnywhere) int32 AssistAward = 20;
    UPROPERTY(EditAnywhere) int32 PerfectAward = 10;
    UPROPERTY(EditAnywhere) int32 StopAward = 25;
    UPROPERTY(EditAnywhere) int32 BoardAward = 15;
    UPROPERTY(EditAnywhere) int32 ChargeAward = 10;
    UPROPERTY(EditAnywhere) float Length = 24.0f;
    UPROPERTY(EditAnywhere) float Width = 14.0f;
    UPROPERTY(EditAnywhere) float RimInset = 1.5f;
    UPROPERTY(EditAnywhere) float RimHeight = 3.05f;
    UPROPERTY(EditAnywhere) float Arc = 6.0f;
    UPROPERTY(EditAnywhere) float Inside = 2.0f;
    UPROPERTY(EditAnywhere) float Outside = 3.0f;
    UPROPERTY(EditAnywhere) float Regulation = 90.0f;
    UPROPERTY(EditAnywhere) float Possession = 12.0f;
    UPROPERTY(EditAnywhere) float SecondChance = 6.0f;
    UPROPERTY(EditAnywhere) float Inbound = 1.0f;
    UPROPERTY(EditAnywhere) float MaxTurbo = 100.0f;
    UPROPERTY(EditAnywhere) float SprintCost = 20.0f;
    UPROPERTY(EditAnywhere) float Regen = 15.0f;
    UPROPERTY(EditAnywhere) float RegenDelay = 0.75f;
    UPROPERTY(EditAnywhere) float Sprint = 1.3f;
    UPROPERTY(EditAnywhere) float Speed = 4.0f;
    UPROPERTY(EditAnywhere) float PaceScale = 0.03f;
    UPROPERTY(EditAnywhere) float PassSpeed = 14.0f;
    UPROPERTY(EditAnywhere) float DunkRadius = 5.5f;
    UPROPERTY(EditAnywhere) float DunkCost = 20.0f;
    UPROPERTY(EditAnywhere) float DunkTime = 0.9f;
    UPROPERTY(EditAnywhere) float DunkLift = 2.6f;
    UPROPERTY(EditAnywhere) float LandingBlend = .20f;
    UPROPERTY(EditAnywhere) float HudClearance = .16f;
    UPROPERTY(EditAnywhere) float LandingCue = 0.45f;
    UPROPERTY(EditAnywhere) float CatchWindow = 0.6f;
    UPROPERTY(EditAnywhere) float RoofZone = 3.0f;
    UPROPERTY(EditAnywhere) float RushRange = 2.5f;
    UPROPERTY(EditAnywhere) float MaxHold = 0.95f;
    UPROPERTY(EditAnywhere) float Perfect = 0.55f;
    UPROPERTY(EditAnywhere) float Window = 0.06f;
    UPROPERTY(EditAnywhere) float Late = 0.15f;
    UPROPERTY(EditAnywhere) float Close = 3.0f;
    UPROPERTY(EditAnywhere) float BaseMake = 35.0f;
    UPROPERTY(EditAnywhere) float RatingScale = 0.6f;
    UPROPERTY(EditAnywhere) float Bonus = 12.0f;
    UPROPERTY(EditAnywhere) float Penalty = 20.0f;
    UPROPERTY(EditAnywhere) float Deep = 12.0f;
    UPROPERTY(EditAnywhere) float Contest = 20.0f;
    UPROPERTY(EditAnywhere) float ContestRadius = 1.4f;
    UPROPERTY(EditAnywhere) float MinMake = 5.0f;
    UPROPERTY(EditAnywhere) float MaxMake = 100.0f;
    UPROPERTY(EditAnywhere) float Jump = 0.65f;
    UPROPERTY(EditAnywhere) float Land = 0.3f;
    UPROPERTY(EditAnywhere) float BlockStart = 0.15f;
    UPROPERTY(EditAnywhere) float BlockEnd = 0.45f;
    UPROPERTY(EditAnywhere) float Reach = 0.7f;
    UPROPERTY(EditAnywhere) float BlockScale = 0.005f;
    UPROPERTY(EditAnywhere) float BlockPowerScale = 0.003f;
    UPROPERTY(EditAnywhere) float Rebound = 1.2f;
    UPROPERTY(EditAnywhere) float StealRange = 1.3f;
    UPROPERTY(EditAnywhere) float Miss = 0.90f;
    UPROPERTY(EditAnywhere) float Intercept = 0.35f;
    UPROPERTY(EditAnywhere) float InterceptScale = 0.006f;
    UPROPERTY(EditAnywhere) float InputMin = 0.45f;
    UPROPERTY(EditAnywhere) float TravelM = 0.9f;
    UPROPERTY(EditAnywhere) float DurationS{};
    UPROPERTY(EditAnywhere) float CooldownS = 0.8f;
    UPROPERTY(EditAnywhere) float TargetRangeM = 1.65f;
    UPROPERTY(EditAnywhere) float BreakBasePct = 45.0f;
    UPROPERTY(EditAnywhere) float HandleMinusGuardScale = 0.65f;
    UPROPERTY(EditAnywhere) float BreakMinPct = 10.0f;
    UPROPERTY(EditAnywhere) float BreakMaxPct = 80.0f;
    UPROPERTY(EditAnywhere) float RepeatPenaltyPoints = 30.0f;
    UPROPERTY(EditAnywhere) float RepeatMinPct = 10.0f;
    UPROPERTY(EditAnywhere) float RepeatMaxPct = 80.0f;
    UPROPERTY(EditAnywhere) float ResetGapS = 1.8f;
    UPROPERTY(EditAnywhere) float IdleResetS = 2.0f;
    UPROPERTY(EditAnywhere) float IdleMaxMps = 0.2f;
    UPROPERTY(EditAnywhere) float RepeatPokeRangeM = 1.65f;
    UPROPERTY(EditAnywhere) float RepeatPokeHalfAngleDeg = 80.0f;
    UPROPERTY(EditAnywhere) float PokeContactS = 0.12f;
    UPROPERTY(EditAnywhere) float AiReactionS = 0.15f;
    UPROPERTY(EditAnywhere) float BreakResolveS{};
    UPROPERTY(EditAnywhere) float StumbleS = 0.35f;
    UPROPERTY(EditAnywhere) float StumbleSpeedScale = 0.25f;
    UPROPERTY(EditAnywhere) float BonusStepM = 0.45f;
    UPROPERTY(EditAnywhere) float BonusStepS = 0.12f;
    UPROPERTY(EditAnywhere) float FirstExposureSStart = 0.15f;
    UPROPERTY(EditAnywhere) float FirstExposureSEnd = 0.25f;
    UPROPERTY(EditAnywhere) float RepeatExposureSStart = 0.05f;
    UPROPERTY(EditAnywhere) float RepeatExposureSEnd = 0.38f;
    UPROPERTY(EditAnywhere) float ReadTime = 0.15f;
    UPROPERTY(EditAnywhere) float FakeTime = 0.32f;
    UPROPERTY(EditAnywhere) float Under = 1.25f;
    UPROPERTY(EditAnywhere) float BigRadius = 3.2f;
    UPROPERTY(EditAnywhere) float SmallRadius = 1.85f;
    UPROPERTY(EditAnywhere) float OpenGap = 1.75f;
    UPROPERTY(EditAnywhere) float Lane = 1.1f;
    UPROPERTY(EditAnywhere) float DriveSpeed = 1.5f;
    UPROPERTY(EditAnywhere) float FadeTravel = 0.75f;
    UPROPERTY(EditAnywhere) float FadeTime = 0.3f;
    UPROPERTY(EditAnywhere) float FadePenalty = 10.0f;
    UPROPERTY(EditAnywhere) float FadeReach = 0.8f;
    UPROPERTY(EditAnywhere) float LayTime = 0.38f;
    UPROPERTY(EditAnywhere) float LayTravel = 1.65f;
    UPROPERTY(EditAnywhere) float LayFlight = 0.5f;
    UPROPERTY(EditAnywhere) float HandRange = 1.85f;
    UPROPERTY(EditAnywhere) float PalmTime = 0.35f;
    UPROPERTY(EditAnywhere) float LobSpeed = 9.5f;
    UPROPERTY(EditAnywhere) float BounceSpeed = 11.5f;
    UPROPERTY(EditAnywhere) float SealTime = 0.12f;
    UPROPERTY(EditAnywhere) float SealBonus = 20.0f;
    UPROPERTY(EditAnywhere) float PairRange = 1.6f;
    UPROPERTY(EditAnywhere) float Guide = 0.18f;
    UPROPERTY(EditAnywhere) float HeightEdge = 0.35f;
    UPROPERTY(EditAnywhere) float ImpactHold = 0.24f;
    UPROPERTY(EditAnywhere) float TellStart = 0.3f;
    UPROPERTY(EditAnywhere) float TellEnd = 0.55f;
    UPROPERTY(EditAnywhere) float ScreenCooldown = 3.0f;
    UPROPERTY(EditAnywhere) float Recovery = 0.4f;
    UPROPERTY(EditAnywhere) float Immunity = 2.0f;
    UPROPERTY(EditAnywhere) float RailCount = 3.0f;
    UPROPERTY(EditAnywhere) float RailBoost = 25.0f;
    UPROPERTY(EditAnywhere) float Freeze = 0.15f;
    UPROPERTY(EditAnywhere) float Dilation = 0.3f;
    UPROPERTY(EditAnywhere) float Punch = 0.1f;
    UPROPERTY(EditAnywhere) float Help = 3.0f;
    UPROPERTY(EditAnywhere) float Body = 0.62f;
    UPROPERTY(EditAnywhere) float JumpLift = 1.25f;
    UPROPERTY(EditAnywhere) float JumpSpeed = 3.0f;
    UPROPERTY(EditAnywhere) float ShotTime = 0.82f;
    UPROPERTY(EditAnywhere) float ShotLift = 2.1f;
    UPROPERTY(EditAnywhere) float BounceTime = 0.68f;
    UPROPERTY(EditAnywhere) float BounceRange = 2.3f;
    UPROPERTY(EditAnywhere) float Hand = 2.25f;
    UPROPERTY(EditAnywhere) float Pressure = 1.75f;
    UPROPERTY(EditAnywhere) float Open = 2.2f;
    UPROPERTY(EditAnywhere) float Wing = 4.0f;
    UPROPERTY(EditAnywhere) float Notice = 1.15f;
    UPROPERTY(EditAnywhere) float Shake = 0.18f;
    UPROPERTY(EditAnywhere) float Flash = 0.22f;
    UPROPERTY(EditAnywhere) float Zoom = 39.0f;
    UPROPERTY(EditAnywhere) float CameraDistance = 18.0f;
    UPROPERTY(EditAnywhere) float CameraHeight = 14.0f;
    UPROPERTY(EditAnywhere) float StepSpeed = 10.0f;
    UPROPERTY(EditAnywhere) float PassHeight = 1.35f;
    UPROPERTY(EditAnywhere) float InboundHeight = 1.3f;
    UPROPERTY(EditAnywhere) float HandOffset = .25f;
    UPROPERTY(EditAnywhere) float WingDepth = .42f;
};

UCLASS()
class UHoopsAssetsCommandlet : public UCommandlet
{
    GENERATED_BODY()
  public:
    UHoopsAssetsCommandlet();
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Hoops|Import")
    static bool BakeRosterOnly();
#endif
    virtual int32 Main(const FString &Params) override;
};
