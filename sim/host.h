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
#include "generated_data_loader.inl"
#include "parity_data_loader.inl"
#include "trio_loader.inl"
namespace RimBridge {

static bool GInitialized = false;

inline constexpr float JumperTargetS = .60f;

inline void ConfigureMatch(FMatch& match, bool fastPullUp) {
    match.ConfigureQuickMatch();
    match.ManualDefense = match.TeamSize == 3;
    match.T.Spin.Enabled = false;
    match.LegendaryDurationS = 0.f;
    match.T.Perfect = fastPullUp ? .5f : JumperTargetS;
}

inline void ConfigureLive(FMatch& match) {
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
        return Key.Equals(TEXT("lineup"), ESearchCase::IgnoreCase);
    return true;
}

static bool LoadSectionFromRoot(const FJsonObject& Root, const char* Key, TMap<FName, TArray<float>>& Out) {
    Out.Empty();
    auto Val = Root.TryGetField(Key);
    return Val && FlattenNumbers(Val, TEXT(""), Out);
}

static bool InitDataTables(const char* tuning) {
    if (GInitialized) return true;

    // 1. Load DefaultGame.ini
    FString IniText;
    if (!FFileHelper::LoadFileToString(IniText, *(FPaths::ProjectConfigDir() / TEXT("DefaultGame.ini")))) return false;
    GConfigInstance.LoadIniString(IniText.Data);

    // 2. Load ABILITIES_V2.json into DT_AbilitiesV2
    GRosterTable = std::make_unique<RosterTable>();
    FString AbilitiesJson;
    if (!FFileHelper::LoadFileToString(AbilitiesJson, *(FPaths::ProjectDir() / TEXT("../design/ABILITIES_V2.json")))) {
        std::fprintf(stderr, "[RimBridge] Failed to load ABILITIES_V2.json\n");
        return false;
    }
    TArray<TSharedPtr<FJsonValue>> RosterArr;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(AbilitiesJson), RosterArr)) {
        std::fprintf(stderr, "[RimBridge] Failed to parse ABILITIES_V2.json\n");
        return false;
    }
    TMap<FString, FString> Primaries;
    for (const auto& Item : RosterArr) {
        if (!Item || Item->Type != EJson::Object || !Item->ObjVal) continue;
        FAthleteRow Row;
        LoadFAthleteRow(Row, *Item->ObjVal);
        FString NameStr = Item->ObjVal->GetStringField(TEXT("Name"));
        if (NameStr.IsEmpty()) NameStr = Row.Id.ToString();
        FName RowKey(NameStr);
        if (Row.Id.IsNone()) Row.Id = RowKey;
        if (!Row.UltimateName.IsEmpty() && !Row.UltimatePrimary.IsEmpty())
            Primaries.Add(Row.UltimateName, Row.UltimatePrimary);
        GRosterTable->AddRow(RowKey, Row);
    }
    // Resolve UltimateAnswers from card copy to UltimatePrimary (exact HoopsData.cpp logic)
    for (FName Key : GRosterTable->GetRowNames()) {
        auto* Row = GRosterTable->FindRow(Key);
        if (!Row || Row->UltimateAnswers.IsEmpty()) continue;
        TArray<FString> Answers;
        Row->UltimateAnswers.ParseIntoArray(Answers, TEXT("|"));
        FString Joined;
        for (int i = 0; i < Answers.Num(); ++i) {
            if (i > 0) Joined += "|";
            if (const FString* P = Primaries.Find(Answers[i])) Joined += *P;
            else Joined += Answers[i];
        }
        Row->UltimateAnswers = Joined;
    }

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

    LoadParityData(Rules, *GRosterTable);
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

    const auto Verification = AiRoot->GetObjectField("verification");
    TArray<FString> Names;
    if (!Verification || !Verification->TryGetStringArrayField("lineup", Names) || Names.Num()!=4) return false;
    for (const auto& Name : Names) {
        const auto* Athlete = GRosterTable->FindRow(FName(Name));
        if (!Athlete || !Athlete->InPublicPool()) return false;
        Rules.Verification.Lineup.Add(FName(Name));
    }

    // The expansion kits share animation templates, but have their own ratings.
    const auto preview = [](const char* source, const char* id, const char* name, const char* number) {
        const auto* original = GRosterTable->FindRow(FName(source));
        if (!original || GRosterTable->FindRow(FName(id))) return;
        FAthleteRow row = *original;
        row.Id = FName(id);
        row.DisplayName = row.FullName = FString(name);
        row.JerseyNumber = FString(number);
        const bool shooter = row.Id == "kira";
        if (shooter) {
            row.Pace=77; row.Handle=82; row.Range=86; row.Finish=54;
            row.Power=35; row.Steal=50; row.Block=36;
        } else {
            row.Pace=78; row.Handle=89; row.Range=69; row.Finish=77;
            row.Power=37; row.Steal=45; row.Block=25;
        }
        row.UltimateName = shooter ? "Shooting Star" : "Tornado";
        row.UltimatePrimary = shooter ? "ShootingStar" : "Tornado";
        row.UltimateClip = FName(shooter ? "Photo_Finish" : "Double_Helix");
        row.UltimateTrigger = shooter ? "Just outside the three-point line (within 0.75 m)" : "Inside the three-point arc";
        row.UltimateEffect = shooter ? "Fake a three and soar from the stripe" : "Drive into a double-spin slam";
        row.UltimateCounterplay = "Stop the drive during the gather";
        row.UltimatePoints = 2;
        row.UltimateTiming = {};
        row.UltimateMinM = 0;
        row.UltimateMaxM = 16;
        row.UltimateCatchS = 0;
        row.UltimateTellS = shooter ? .40f : .23f;
        row.UltimateTakeoffS = shooter ? .50f : .32f;
        row.UltimateFlightS = shooter ? 1.32f : 1.38f;
        GRosterTable->AddRow(row.Id, row);
    };
    preview("camille_laurent", "kira", "Kira", "30");
    preview("luana_ferraz", "roxy", "Roxy", "9");
    GRules = std::make_unique<FCourtRules>(Rules);
    GInitialized = true;
    return true;
}

} // namespace RimBridge
