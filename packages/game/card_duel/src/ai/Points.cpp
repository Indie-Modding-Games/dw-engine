#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <span>

#include "Decisions.hpp"

namespace dwe::game::card_duel::ai {

namespace {

constexpr std::int32_t PointsGoal = 50;
constexpr std::int32_t ArmorPointsGoal = 60;
constexpr std::int32_t NoBonus = 100;

using Ids = std::array<CardRef, HandSize>;

std::int32_t bonusOf(const PlayerState& self, CardRef card) {
  return self.card(card).creature.pointValue;
}

// Keeps the cards that pass; one left is the answer, and when none passes the list stays.
template <typename Keep>
std::optional<CardRef> keepCards(Ids& ids, Keep&& keep) {
  const auto passes = [&](CardRef card) { return card != NoCard && keep(card); };
  const auto count = std::ranges::count_if(ids, passes);
  if (count == 0) {
    return std::nullopt;
  }
  for (CardRef& card : ids) {
    if (card != NoCard && !keep(card)) {
      card = NoCard;
    }
  }
  if (count == 1) {
    return *std::ranges::find_if(ids, passes);
  }
  return std::nullopt;
}

struct Filters {
  const AiContext& ctx;
  std::int32_t need;

  std::optional<CardRef> lowestBonus(Ids& ids) const {
    const PlayerState& self = ctx.me();
    std::int32_t best = NoBonus;
    for (const CardRef card : ids) {
      if (card != NoCard && bonusOf(self, card) >= need) {
        best = std::min(best, bonusOf(self, card));
      }
    }
    return keepCards(ids, [&](CardRef card) { return bonusOf(self, card) == best; });
  }
  std::optional<CardRef> highestBonus(Ids& ids) const {
    const PlayerState& self = ctx.me();
    std::int32_t best = std::numeric_limits<std::int32_t>::min();
    for (const CardRef card : ids) {
      if (card != NoCard) {
        best = std::max(best, bonusOf(self, card));
      }
    }
    return keepCards(ids, [&](CardRef card) { return bonusOf(self, card) == best; });
  }
  std::optional<CardRef> loneSpecialty(Ids& ids) const {
    const PlayerState& self = ctx.me();
    return keepCards(ids, [&](CardRef card) {
      const std::uint8_t specialty = self.card(card).creature.specialty;
      return countCreatures(self, self.zones.hand,
                            [&](const CreatureStats& s) { return s.specialty == specialty; }) == 1;
    });
  }
  std::optional<CardRef> activeLevelOnly(Ids& ids) const {
    const PlayerState& self = ctx.me();
    return keepCards(
        ids, [&](CardRef card) { return levelOf(self.card(card).creature) == activeLevel(self); });
  }
  std::optional<CardRef> withSupport(Ids& ids) const {
    const PlayerState& self = ctx.me();
    return keepCards(ids, [&](CardRef card) { return supportCount(self, card) != 0; });
  }
};

using FilterStep = std::optional<CardRef> (Filters::*)(Ids&) const;

constexpr std::array<FilterStep, 5> FirstStyleSteps{
    &Filters::lowestBonus, &Filters::highestBonus, &Filters::loneSpecialty,
    &Filters::activeLevelOnly, &Filters::withSupport};
constexpr std::array<FilterStep, 5> SecondStyleSteps{&Filters::lowestBonus, &Filters::loneSpecialty,
                                                     &Filters::withSupport, &Filters::highestBonus,
                                                     &Filters::activeLevelOnly};

CardRef pickRandom(const Ids& ids, ruleset::Random& random) {
  const auto count =
      static_cast<std::int32_t>(std::ranges::count_if(ids, [](CardRef c) { return c != NoCard; }));
  std::int32_t pick = random.below(count);
  for (const CardRef card : ids) {
    if (card != NoCard && pick-- == 0) {
      return card;
    }
  }
  return NoCard;
}

CardRef runSteps(const Filters& filters, Ids& ids, std::span<const FilterStep> steps) {
  for (const FilterStep step : steps) {
    if (const std::optional<CardRef> card = (filters.*step)(ids)) {
      return *card;
    }
  }
  return pickRandom(ids, filters.ctx.random);
}

std::int32_t pointsNeeded(const AiContext& ctx, const EvolvePlan& plan) {
  std::int32_t need =
      (activeLevel(ctx.me()) == ArmorLevel ? ArmorPointsGoal : PointsGoal) - points(ctx);
  if (plan.selected >= 0) {
    const PlanSlot& slot = plan.slots[static_cast<std::size_t>(plan.selected)];
    if (slot.plan == SlotPlan::Ready && slot.need == 0) {
      return 0;
    }
    if (slot.plan == SlotPlan::Ready || slot.plan == SlotPlan::Short) {
      need = slot.need;
    }
  }
  return need;
}

} // namespace

CardRef choosePointsCard(const AiContext& ctx, const EvolvePlan& plan) {
  const PlayerState& self = ctx.me();
  if (self.active() == NoCard) {
    return NoCard;
  }
  const std::int32_t need = pointsNeeded(ctx, plan);
  if (need <= 0) {
    return NoCard;
  }
  const CardRef target =
      plan.selected >= 0 ? plan.slots[static_cast<std::size_t>(plan.selected)].card : NoCard;
  Ids ids{};
  for (std::size_t i = 0; i < HandSize; ++i) {
    const CardRef card = self.zones.hand.at(i);
    const CreatureStats* stats = creatureAt(self, card);
    ids[i] = stats != nullptr && stats->pointValue != 0 && card != target ? card : NoCard;
  }
  const auto count = std::ranges::count_if(ids, [](CardRef c) { return c != NoCard; });
  if (count <= 1) {
    return count == 0 ? NoCard : *std::ranges::find_if(ids, [](CardRef c) { return c != NoCard; });
  }
  const Filters filters{.ctx = ctx, .need = need};
  switch (self.style.place) {
  case 0:
    return runSteps(filters, ids, FirstStyleSteps);
  case 1:
    if (activeLevel(self) == 0 && handCreatures(self) < 2) {
      return NoCard;
    }
    return runSteps(filters, ids, SecondStyleSteps);
  case 2:
    return pickRandom(ids, ctx.random);
  default:
    return NoCard;
  }
}

} // namespace dwe::game::card_duel::ai
