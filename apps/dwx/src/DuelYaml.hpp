#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <DuelCards.hpp>
#include <DuelTables.hpp>

#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "extractor.hpp"

// The documents of the duel_base pack, built from what packages/formats reads of the card game's
// disc (apps/docs/formats/card-duel.md). duel/cards, duel/decks and duel/ai follow what the card
// duel's loader reads (packages/game/card_duel/src/Loader.cpp); names and texts go to text tables.
namespace dwe::dwx::duel_yaml {

// The flat text table of one source: <block>.<NNNN> to text, in key order.
class TextTable {
public:
  // Adds a disc text, its inline icons turned into tags; an empty one is left out.
  void add(std::string_view block, std::size_t index, std::string_view raw);
  // Adds a text already tagged; an empty one is left out.
  void addTagged(std::string_view block, std::size_t index, std::string tagged);
  [[nodiscard]] core::YamlNode node() const;

private:
  std::map<std::string, std::string> texts_;
};

core::YamlNode cardsDocument(const formats::duel::CardTable& cards);
core::YamlNode decksDocument(const formats::duel::DeckTable& decks);
// card_name, card_attack_0..2, card_text (its lines joined with {br}), deck_name, deck_owner.
TextTable cardTexts(const formats::duel::CardTable& cards, const formats::duel::DeckTable& decks);

core::YamlNode aiDocument(const formats::duel::DuelBattleTables& tables);

struct Document {
  std::string_view id;
  core::YamlNode node;
};

// Adds the documents, each under its asset id, to the extraction.
core::Result<void> addDocuments(Extraction& extraction, std::span<const Document> documents);
// Adds the English text table text/en/<source>.
core::Result<void> addTexts(Extraction& extraction, std::string_view source,
                            const TextTable& table);

} // namespace dwe::dwx::duel_yaml
