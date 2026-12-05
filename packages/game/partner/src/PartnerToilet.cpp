#include <PartnerHealth.hpp>
#include <PartnerMood.hpp>
#include <PartnerToilet.hpp>

#include <algorithm>
#include <cstdint>

#include "partner_constants.hpp"

namespace dwe::game::partner {

void PartnerToilet::useToilet() {
  // partner_impl.c: handleToilet.
  PartnerState& state = core_->state;
  if (!state.conditions.has(Condition::NeedsToilet)) {
    return;
  }
  core_->changeMood(core_->care().toilet.toilet);
  state.toilet.poopLevel = poopLevelAfterGoing();
  state.conditions.clear(Condition::NeedsToilet);
  // A pile that waited for its scene is no longer left.
  state.toilet.wildPoopDue = false;
  loseWeightAfterPoop();
  core_->emit(EventKind::UsedToilet);
}

bool PartnerToilet::goesToToilet() const {
  return core_->state.conditions.has(Condition::NeedsToilet) && !core_->state.toilet.wildPoopDue;
}

void PartnerToilet::usePortableToilet() {
  // item.c: handlePortaPotty: the interval is not doubled.
  PartnerState& state = core_->state;
  if (!state.conditions.has(Condition::NeedsToilet)) {
    return;
  }
  state.toilet.poopLevel = core_->species->poopInterval;
  state.conditions.clear(Condition::NeedsToilet);
  loseWeightAfterPoop();
  // A pile that waited for its scene is no longer left.
  state.toilet.wildPoopDue = false;
  core_->emit(EventKind::UsedToilet);
}

bool PartnerToilet::eatsPoop() const {
  const auto& eaters = core_->care().toilet.poopEaters;
  return std::ranges::find(eaters, core_->state.species) != eaters.end();
}

void PartnerToilet::eatPoop(std::int32_t pileSize) {
  // partner_impl.c: handleEatingPoop. The bigger the pile, the more it heals.
  const ToiletRules& rules = core_->care().toilet;
  const auto tier = std::ranges::find_if(
      rules.eating, [&](const PoopMeal& meal) { return pileSize < meal.belowSize; });
  const PoopMeal& meal = tier == rules.eating.end() ? rules.eatingLargest : *tier;
  PartnerState& state = core_->state;
  PartnerStats& stats = state.stats;
  stats.currentHp += stats.base[Stat::Hp] / meal.hpDivisor;
  stats.currentMp += stats.base[Stat::Mp] / meal.mpDivisor;
  state.weight += meal.weight;
  stats.currentHp = std::min(stats.currentHp, stats.base[Stat::Hp]);
  stats.currentMp = std::min(stats.currentMp, stats.base[Stat::Mp]);
  state.weight = std::min(state.weight, core_->care().limits.weightMax);
  if (core_->random.below(constants::Percent) >= meal.curePercent) {
    return;
  }
  PartnerHealth health{*core_};
  if (state.conditions.has(Condition::Injured)) {
    health.cureInjury();
  }
  if (state.conditions.has(Condition::Sick)) {
    health.cureSickness();
  }
}

void PartnerToilet::leaveWildPile() {
  PartnerState& state = core_->state;
  if (!state.toilet.wildPoopDue) {
    return;
  }
  state.toilet.wildPoopDue = false;
  leavePoopPile();
  state.conditions.clear(Condition::NeedsToilet);
  PartnerMood{*core_}.countCareMistake(CareMistakeCause::PoopOnGround);
  core_->changeMood(core_->care().toilet.wild);
  state.toilet.poopLevel = poopLevelAfterGoing();
  loseWeightAfterPoop();
}

void PartnerToilet::finishWildPoop() {
  // partner.c: tickWildPoop sub state 3: addTamerLevel(1, -1).
  PartnerMood{*core_}.rollTamerLevel(core_->care().toilet.wildTamerLevelPercent, -1);
}

void PartnerToilet::leavePileOnWaking() {
  PartnerState& state = core_->state;
  if (!state.conditions.has(Condition::NeedsToilet)) {
    return;
  }
  leavePoopPile();
  state.conditions.clear(Condition::NeedsToilet);
  state.toilet.poopLevel = core_->species->poopInterval;
  state.toilet.urgeFrames = constants::NoUrge;
  state.toilet.wildPoopDue = false;
}

void PartnerToilet::tick(const FrameTime& time, const CareContext& context) {
  // partner_impl.c: tickPoopingMechanic.
  if (!context.tamerIdle) {
    return;
  }
  const ToiletRules& rules = core_->care().toilet;
  ToiletState& toilet = core_->state.toilet;
  const bool needed = core_->state.conditions.has(Condition::NeedsToilet);
  if (!needed && everyMinutes(time, rules.poopStepMinutes, core_->clockRules)) {
    --toilet.poopLevel;
  }
  if (!needed && toilet.poopLevel <= 0) {
    core_->setCondition(Condition::NeedsToilet, EventKind::NeedsToilet);
    toilet.urgeFrames = (core_->state.mood.discipline + rules.urgeDisciplineOffset) *
                        rules.urgeFramesPerHundred / constants::Percent;
  }
  if (!needed) {
    return;
  }
  if (toilet.wildPoopDue) {
    // Partner state 7 waits for the field's scene; a pile left without a field comes at once.
    if (!context.fieldScenes) {
      poopOnGround();
    }
    return;
  }
  --toilet.urgeFrames;
  if (toilet.urgeFrames > 0) {
    return;
  }
  // partnerSetState(7): the need stays until the scene leaves the pile.
  toilet.urgeFrames = constants::NoUrge;
  core_->state.mood.scoldBoost = ScoldBoost::Ready;
  toilet.wildPoopDue = true;
  if (!context.fieldScenes) {
    poopOnGround();
  }
}

void PartnerToilet::tickVirusBar() {
  PartnerState& state = core_->state;
  const ToiletRules& rules = core_->care().toilet;
  if (state.toilet.virusBar < rules.virusBarLimit || state.species == rules.virusForm) {
    return;
  }
  state.virusBackup = {.species = state.species, .stats = state.stats.base};
  state.toilet.virusBar = 0;
  core_->emit(EventKind::VirusBarFull);
}

void PartnerToilet::poopOnGround() {
  // The partner held on as long as it could and no field plays the scene: all of it at once.
  leaveWildPile();
  finishWildPoop();
}

void PartnerToilet::leavePoopPile() {
  // partner_impl.c: createPoopPile; the field places the pile.
  if (core_->state.species != core_->care().toilet.virusForm) {
    ++core_->state.toilet.virusBar;
  }
  core_->emit(EventKind::PoopedOnGround, core_->species->poopSize);
}

std::int32_t PartnerToilet::poopLevelAfterGoing() const {
  // The original waits twice the interval after the toilet or a poop on the ground
  // (toilet_doubles_poop_interval).
  const std::int32_t interval = core_->species->poopInterval;
  return core_->care().quirks.toiletDoublesPoopInterval ? interval + interval : interval;
}

void PartnerToilet::loseWeightAfterPoop() {
  // partner_impl.c: handlePoopWeightLoss.
  const ToiletRules& rules = core_->care().toilet;
  std::int32_t& weight = core_->state.weight;
  weight -= (core_->random.below(rules.weightLossRoll) + core_->species->poopSize) /
            rules.weightLossDivisor;
  weight = std::max(weight, core_->care().limits.weightMin);
}

} // namespace dwe::game::partner
