#include <algorithm>

#include "../rules/Evolve.hpp"
#include "Decisions.hpp"

namespace dwe::game::card_duel::ai {

namespace {

constexpr std::int32_t NoNeed = 100;

// Whether another hand creature's points cover what slot `i` still needs.
SlotPlan planWithPoints(const PlayerState& self, std::size_t i, std::int32_t need) {
  SlotPlan plan = SlotPlan::Creature;
  for (std::size_t j = 0; j < HandSize; ++j) {
    const CreatureStats* other = j == i ? nullptr : creatureAt(self, self.zones.hand.at(j));
    if (other == nullptr) {
      continue;
    }
    if (other->pointValue >= need) {
      return SlotPlan::Ready;
    }
    plan = SlotPlan::Short;
  }
  return plan;
}

PlanSlot planSlot(const AiContext& ctx, std::size_t i) {
  const PlayerState& self = ctx.me();
  PlanSlot slot{
      .card = self.zones.hand.at(i), .plan = SlotPlan::None, .need = NoNeed, .option = NoCard};
  const CreatureStats* target = creatureAt(self, slot.card);
  if (target == nullptr) {
    return slot;
  }
  slot.plan = SlotPlan::Creature;
  const std::int32_t need = target->evolveCost - points(ctx);
  slot.need = std::max(need, 0);
  const std::int32_t level = activeLevel(self);
  if (target->specialty != self.fighter.specialty || level == ArmorLevel ||
      levelOf(*target) != nextLevel(level)) {
    return slot;
  }
  slot.plan = need <= 0 ? SlotPlan::Ready : planWithPoints(self, i, need);
  return slot;
}

struct Pair {
  std::size_t card;
  std::size_t target;
};

void markReady(EvolvePlan& plan, Pair at, bool free) {
  PlanSlot& slot = plan.slots[at.target];
  slot.plan = SlotPlan::Ready;
  slot.option = plan.slots[at.card].card;
  if (free) {
    slot.need = 0;
  }
  plan.selected = static_cast<std::int8_t>(at.target);
}

// Marks the target ready when some hand creature's points cover `need` (the target itself counts
// only when nothing is missing).
bool coverNeed(const PlayerState& self, EvolvePlan& plan, Pair at, std::int32_t need) {
  bool any = false;
  for (std::size_t k = 0; k < HandSize; ++k) {
    const CreatureStats* giver = creatureAt(self, self.zones.hand.at(k));
    if ((need > 0 && k == at.target) || giver == nullptr || giver->pointValue < need) {
      continue;
    }
    markReady(plan, at, false);
    any = true;
  }
  return any;
}

void planPlusPoints(const PlayerState& self, EvolvePlan& plan, Pair at, std::int32_t level) {
  if (level == ArmorLevel ||
      nextLevel(level) != levelOf(*creatureAt(self, plan.slots[at.target].card))) {
    return;
  }
  PlanSlot& slot = plan.slots[at.target];
  const std::int32_t reduced = slot.need - PlusPointsBonus;
  const bool covered = coverNeed(self, plan, at, reduced);
  slot.need = std::min({slot.need, NoNeed, covered ? std::max(reduced, 0) : NoNeed});
}

enum class Match : std::uint8_t { None, Free, CoverNeed, PlusPoints };

Match matchEvolveCard(const PlayerState& self, const EvolvePlan& plan, Pair at) {
  const CreatureStats& target = *creatureAt(self, plan.slots[at.target].card);
  const Fighter& fighter = self.fighter;
  const std::int32_t level = activeLevel(self);
  const std::int32_t targetLevel = levelOf(target);
  const bool sameSpecialty = target.specialty == fighter.specialty;
  const auto when = [](bool fits, Match match) { return fits ? match : Match::None; };
  switch (self.card(plan.slots[at.card].card).evolve) {
  case EvolveEffect::PlusPoints:
    return Match::PlusPoints;
  case EvolveEffect::SkipLevel:
    return when(level == 0 && targetLevel == ThirdLevel && sameSpecialty, Match::CoverNeed);
  case EvolveEffect::Free:
    return when(level != ArmorLevel && fighter.statPenalty == 0 &&
                    nextLevel(level) == targetLevel && sameSpecialty,
                Match::Free);
  case EvolveEffect::SameLevel:
    return when(level == targetLevel && fighter.hasBattled &&
                    (fighter.hp < target.hp || fighter.statPenalty != 0) && plan.selected < 0,
                Match::CoverNeed);
  case EvolveEffect::Devolve:
    return when(self.zones.stack.emptyCount() < 2 && fighter.hp < LowHp, Match::Free);
  case EvolveEffect::Always:
    return when(level < targetLevel, Match::Free);
  case EvolveEffect::ArmorUp:
    return when(
        level == ArmorLevel && sameSpecialty &&
            ((targetLevel == SecondLevel && fighter.hp < LowHp) || targetLevel == ThirdLevel),
        Match::CoverNeed);
  case EvolveEffect::ArmorDown:
    return when(level == ArmorLevel && fighter.hp < LowHp, Match::Free);
  }
  return Match::None;
}

void planEvolveCard(const PlayerState& self, EvolvePlan& plan, Pair at) {
  switch (matchEvolveCard(self, plan, at)) {
  case Match::Free:
    markReady(plan, at, true);
    break;
  case Match::CoverNeed:
    coverNeed(self, plan, at, plan.slots[at.target].need);
    break;
  case Match::PlusPoints:
    planPlusPoints(self, plan, at, activeLevel(self));
    break;
  case Match::None:
    break;
  }
}

template <typename Visit>
void forEvolveCards(const PlayerState& self, const EvolvePlan& plan, Visit&& visit) {
  for (std::size_t i = 0; i < HandSize; ++i) {
    if (!isEvolveCard(self, plan.slots[i].card)) {
      continue;
    }
    for (std::size_t j = 0; j < HandSize; ++j) {
      visit(i, j);
    }
  }
}

// With nothing selected, a spare copy of an evolve card is marked to be thrown away.
void markSpareEvolveCards(const PlayerState& self, EvolvePlan& plan) {
  forEvolveCards(self, plan, [&](std::size_t i, std::size_t j) {
    const CardRef other = plan.slots[j].card;
    if (i != j && isEvolveCard(self, other) &&
        self.card(other).evolve == self.card(plan.slots[i].card).evolve) {
      plan.slots[j].option = plan.slots[i].card;
    }
  });
}

void selectPlan(EvolvePlan& plan, SlotPlan best) {
  if (plan.selected >= 0 || best == SlotPlan::Creature) {
    return;
  }
  for (std::size_t i = 0; i < HandSize; ++i) {
    if (plan.slots[i].plan == best) {
      plan.selected = static_cast<std::int8_t>(i);
    }
  }
}

} // namespace

std::optional<SlotPlan> planEvolves(const AiContext& ctx, EvolvePlan& plan) {
  if (ctx.me().active() == NoCard) {
    return std::nullopt;
  }
  plan.selected = -1;
  SlotPlan best = SlotPlan::Creature;
  for (std::size_t i = 0; i < HandSize; ++i) {
    plan.slots[i] = planSlot(ctx, i);
    if (plan.slots[i].plan == SlotPlan::Short && best != SlotPlan::Ready) {
      best = SlotPlan::Short;
    }
    if (plan.slots[i].plan == SlotPlan::Ready) {
      best = SlotPlan::Ready;
    }
  }
  return best;
}

void planEvolveCards(const AiContext& ctx, EvolvePlan& plan) {
  const PlayerState& self = ctx.me();
  const bool readyForSecond = std::ranges::any_of(plan.slots, [&](const PlanSlot& slot) {
    const CreatureStats* stats = creatureAt(self, slot.card);
    return stats != nullptr && slot.plan == SlotPlan::Ready && levelOf(*stats) == SecondLevel;
  });
  if (readyForSecond) {
    return;
  }
  forEvolveCards(self, plan, [&](std::size_t i, std::size_t j) {
    if (creatureAt(self, plan.slots[j].card) != nullptr) {
      planEvolveCard(self, plan, {.card = i, .target = j});
    }
  });
  if (plan.selected < 0) {
    markSpareEvolveCards(self, plan);
  }
}

EvolvePlan makePlan(const AiContext& ctx) {
  EvolvePlan plan;
  const std::optional<SlotPlan> best = planEvolves(ctx, plan);
  if (!best) {
    return plan;
  }
  planEvolveCards(ctx, plan);
  selectPlan(plan, *best);
  return plan;
}

CardRef chooseEvolveCard(const EvolvePlan& plan) {
  const auto found =
      std::ranges::find_if(plan.slots, [](const PlanSlot& slot) { return slot.option != NoCard; });
  return found == plan.slots.end() ? NoCard : found->option;
}

CardRef chooseEvolveTarget(const AiContext& ctx, const EvolvePlan& plan) {
  const PlayerState& self = ctx.me();
  if (self.active() == NoCard || plan.selected < 0) {
    return NoCard;
  }
  const CardRef card = plan.slots[static_cast<std::size_t>(plan.selected)].card;
  const CreatureStats* target = creatureAt(self, card);
  if (target == nullptr) {
    return NoCard;
  }
  const std::int32_t level = activeLevel(self);
  const std::int32_t have = points(ctx);
  const CardDef* evolveCard = playedEvolveCard(ctx.state, ctx.self);
  if (evolveCard == nullptr) {
    return have >= target->evolveCost ? card : NoCard;
  }
  const bool sameSpecialty = target->specialty == self.fighter.specialty;
  bool fits = true;
  switch (evolveCard->evolve) {
  case EvolveEffect::PlusPoints:
    fits = level != ArmorLevel && nextLevel(level) == levelOf(*target) &&
           have + PlusPointsBonus >= target->evolveCost;
    break;
  case EvolveEffect::SkipLevel:
    fits =
        level == 0 && levelOf(*target) == ThirdLevel && sameSpecialty && have >= target->evolveCost;
    break;
  case EvolveEffect::Free:
    fits = level != ArmorLevel && self.fighter.statPenalty == 0 &&
           nextLevel(level) == levelOf(*target) && sameSpecialty;
    break;
  case EvolveEffect::SameLevel:
    fits = have >= target->evolveCost && levelOf(*target) == level;
    break;
  default:
    break;
  }
  return fits ? card : NoCard;
}

} // namespace dwe::game::card_duel::ai
