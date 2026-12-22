#pragma once

#include <CardDuelAi.hpp>
#include <CardDuelEffects.hpp>

#include <cstdint>
#include <span>

// What the computer reads of the table.
namespace dwe::game::card_duel::ai {

inline constexpr CardRef DeckTop = -2;
inline constexpr std::int32_t LowHp = 300;

struct AiContext {
  const DuelState& state;
  std::uint8_t self;
  const AiCardLists& lists;
  ruleset::Random& random;

  [[nodiscard]] const PlayerState& me() const { return state.player(self); }
  [[nodiscard]] const PlayerState& foe() const { return state.player(self ^ 1U); }
};

[[nodiscard]] const CreatureStats* creatureAt(const PlayerState& player, CardRef card);
[[nodiscard]] bool isEvolveCard(const PlayerState& player, CardRef card);
[[nodiscard]] std::int32_t levelOf(const CreatureStats& stats);
// The active creature's level, or -1 without one.
[[nodiscard]] std::int32_t activeLevel(const PlayerState& player);
// The level a creature of `level` evolves into: the first level counts as the armor one.
[[nodiscard]] std::int32_t nextLevel(std::int32_t level);
[[nodiscard]] std::int32_t points(const AiContext& ctx);
// Rounds this side still has to win.
[[nodiscard]] std::int32_t winsLeft(const AiContext& ctx);
[[nodiscard]] std::int32_t supportCount(const PlayerState& player, CardRef card);

template <typename Keep>
std::int32_t countCreatures(const PlayerState& player, const CardRow& row, Keep&& keep) {
  std::int32_t count = 0;
  for (const CardRef card : row.slots()) {
    const CreatureStats* stats = creatureAt(player, card);
    if (stats != nullptr && keep(*stats)) {
      ++count;
    }
  }
  return count;
}

[[nodiscard]] std::int32_t handCreatures(const PlayerState& player);
[[nodiscard]] std::int32_t handCreaturesOfLevel(const PlayerState& player, std::int32_t level);
[[nodiscard]] std::int32_t deckCreaturesOf(const PlayerState& player, std::int32_t specialty,
                                           std::int32_t level);
[[nodiscard]] bool evolveCardInHand(const PlayerState& player, EvolveEffect effect);
// Hand creatures of the active one's level with more HP than it has now.
[[nodiscard]] std::int32_t strongerInHand(const PlayerState& player);

[[nodiscard]] bool listed(std::span<const CardId> ids, const PlayerState& player, CardRef card);
[[nodiscard]] bool listedInHand(std::span<const CardId> ids, const PlayerState& player);
[[nodiscard]] bool isPileEffect(const AiCardLists& lists, const PlayerState& player, CardRef card);

} // namespace dwe::game::card_duel::ai
