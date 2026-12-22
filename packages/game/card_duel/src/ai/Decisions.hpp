#pragma once

#include <cstdint>
#include <optional>

#include "Forecast.hpp"
#include "Queries.hpp"

// The computer's seven decisions. A CardRef answer is NoCard for "none" and DeckTop for the
// support card off the deck.
namespace dwe::game::card_duel::ai {

inline constexpr std::int32_t ArmorLevel = 1;
inline constexpr std::int32_t SecondLevel = 2;
inline constexpr std::int32_t ThirdLevel = 3;

[[nodiscard]] bool decideRedraw(const AiContext& ctx);
[[nodiscard]] CardRef choosePlace(const AiContext& ctx);

// The best plan of a hand creature, empty without an active creature.
[[nodiscard]] std::optional<SlotPlan> planEvolves(const AiContext& ctx, EvolvePlan& plan);
// The evolve cards worth playing for the hand creatures.
void planEvolveCards(const AiContext& ctx, EvolvePlan& plan);
// planEvolves, planEvolveCards, then the creature to aim for.
[[nodiscard]] EvolvePlan makePlan(const AiContext& ctx);

[[nodiscard]] CardRef choosePointsCard(const AiContext& ctx, const EvolvePlan& plan);
[[nodiscard]] CardRef chooseEvolveCard(const EvolvePlan& plan);
[[nodiscard]] CardRef chooseEvolveTarget(const AiContext& ctx, const EvolvePlan& plan);

[[nodiscard]] std::uint8_t chooseAttack(const AiContext& ctx, const BattleForecast& forecast);
[[nodiscard]] CardRef chooseSupport(const AiContext& ctx, const BattleForecast& forecast);

} // namespace dwe::game::card_duel::ai
