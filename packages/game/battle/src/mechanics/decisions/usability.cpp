#include "mechanics/decisions/usability.hpp"

#include <Traits.hpp>

#include <algorithm>

namespace dwe::game::battle {

namespace {

constexpr std::int32_t Hundred = 100;

std::int32_t discountPercent(const ConditionRules& condition, std::int32_t brain) {
  const auto tier =
      std::ranges::find_if(condition.mpDiscounts,
                           [brain](const MpDiscount& discount) { return brain >= discount.brain; });
  return tier == condition.mpDiscounts.end() ? 0 : tier->percent;
}

} // namespace

FighterId healTarget(const BattleState& state, FighterId caster, bool ally) {
  if (!ally || !state.isPlayerSide(caster)) {
    return caster;
  }
  FighterId chosen = caster;
  for (FighterId id = 0; id < state.fighters.size(); ++id) {
    const Fighter& fighter = state.fighters[id];
    if (state.isPlayerSide(id) && !fighter.gone() && !fighter.defeated() &&
        hpPercent(fighter) < hpPercent(state.fighters[chosen])) {
      chosen = id;
    }
  }
  return chosen;
}

std::int32_t hpPercent(const Fighter& fighter) {
  return static_cast<std::int32_t>(static_cast<std::int64_t>(fighter.hp) * Hundred /
                                   std::max(fighter.stats.maxHp, 1));
}

bool aiWantsMove(const BattleState& state, FighterId fighter, const BattleMove& move) {
  if (!move.added.heal) {
    return true;
  }
  return hpPercent(state.fighters.at(healTarget(state, fighter, move.added.heal->ally))) <
         move.added.heal->aiBelowPercent;
}

std::array<bool, EquippedSlots> aiUsableSlots(const BattleView& view, FighterId fighter,
                                              const std::array<bool, EquippedSlots>& usable) {
  std::array<bool, EquippedSlots> wanted = usable;
  const Fighter& self = view.state->fighters.at(fighter);
  for (std::size_t slot = 0; slot < EquippedSlots; ++slot) {
    const std::optional<MoveRef> ref = self.moves.at(slot);
    if (wanted.at(slot) && ref && !aiWantsMove(*view.state, fighter, view.moves->at(*ref))) {
      wanted.at(slot) = false;
    }
  }
  return wanted;
}

std::int32_t partnerMpCost(const BattleRules& rules, std::int32_t cost, std::int32_t brain,
                           bool sickOrInjured) {
  const std::int32_t discount = discountPercent(rules.condition, brain);
  const std::int32_t extra = sickOrInjured ? rules.condition.mpCostExtraPercent : 0;
  const std::int32_t surcharged = cost + (cost * extra / Hundred);
  return surcharged * (Hundred - discount) / Hundred;
}

std::int32_t traitMpCost(const Fighter& fighter, const BattleMove& move, std::int32_t cost) {
  const std::int32_t percent = fighter.combatant.traits.mpCostPercent;
  if (percent == 0 || cost <= 0 || move.finisher || move.counter) {
    return cost;
  }
  return std::max(ruleset::withPercent(cost, percent), 1);
}

bool moveUsable(const BattleView& view, FighterId fighter, std::size_t slot) {
  const Fighter& self = view.state->fighters.at(fighter);
  const std::optional<MoveRef> ref = self.moves.at(slot);
  if (!ref) {
    return false;
  }
  const BattleMove& move = view.moves->at(*ref);
  if (move.counter || move.finisher) {
    return false;
  }
  if (move.range == MoveRange::Self && self.buffsLeft == 0) {
    return false;
  }
  if (move.added.heal && !move.buff &&
      hpPercent(view.state->fighters.at(healTarget(*view.state, fighter, move.added.heal->ally))) >=
          Hundred) {
    return false;
  }
  if (!self.target && move.needsTarget) {
    return false;
  }
  std::int32_t cost = move.mpCost;
  // A versus rival pays as the partner does (vs_main.c: VS_isMoveUsable, the brain's discount).
  if (view.state->commanded(fighter)) {
    const AllyState* ally = view.state->allyOf(fighter);
    const bool unwell = ally != nullptr
                            ? ally->condition.sick || ally->condition.injured
                            : fighter == PartnerId && (view.partnerSick || view.partnerInjured);
    cost = traitMpCost(self, move, partnerMpCost(*view.rules, cost, self.stats.brain, unwell));
  }
  return self.mp >= cost;
}

std::array<bool, EquippedSlots> usableSlots(const BattleView& view, FighterId fighter) {
  std::array<bool, EquippedSlots> usable{};
  for (std::size_t slot = 0; slot < EquippedSlots; ++slot) {
    usable.at(slot) = moveUsable(view, fighter, slot);
  }
  return usable;
}

bool anyUsable(const std::array<bool, EquippedSlots>& usable) {
  return std::ranges::any_of(usable, [](bool slot) { return slot; });
}

std::optional<std::size_t> randomUsableSlot(ruleset::Random& random,
                                            const std::array<bool, EquippedSlots>& usable) {
  std::array<std::size_t, EquippedSlots> picked{};
  std::size_t count = 0;
  for (std::size_t slot = 0; slot < EquippedSlots; ++slot) {
    if (usable.at(slot)) {
      picked.at(count++) = slot;
    }
  }
  if (count == 0) {
    return std::nullopt;
  }
  return picked.at(static_cast<std::size_t>(random.below(static_cast<std::int32_t>(count))));
}

} // namespace dwe::game::battle
