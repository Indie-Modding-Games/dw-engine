#include <PartnerGrowth.hpp>
#include <PartnerLineage.hpp>
#include <PartnerMessages.hpp>
#include <PartnerSchedule.hpp>

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "partner_constants.hpp"

namespace dwe::game::partner {

using messages::formatMessage;

core::Result<const SpeciesCare*> PartnerLineage::findSpecies(std::string_view species) const {
  const SpeciesCare* found = core_->table->find(species);
  if (found == nullptr) {
    return core::fail(formatMessage(messages::UnknownSpecies, species));
  }
  const std::size_t patterns = core_->care().sleep.patterns.size();
  if (found->sleepPattern < 0 || std::cmp_greater_equal(found->sleepPattern, patterns)) {
    return core::fail(
        formatMessage(messages::BadSleepPattern, species, found->sleepPattern, patterns));
  }
  return found;
}

core::Result<void> PartnerLineage::start(std::string_view species, const PartnerStats& stats,
                                         const ruleset::GameClock& clock) {
  auto found = findSpecies(species);
  if (!found) {
    return std::unexpected{found.error()};
  }
  core_->useClock(clock);
  core_->species = *found;
  PartnerState& state = core_->state;
  state = {};
  core_->standIn.reset();
  state.species = core_->species->id;
  state.stats = stats;
  core_->events.clear();
  const ruleset::GameTime now = clock.time();
  // partner.c: initializePartner.
  PartnerSchedule{*core_}.startCare(now.hour, now.minute);
  state.toilet.virusBar = 0;
  state.hunger.energy = core_->species->energyThreshold;
  state.training.boost = {};
  state.evolution = {};
  return {};
}

std::optional<PartnerStandIn> PartnerLineage::standInFor(PartnerState& state,
                                                         std::string_view lastResort) const {
  PartnerStandIn standIn{.species = state.species, .line = state.line};
  for (auto form = state.line.rbegin(); form != state.line.rend(); ++form) {
    if (core_->table->find(*form) != nullptr) {
      state.species = *form;
      state.line.erase(std::next(form).base(), state.line.end());
      return standIn;
    }
  }
  if (!lastResort.empty() && core_->table->find(lastResort) != nullptr) {
    state.species = std::string{lastResort};
    state.line = {state.species};
    return standIn;
  }
  return std::nullopt;
}

core::Result<void> PartnerLineage::restore(PartnerState state, std::string_view lastResort) {
  std::optional<PartnerStandIn> standIn;
  if (core_->table->find(state.species) == nullptr) {
    standIn = standInFor(state, lastResort);
  }
  auto found = findSpecies(state.species);
  if (!found) {
    return std::unexpected{found.error()};
  }
  core_->species = *found;
  core_->state = std::move(state);
  core_->standIn = std::move(standIn);
  core_->events.clear();
  return {};
}

PartnerState PartnerLineage::savedState() const {
  PartnerState saved = core_->state;
  if (core_->standIn) {
    saved.species = core_->standIn->species;
    saved.line = core_->standIn->line;
  }
  return saved;
}

core::Result<void> PartnerLineage::changeSpecies(std::string_view species,
                                                 const ruleset::GameClock& clock) {
  auto found = findSpecies(species);
  if (!found) {
    return std::unexpected{found.error()};
  }
  core_->useClock(clock);
  PartnerState& state = core_->state;
  if (!state.species.empty() && state.species != (*found)->id) {
    state.line.push_back(state.species);
  }
  core_->standIn.reset();
  core_->species = *found;
  state.species = core_->species->id;
  // evl.c: initializeEvolvedPartner.
  const ruleset::GameTime now = clock.time();
  state.conditions.clearAll();
  PartnerSchedule schedule{*core_};
  schedule.setSleepTimes(now.hour);
  schedule.resetCare(now.hour, now.minute);
  state.life.protectedHour.reset();
  core_->emit(EventKind::Evolved, 0);
  return {};
}

std::size_t PartnerLineage::babyIndex(std::optional<std::size_t> egg) {
  // dooa.c: DOOA_getSequenceState: the egg box's egg, but a partner with no lives left gets a
  // random one (unless the rules let the egg box choose then too).
  if (egg.has_value() &&
      (core_->state.life.lives > 0 || !core_->life().rebirth.randomEggWithoutLives)) {
    return *egg;
  }
  return core_->strategies().rebirthChoice->pick(core_->life().rebirth.babies, core_->state,
                                                 core_->random);
}

StatBlock PartnerLineage::inheritedStats(std::int32_t tamerLevel) const {
  StatBlock inherited;
  if (core_->state.life.phase != LifePhase::DiedNaturally) {
    return inherited;
  }
  for (const Stat stat : AllStats) {
    inherited[stat] = core_->state.stats.base[stat] * tamerLevel *
                      core_->life().rebirth.inheritPercentPerTamerLevel / constants::Percent;
  }
  return inherited;
}

core::Result<void> PartnerLineage::rebirth(const ruleset::GameClock& clock, std::int32_t tamerLevel,
                                           std::optional<std::size_t> egg) {
  if (core_->alive()) {
    return core::fail(std::string{messages::StillAlive});
  }
  const std::vector<RebirthBaby>& babies = core_->life().rebirth.babies;
  if (babies.empty()) {
    return core::fail(std::string{messages::NoBabies});
  }
  const std::size_t index = babyIndex(egg);
  if (index >= babies.size()) {
    return core::fail(formatMessage(messages::BadBabyPick, index, babies.size()));
  }
  const RebirthBaby& baby = babies[index];
  auto found = findSpecies(baby.digimon);
  if (!found) {
    return std::unexpected{found.error()};
  }
  core_->useClock(clock);
  // partner_impl.c: initializeReincarnatedPartner.
  const StatBlock inherited = inheritedStats(tamerLevel);
  PartnerState& state = core_->state;
  core_->species = *found;
  state.species = core_->species->id;
  state.line.clear();
  core_->standIn.reset();
  state.stats = {.base = baby.stats};
  PartnerGrowth{*core_}.addStatGains(inherited);
  state.stats.currentHp = state.stats.base[Stat::Hp];
  state.stats.currentMp = state.stats.base[Stat::Mp];
  const ruleset::GameTime now = clock.time();
  PartnerSchedule{*core_}.startCare(now.hour, now.minute);
  state.evolution.careMistakes = 0;
  state.evolution.battles = 0;
  core_->emit(EventKind::Reborn, static_cast<std::int32_t>(index));
  return {};
}

} // namespace dwe::game::partner
