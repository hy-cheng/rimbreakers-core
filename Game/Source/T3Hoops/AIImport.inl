#include "PolicyValidation.h"
// Import into the cooked QuickMatch row. Arrays of [x,y] are stored in interleaved order.
using FNumbers = TMap<FName, TArray<float>>;
static bool FlattenRules(const TSharedPtr<FJsonValue>& Value, FString Key, FNumbers& Out)
{
    if (Value->Type == EJson::Object)
    {
        for (auto& Pair : Value->AsObject()->Values)
            if (!FlattenRules(Pair.Value, Key + FString(Pair.Key.ToView()), Out))
                return false;
        return true;
    }
    if (Value->Type == EJson::Array)
    {
        for (auto& Item : Value->AsArray())
            if (!FlattenRules(Item, Key, Out))
                return false;
        return true;
    }
    if (Value->Type == EJson::Boolean)
        Out.FindOrAdd(FName(Key)).Add(Value->AsBool());
    else if (Value->Type == EJson::Number && FMath::IsFinite(Value->AsNumber()))
        Out.FindOrAdd(FName(Key)).Add(Value->AsNumber());
    else
        return Key.Equals(TEXT("lineup"), ESearchCase::IgnoreCase);
    return true;
}

template<class Section> static bool ReadSection(FJsonObject& Root, const TCHAR* Key, Section& Data)
{
    FNumbers Values;
    auto Value = Root.TryGetField(Key);
    if (!Value || !FlattenRules(Value, TEXT(""), Values))
        return false;
    for (TFieldIterator<FProperty> It(Section::StaticStruct()); It; ++It)
    {
        if (It->GetFName() == "Lineup")
            continue;
        const auto* Numbers = Values.Find(It->GetFName());
        if (!Numbers || Numbers->IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("Missing AI rule %s.%s"), Key, *It->GetName());
            return false;
        }
        if (auto* Scalar = CastField<FFloatProperty>(*It))
        {
            if (Numbers->Num() != 1)
                return false;
            Scalar->SetPropertyValue_InContainer(&Data, (*Numbers)[0]);
        }
        else
        {
            if (It->GetFName() != "AnglesDeg" && (Numbers->Num() < 2 || Numbers->Num() % 2))
                return false;
            *It->ContainerPtrToValuePtr<TArray<float>>(&Data) = *Numbers;
        }
    }
    return true;
}
static bool ImportPolicy(FCourtRules& R, const UDataTable& Roster)
{
    FString Json;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Json, *(FPaths::ProjectDir() / TEXT("../design/AI_TUNING.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) ||
        !Root->TryGetNumberField(TEXT("schema"), R.Schema) || R.Schema != 1 ||
        !ReadSection(*Root, TEXT("decision"), R.Decision) || !ReadSection(*Root, TEXT("drive"), R.Drive) ||
        !ReadSection(*Root, TEXT("shot"), R.Shot) || !ReadSection(*Root, TEXT("pass"), R.Pass) ||
        !ReadSection(*Root, TEXT("partner"), R.Partner) || !ReadSection(*Root, TEXT("defense"), R.Defense) ||
        !ReadSection(*Root, TEXT("ability"), R.Ability) || !ReadSection(*Root, TEXT("verification"), R.Verification) ||
        !ReadSection(*Root, TEXT("sharedReference"), R.SharedReference))
        return false;
    if (!ValidateAndDerivePolicy(R)) return false;
    const auto& S = R.SharedReference;
    TArray<FString> Names;
    if (!Root->GetObjectField(TEXT("verification"))->TryGetStringArrayField(TEXT("lineup"), Names) || Names.Num()!=4)
        return false;
    for (const auto& Name : Names)
    {
        const auto* Athlete=Roster.FindRow<FAthleteRow>(FName(Name), TEXT("AI"));
        if (!Athlete || !Athlete->InPublicPool())
            return false;
        R.Verification.Lineup.Add(FName(Name));
    }
    for (FName Key : Roster.GetRowNames())
    {
        auto* Row = Roster.FindRow<FAthleteRow>(Key, TEXT("AI"));
        if (Row->bIsBoss && Row->UltimatePrimary.IsEmpty() && !Row->UltimateCost) continue;
        if (Row->UltimateCost != R.MeterMax || Row->SignatureCost != S.AbilitySkillCost ||
            (Row->Archetype == "Offense" && Row->UltimateTellS != S.AbilityTellS))
            return false;
    }
    auto Equal = [](float A,float B) {return FMath::IsNearlyEqual(A,B,.0001f);};
    return
        Equal(S.MovementBaseMps, R.Speed) &&
        Equal(S.MovementPaceScale, R.PaceScale) &&
        Equal(S.MovementSprint, R.Sprint) &&
        Equal(S.MovementSprintCostPerS, R.SprintCost) &&
        Equal(S.MovementPlantS, R.PlantTime) &&
        Equal(S.MovementPlantMaxMps, R.PlantSpeed) &&
        Equal(S.MovementGapM, R.Gap) &&
        Equal(S.MovementSeparationM, R.Separate) &&
        Equal(S.ClockPossessionS, R.Possession) &&
        Equal(S.ClockOffensiveBoardS, R.SecondChance) &&
        Equal(S.ShotInside, R.Inside) &&
        Equal(S.ShotOutside, R.Outside) &&
        Equal(S.ShotUnderM, R.Under) &&
        Equal(S.ShotCloseM, R.Close) &&
        Equal(S.ShotArcM, R.Arc) &&
        Equal(S.ShotBasePct, R.BaseMake) &&
        Equal(S.ShotRatingScale, R.RatingScale) &&
        Equal(S.ShotDeepPerM, R.Deep) &&
        Equal(S.ShotContestPct, R.Contest) &&
        Equal(S.ShotContestM, R.ContestRadius) &&
        Equal(S.ShotPalmM, R.HandRange) &&
        Equal(S.ShotFadePct, R.FadePenalty) &&
        Equal(S.ShotRailBoost, R.RailBoost) &&
        Equal(S.ShotMinPct, R.MinMake) &&
        Equal(S.ShotMaxPct, R.MaxMake) &&
        Equal(S.ShotPerfectS, R.Perfect) &&
        Equal(S.ShotPerfectWindowS, R.Window) &&
        Equal(S.ShotLateS, R.Late) &&
        Equal(S.ShotBonusPct, R.Bonus) &&
        Equal(S.ShotPenaltyPct, R.Penalty) &&
        Equal(S.ShotReadS, R.ReadTime) &&
        Equal(S.ShotMaxHoldS, R.MaxHold) &&
        Equal(S.ShotLayDelayS, R.LayTime) &&
        Equal(S.ShotDunkS, R.DunkTime) &&
        Equal(S.ShotPowerCost, R.DunkCost) &&
        Equal(S.PassSpeedMpsChest, R.PassSpeed) &&
        Equal(S.PassSpeedMpsBounce, R.BounceSpeed) &&
        Equal(S.PassSpeedMpsLob, R.LobSpeed) &&
        Equal(S.PassPickM, R.Intercept) &&
        Equal(S.PassStealScale, R.InterceptScale) &&
        Equal(S.PassInwardMps, R.DriveSpeed) &&
        Equal(S.CrossBasePct, R.BreakBasePct) &&
        Equal(S.CrossScale, R.HandleMinusGuardScale) &&
        Equal(S.CrossRepeatPenalty, R.RepeatPenaltyPoints) &&
        Equal(S.CrossMinPct, R.BreakMinPct) &&
        Equal(S.CrossMaxPct, R.BreakMaxPct) &&
        Equal(S.CrossTargetM, R.TargetRangeM) &&
        Equal(S.CrossRepeatS, R.ResetGapS) &&
        Equal(S.CrossDurationS, R.DurationS) &&
        Equal(S.CrossFirstExposureS[0], R.FirstExposureSStart) &&
        Equal(S.CrossFirstExposureS[1], R.FirstExposureSEnd) &&
        Equal(S.CrossRepeatExposureS[0], R.RepeatExposureSStart) &&
        Equal(S.CrossRepeatExposureS[1], R.RepeatExposureSEnd) &&
        Equal(S.CrossRepeatPokeM, R.RepeatPokeRangeM) &&
        Equal(S.CrossRepeatAngleDeg, R.RepeatPokeHalfAngleDeg) &&
        Equal(S.DefensePokeS, R.Poke) &&
        Equal(S.DefensePokeM, R.StealRange) &&
        Equal(S.DefenseCatchExposureS, R.Exposure) &&
        Equal(S.DefenseWhiffS, R.Miss) &&
        Equal(S.DefenseJumpS, R.Jump) &&
        Equal(S.DefenseLandS, R.Land) &&
        Equal(S.DefenseBlockS[0], R.BlockStart) &&
        Equal(S.DefenseBlockS[1], R.BlockEnd) &&
        Equal(S.DefenseReachM, R.Reach) &&
        Equal(S.DefenseBlockScale, R.BlockScale) &&
        Equal(S.DefensePowerScale, R.BlockPowerScale) &&
        Equal(S.DefenseFadeScale, R.FadeReach) &&
        Equal(S.AbilityTellExposureS[0], R.TellStart) &&
        Equal(S.AbilityTellExposureS[1], R.TellEnd) &&
        Equal(S.AbilityMarginCatchS, R.CatchWindow) &&
        Equal(S.AbilityCometM[0], R.CometMin) &&
        Equal(S.AbilityCometM[1], R.CometMax) &&
        Equal(S.AbilityRushRangeM, R.RushRange) &&
        Equal(S.AbilityRoofZoneM, R.RoofZone) &&
        Equal(R.Cone, FMath::Cos(FMath::DegreesToRadians(S.ShotFaceDeg))) &&
        Equal(R.AiReactionS, R.Decision.PerceptionS) && Equal(R.TeamDelay, R.Defense.ReachSpacingS) &&
        Equal(R.Retreat, R.Defense.PostWhiffRecoverS) && Equal(R.ScreenCooldown, R.Partner.ScreenCooldownS);
}
