#pragma once

#include <CardDuel.hpp>
#include <CardDuelCards.hpp>
#include <CardDuelState.hpp>
#include <RulesetRandom.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <utility>

// The computer duellist: the original's seven decisions, played by each deck's CpuStyle, with a
// skill layer on top (apps/docs/modules/game/card_duel.md, "The computer duellist").
namespace dwe::game::card_duel {

// How well a computer duellist plays, as data.
struct AiSkill {
  // 0-100: how often a decision is a random legal move instead of the computed one.
  std::uint8_t mistakePercent = 0;
};

// The three skill tiers: 0 plays random legal moves, 1 errs one time in four, 2 plays every
// decision by the deck's styles.
inline constexpr std::array<AiSkill, 3> AiSkillTiers{
    AiSkill{.mistakePercent = 100}, AiSkill{.mistakePercent = 25}, AiSkill{.mistakePercent = 0}};

// What the computer plans for its hand at the start of its turn's preparation.
enum class SlotPlan : std::int8_t { None = -1, Creature, Ready, Short };

struct PlanSlot {
  CardRef card = NoCard;
  SlotPlan plan = SlotPlan::None;
  // The evolve points still missing to evolve into this card.
  std::int32_t need = 100;
  // The evolve card to play for it (or, for a spare evolve card, a copy to throw away).
  CardRef option = NoCard;
};

struct EvolvePlan {
  std::array<PlanSlot, HandSize> slots{};
  std::int8_t selected = -1;
};

// One computer duellist for one duel; the same seed and duel give the same moves.
class DuelAi {
public:
  DuelAi(const AiCardLists& lists, std::uint64_t seed, AiSkill skill = {});

  // The move for the duel's pending decision; always one of its legal moves.
  [[nodiscard]] Move decide(const DuelState& state);
  [[nodiscard]] Move decide(const Duel& duel) { return decide(duel.state()); }

private:
  [[nodiscard]] Move computed(const DuelState& state, std::uint8_t player);
  const EvolvePlan& planFor(const DuelState& state, std::uint8_t player);

  const AiCardLists* lists_;
  ruleset::Random random_;
  AiSkill skill_;
  EvolvePlan plan_;
  std::optional<std::pair<std::uint32_t, std::uint8_t>> planKey_;
};

} // namespace dwe::game::card_duel
