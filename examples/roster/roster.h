#pragma once
// Who holds what. Core ships the mechanics but deals nobody an Ultimate, a skill or a passive.
// This deals the cards in a players.json. The one beside it is Core's test sample.
// Live and Circuit keep their own players.json and use this same plugin.
#include "../../sim/host.h"
namespace RimRoster {

// Card fields only, by player. Ratings and style stay on RimBridge::GRosterTable.
inline RimBridge::RosterTable Cards;

inline bool ValidActivation(const FAthleteRow& card) {
    // Undealt players and independent custom plugins need no stock policy.
    return card.UltimateActivation.Valid() && (card.UltimateActivation.Configured() ||
        card.UltimatePrimary.IsEmpty() || card.UltimatePrimary==FMatchPlugin::Custom);
}

// Reads the card fields from the same file as RimBridge::InitDataTables. Call it after that.
// A player it leaves out simply holds nothing.
inline bool Load(const FString& path = RimBridge::RosterPath()) {
    Cards = {};
    TArray<TSharedPtr<FJsonValue>> items;
    if (!RimBridge::ReadRoster(path, LoadCard, Cards, items)) return false;
    RimParity::Ultimates(items, Cards);

    // Cards name the Ultimates they answer by title. The rules compare UltimatePrimary.
    TMap<FString, FString> primaries;
    for (FName key : Cards.GetRowNames()) {
        const auto* card = Cards.FindRow(key);
        if (!ValidActivation(*card)) {
            std::fprintf(stderr, "[RimRoster] Missing UltimateActivation for %s in %s\n", *key.ToString(), *path);
            return false;
        }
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

    return true;
}

inline const FAthleteRow* Card(const FMatch& match, int slot, FName from) {
    return match.IsPlayer(slot) ? Cards.FindRow(from.IsNone() ? match.Data[slot].Id : from) : nullptr;
}
// Replace the entire deal together, including optional, product-owned shot timing.
// A null card explicitly clears the slot. Failed lookups must leave it intact.
inline bool Equip(FMatch& match, int slot, const FAthleteRow* card, const FMatch::FShotSetup* setup = nullptr) {
    if (!match.IsPlayer(slot) || (!card && setup)) return false;
    if (card && (card->UltimatePrimary.IsEmpty() || !ValidActivation(*card))) return false;
    if (card) CopyUltimate(match.Data[slot], *card);
    else CopyUltimate(match.Data[slot], {});
    match.ShotSetup[slot] = setup;
    return true;
}
// Hand a slot any player's Ultimate, their own by default. False if that player has none.
inline bool GrantUltimate(FMatch& match, int slot, FName from = NAME_None) {
    const auto* card = Card(match, slot, from);
    return card && Equip(match, slot, card);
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
