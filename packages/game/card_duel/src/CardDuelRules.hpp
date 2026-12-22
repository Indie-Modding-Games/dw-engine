#pragma once

#include <CardDuelAi.hpp>
#include <CoreError.hpp>

#include <array>
#include <cstdint>
#include <string_view>

namespace dwe::ruleset {
struct Section;
}

// rules/<id>/card_duel.yaml: the card duels inside the game (the card dispenser's practice and
// training), apps/docs/modules/game/card_duel.md#duels-in-the-game.
namespace dwe::game::card_duel {

inline constexpr std::string_view CardDuelSectionName = "card_duel";
inline constexpr std::size_t TrainingLevels = 3;

// The opponents one training level draws from: a range of the pack's decks.
struct TrainingLevel {
  std::uint16_t firstDeck = 0;
  std::uint16_t lastDeck = 0;
  std::uint8_t skill = 0;
  std::int32_t bits = 0;
};

struct CardDuelRules {
  // The story variable routine 265 writes its answer to.
  std::int64_t resultVariable = 0;
  // The deck the dispenser lends for a save's first duel.
  std::uint16_t starterDeck = 0;
  std::uint16_t practiceDeck = 0;
  std::uint8_t practiceSkill = 0;
  std::array<TrainingLevel, TrainingLevels> training{};
};

[[nodiscard]] core::Result<CardDuelRules> parseCardDuelRules(const ruleset::Section& section);

// The skill of a tier number, clamped to the tiers there are.
[[nodiscard]] AiSkill skillTier(std::uint8_t tier);

} // namespace dwe::game::card_duel
