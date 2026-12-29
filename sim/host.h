#pragma once
// Shared data host for headless and embedded matches. See docs/simulation.md.
#include "Match.h"
#include "PolicyValidation.h"
#include "DunkFlight.h"
#include "SetBook.h"
#include "ShotOpenness.h"
#include <cstddef>
#include "Json.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TrioMotion.h"

namespace RimBridge {
// Reject an explicit, malformed restriction instead of silently widening the card.
inline bool ReadActivation(FUltimateActivation& Rule, const FJsonValue& Value) {
    if (Value.Type != EJson::Object || !Value.ObjVal) return false;
    using A = FUltimateActivation;
    Rule = {};
    for (const auto& Field : Value.ObjVal->Values) {
        if (!Field.Value) return false;
        const auto& Name = Field.Key;
        const auto& V = *Field.Value;
        if (Name == "MinM") { if (!V.TryGetNumber(Rule.MinM)) return false; }
        else if (Name == "MaxM") { if (!V.TryGetNumber(Rule.MaxM)) return false; }
        else if (Name == "ArcMarginM") { if (!V.TryGetNumber(Rule.ArcMarginM)) return false; }
        else if (Name == "MaxBeyondM") { if (!V.TryGetNumber(Rule.MaxBeyondM)) return false; }
        else if (V.Type != EJson::String) return false;
        else if (Name == "Possession") {
            if (V.StrVal == "Offense") Rule.Possession = A::EPossession::Offense;
            else if (V.StrVal == "Defense") Rule.Possession = A::EPossession::Defense;
            else if (V.StrVal == "Either") Rule.Possession = A::EPossession::Either;
            else return false;
        } else if (Name == "Role") {
            if (V.StrVal == "Any") Rule.Role = A::ERole::Any;
            else if (V.StrVal == "Ballhandler") Rule.Role = A::ERole::Ballhandler;
            else if (V.StrVal == "OffBall") Rule.Role = A::ERole::OffBall;
            else return false;
        } else if (Name == "Basket") {
            if (V.StrVal == "Attacking") Rule.Basket = A::EBasket::Attacking;
            else if (V.StrVal == "Opponent") Rule.Basket = A::EBasket::Opponent;
            else if (V.StrVal == "Own") Rule.Basket = A::EBasket::Own;
            else return false;
        } else if (Name == "Zone" || Name == "ManualZone") {
            auto& Zone = Name == "Zone" ? Rule.Zone : Rule.ManualZone;
            if (V.StrVal == "Anywhere") Zone = A::EZone::Anywhere;
            else if (V.StrVal == "Frontcourt") Zone = A::EZone::Frontcourt;
            else if (V.StrVal == "Paint") Zone = A::EZone::Paint;
            else if (V.StrVal == "InsideArc") Zone = A::EZone::InsideArc;
            else if (V.StrVal == "StrictInsideArc") Zone = A::EZone::StrictInsideArc;
            else if (V.StrVal == "OutsideArc") Zone = A::EZone::OutsideArc;
            else if (V.StrVal == "Inherit") Zone = A::EZone::Inherit;
            else return false;
        } else return false;
    }
    return Rule.Configured() && Rule.Valid();
}
}
#include "generated_data_loader.inl"
#include "parity_data_loader.inl"
#include "trio_loader.inl"
namespace RimBridge {

static bool GInitialized = false;

inline constexpr float JumperTargetS = .60f;

inline void ConfigureMatch(FMatch& match, bool fastPullUp) {
    match.ConfigureQuickMatch();
    match.ManualDefense = match.TeamSize == 3;
    match.LateClockFades = match.TeamSize == 3;
    match.T.Spin.Enabled = false;
    match.LegendaryDurationS = 0.f;
    match.T.Perfect = fastPullUp ? .5f : JumperTargetS;
}

inline void ConfigureLive(FMatch& match) {
    match.FirstStepEnabled = true;
    match.PlayThroughScreens = true;
    match.LateClockFades = false;
    // Normal clock speed except for each ultimate's authored CinemaRate.
    match.T.Dilation = 1.f;
}

inline float StartingStamina(FMatch& match, int slot, int rating) {
    if (!match.IsPlayer(slot) || match.Live != 0 || rating < 40 || rating > 99) return 0;
    auto& player = match.A[slot];
    player.TurboLimit = rating <= 80 ? rating + 20.f : 2.f * rating - 60.f;
    player.Fuel = player.TurboLimit;
    return player.TurboLimit;
}

static bool ReadJsonFile(const char* RelPath, TSharedPtr<FJsonObject>& Out) {
    FString Text;
    FString Full = FPaths::ProjectDir() / RelPath;
    if (!FFileHelper::LoadFileToString(Text, *Full)) {
        std::fprintf(stderr, "[RimBridge] Missing file: %s\n", *Full);
        return false;
    }
    return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Out);
}

static bool FlattenNumbers(const TSharedPtr<FJsonValue>& Value, FString Key, TMap<FName, TArray<float>>& Out) {
    if (!Value) return false;
    if (Value->Type == EJson::Object) {
        for (auto& Pair : Value->AsObject()->Values)
            if (!FlattenNumbers(Pair.Value, Key + Pair.Key, Out)) return false;
        return true;
    }
    if (Value->Type == EJson::Array) {
        for (auto& Item : Value->AsArray())
            if (!FlattenNumbers(Item, Key, Out)) return false;
        return true;
    }
    if (Value->Type == EJson::Boolean)
        Out.FindOrAdd(FName(Key)).Add(Value->AsBool() ? 1.f : 0.f);
    else if (Value->Type == EJson::Number && FMath::IsFinite(Value->AsNumber()))
        Out.FindOrAdd(FName(Key)).Add(static_cast<float>(Value->AsNumber()));
    else
        return false;
    return true;
}

static bool LoadSectionFromRoot(const FJsonObject& Root, const char* Key, TMap<FName, TArray<float>>& Out) {
    Out.Empty();
    auto Val = Root.TryGetField(Key);
    return Val && FlattenNumbers(Val, TEXT(""), Out);
}

// The sample Core tests with. A product passes its own.
inline FString RosterPath() { return FPaths::ProjectDir() / TEXT("../examples/roster/players.json"); }

// Hidden zone values are authored against these ratings.
inline void SetRatingBase(FAthleteRow& Row) {
    Row.Hidden.BaseFinish = Row.Finish;
    Row.Hidden.BaseRange = Row.Range;
}

// Players and their cards share one file and are read separately.
inline bool ReadRoster(const FString& Path, void (*Read)(FAthleteRow&, const FJsonObject&),
                       RosterTable& Table, TArray<TSharedPtr<FJsonValue>>& Items) {
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *Path) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Items)) {
        std::fprintf(stderr, "[RimBridge] Failed to load roster %s\n", *Path);
        return false;
    }
    for (const auto& Item : Items) {
        if (!Item || Item->Type != EJson::Object || !Item->ObjVal) continue;
        FAthleteRow Row;
        Read(Row, *Item->ObjVal);
        FString Name = Item->ObjVal->GetStringField(TEXT("Name"));
        if (Name.IsEmpty()) Name = Row.Id.ToString();
        if (!Row.UltimateActivation.Valid()) {
            std::fprintf(stderr, "[RimBridge] Invalid UltimateActivation for %s in %s\n", *Name, *Path);
            return false;
        }
        const FName Key(Name);
        if (Row.Id.IsNone()) Row.Id = Key;
        if (Item->ObjVal->HasField(TEXT("Hidden"))) SetRatingBase(Row);
        Table.AddRow(Key, Row);
    }
    return true;
}

static bool InitDataTables(const char* tuning, const FString& roster = RosterPath()) {
    if (GInitialized) return true;

    // 1. Load DefaultGame.ini
    FString IniText;
    if (!FFileHelper::LoadFileToString(IniText, *(FPaths::ProjectConfigDir() / TEXT("DefaultGame.ini")))) return false;
    GConfigInstance.LoadIniString(IniText.Data);

    // 2. Load every player's ratings, style and body. Cards stay out, see examples/roster.
    GRosterTable = std::make_unique<RosterTable>();
    TArray<TSharedPtr<FJsonValue>> Items;
    if (!ReadRoster(roster, LoadFAthleteRow, *GRosterTable, Items)) return false;

    // 3. Build FCourtRules ("QuickMatch") into DT_Rules
    FCourtRules Rules;

    // ROUND3_TUNING.json
    TSharedPtr<FJsonObject> Round3;
    if (ReadJsonFile("../design/ROUND3_TUNING.json", Round3)) {
        if (auto Cross = Round3->GetObjectField(TEXT("Crossover"))) {
            for (auto& Entry : Cross->Values) {
                FString K = Entry.Key;
                if (Entry.Value->Type == EJson::Array) {
                    const auto& Pair = Entry.Value->AsArray();
                    if (Pair.Num() == 2) {
                        SetCourtRuleFloat(Rules, FName(K + "Start"), static_cast<float>(Pair[0]->AsNumber()));
                        SetCourtRuleFloat(Rules, FName(K + "End"), static_cast<float>(Pair[1]->AsNumber()));
                    }
                } else if (Entry.Value->Type == EJson::Number) {
                    SetCourtRuleFloat(Rules, FName(K), static_cast<float>(Entry.Value->AsNumber()));
                }
            }
        }
    } else return false;

    LoadParityData(Rules);
    if (!RimParity::LoadTrio(Rules) || !RimParity::Ready(Rules)) return false;

    // AI_TUNING.json
    TSharedPtr<FJsonObject> AiRoot;
    FString policy;
    if (!FFileHelper::LoadFileToString(policy, tuning) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(policy), AiRoot)) {
        std::fprintf(stderr, "[RimBridge] Failed to load AI_TUNING.json\n");
        return false;
    }
    double Schema = 0;
    if (!AiRoot->TryGetNumberField("schema", Schema) || Schema != 1) return false;
    Rules.Schema = 1;
    auto Load = [&](const char* Key, auto Reader, auto& Section) {
        TMap<FName, TArray<float>> Values;
        if (LoadSectionFromRoot(*AiRoot, Key, Values) && Reader(Values, Section)) return true;
        std::fprintf(stderr, "[RimBridge] Invalid AI section %s\n", Key);
        return false;
    };
    if (!Load("decision", LoadSection_FHoopsDecision, Rules.Decision) ||
        !Load("drive", LoadSection_FHoopsDrive, Rules.Drive) ||
        !Load("shot", LoadSection_FHoopsShot, Rules.Shot) ||
        !Load("pass", LoadSection_FHoopsPass, Rules.Pass) ||
        !Load("partner", LoadSection_FHoopsPartner, Rules.Partner) ||
        !Load("defense", LoadSection_FHoopsDefense, Rules.Defense) ||
        !Load("ability", LoadSection_FHoopsAbility, Rules.Ability) ||
        !Load("verification", LoadSection_FHoopsVerification, Rules.Verification) ||
        !Load("sharedReference", LoadSection_FHoopsSharedReference, Rules.SharedReference) ||
        !ValidateAndDerivePolicy(Rules)) {
        std::fprintf(stderr, "Invalid AI tuning. Check the section schema and constraints in PolicyValidation.h.\n");
        return false;
    }

    GRules = std::make_unique<FCourtRules>(Rules);
    GInitialized = true;
    return true;
}

} // namespace RimBridge
