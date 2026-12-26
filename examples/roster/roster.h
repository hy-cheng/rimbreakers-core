#pragma once
// Who holds what. Core ships the mechanics but deals nobody an Ultimate, a skill or a passive.
// This is the current roster doing that as a plugin. Copy it to build a different one.
#include "../../sim/host.h"
namespace RimRoster {

// Card fields only, by player. Ratings and style stay on RimBridge::GRosterTable.
inline RimBridge::RosterTable Cards;

// Reads the card fields of any file shaped like design/ABILITIES_V2.json, which is the default.
// A player it leaves out simply holds nothing. Call after RimBridge::InitDataTables.
inline bool Load(FString path = {}) {
    if (path.IsEmpty()) path = RimBridge::RosterPath();
    Cards = {};
    TArray<TSharedPtr<FJsonValue>> items;
    if (!RimBridge::ReadRoster(path, LoadCard, Cards, items)) return false;
    RimParity::Ultimates(items, Cards);

    // Cards name the Ultimates they answer by title. The rules compare UltimatePrimary.
    TMap<FString, FString> primaries;
    for (FName key : Cards.GetRowNames()) {
        const auto* card = Cards.FindRow(key);
        if (!card->UltimateName.IsEmpty() && !card->UltimatePrimary.IsEmpty())
            primaries.Add(card->UltimateName, card->UltimatePrimary);
    }
    for (FName key : Cards.GetRowNames()) {
        auto* card = Cards.FindRow(key);
        TArray<FString> answers;
        card->UltimateAnswers.ParseIntoArray(answers, TEXT("|"));
        FString joined;
        for (int i = 0; i < answers.Num(); ++i) {
            if (i > 0) joined += "|";
            const FString* primary = primaries.Find(answers[i]);
            joined += primary ? *primary : answers[i];
        }
        card->UltimateAnswers = joined;
    }

    // League guests borrow a card's costs and copy, but fly their own dunk and have no skill.
    const auto guest = [](const char* source, const char* id) {
        const auto* original = Cards.FindRow(FName(source));
        if (!original || Cards.FindRow(FName(id))) return;
        FAthleteRow card = *original;
        card.Id = FName(id);
        card.SignatureClip = NAME_None;
        card.UltimateName = GuestUltimateName(card.Id);
        const bool shooter = card.Id == "kira";
        card.UltimatePrimary = shooter ? "ShootingStar" : "Tornado";
        card.UltimateClip = FName(shooter ? "Photo_Finish" : "Double_Helix");
        card.UltimateTrigger = shooter ? "Just outside the three-point line (within 0.75 m)" : "Inside the three-point arc";
        card.UltimateEffect = shooter ? "Fake a three and soar from the stripe" : "Drive into a double-spin slam";
        card.UltimateCounterplay = "Stop the drive during the gather";
        card.UltimatePoints = 2;
        card.UltimateTiming = {};
        card.UltimateMinM = 0;
        card.UltimateMaxM = 16;
        card.UltimateCatchS = 0;
        card.UltimateTellS = shooter ? .40f : .23f;
        card.UltimateTakeoffS = shooter ? .50f : .32f;
        card.UltimateFlightS = shooter ? 1.32f : 1.38f;
        Cards.AddRow(card.Id, card);
    };
    guest("camille_laurent", "kira");
    guest("luana_ferraz", "roxy");

    RimBridge::GRosterTable->Exhibition = {"val_kovacs", "mina_takahashi", "camille_laurent",
                                           "amara_okafor", "ishani_menon", "sina_taufa"};
    return true;
}

inline const FAthleteRow* Card(const FMatch& match, int slot, FName from) {
    return match.IsPlayer(slot) ? Cards.FindRow(from.IsNone() ? match.Data[slot].Id : from) : nullptr;
}
// Hand a slot any player's Ultimate, their own by default. False if that player has none.
inline bool GrantUltimate(FMatch& match, int slot, FName from = NAME_None) {
    const auto* card = Card(match, slot, from);
    if (!card || card->UltimatePrimary.IsEmpty()) return false;
    CopyUltimate(match.Data[slot], *card);
    return true;
}
// The regular skill and passive come as a pair. Skills are retired in 3v3, passives are not.
inline bool GrantSkill(FMatch& match, int slot, FName from = NAME_None) {
    const auto* card = Card(match, slot, from);
    if (!card || card->SignatureClip.IsNone()) return false;
    match.Data[slot].SignatureClip = card->SignatureClip;
    return true;
}

// Everyone it covers starts with their own card.
struct Deck : FMatchPlugin {
    void Begin(FMatch& match) override {
        for (int i : match.Players())
            if (Has(i)) { GrantUltimate(match, i); GrantSkill(match, i); }
        Seats = 0; // Dealt. Nothing left to run during play.
    }
};
inline void Deal(FMatch& match, uint8 seats = FMatch::AllSeats) {
    match.Attach(std::make_unique<Deck>(), seats);
}

} // namespace RimRoster
