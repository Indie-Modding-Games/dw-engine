#pragma once

#include <CardDuelCards.hpp>
#include <CoreError.hpp>

#include <optional>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
}

// Reads the duel/ folder of the card pack (cards.yaml, decks.yaml, ai.yaml; schemas
// packages/content/schemas/duel_*.schema.json).
namespace dwe::game::card_duel {

inline constexpr std::string_view CardsAssetId = "duel/cards";
inline constexpr std::string_view DecksAssetId = "duel/decks";
inline constexpr std::string_view AiListsAssetId = "duel/ai";
inline constexpr std::string_view TextsAssetId = "duel/texts";

core::Result<std::vector<CardDef>> parseDuelCards(std::string_view yaml);
core::Result<std::vector<DeckDef>> parseDuelDecks(std::string_view yaml);
core::Result<AiCardLists> parseDuelAiLists(std::string_view yaml);

// The cards whose English text is the game's own instead of the card pack's (duel/texts.yaml).
core::Result<std::vector<CardId>> parseOwnEnglishCards(std::string_view yaml);

// Puts the three together and checks that every deck and list names known cards.
core::Result<CardDuelData> makeCardDuelData(std::vector<CardDef> cards, std::vector<DeckDef> decks,
                                            AiCardLists ai);

// The data of the mounted packs, or nothing when no pack has duel/cards (no card disc: the duels
// stay locked).
core::Result<std::optional<CardDuelData>> loadCardDuelData(const assets::VirtualFileSystem& vfs);

// The cards of the mounted packs' duel/texts; none without the document.
core::Result<std::vector<CardId>> loadOwnEnglishCards(const assets::VirtualFileSystem& vfs);

} // namespace dwe::game::card_duel
