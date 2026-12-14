#include <PartnerMood.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "partner_constants.hpp"

namespace dwe::game::partner {

void PartnerMood::scold() {
  // partner_impl.c: handlePraiseScold. A scold right after a refusal or a poop on the ground counts
  // more.
  if (!takesPraise()) {
    return;
  }
  const MoodRules& rules = core_->care().mood;
  MoodState& mood = core_->state.mood;
  const std::int32_t discipline = mood.discipline;
  const std::int32_t happiness = mood.happiness;
  if (mood.scoldBoost == ScoldBoost::Ready) {
    core_->changeMood(rules.boostedScold);
    mood.scoldBoost = ScoldBoost::Used;
  } else {
    core_->changeMood(rules.scold);
  }
  core_->state.hunger.refusedFavorite = false;
  core_->state.conditions.clear(Condition::Sulking);
  if (core_->species->level == Level::Rookie && discipline == 0 &&
      happiness == core_->care().limits.happinessMin) {
    core_->emit(EventKind::ScoldedAtRockBottom);
  }
}

void PartnerMood::praise() {
  if (!takesPraise()) {
    return;
  }
  const MoodRules& rules = core_->care().mood;
  MoodState& mood = core_->state.mood;
  const std::int32_t discipline = mood.discipline;
  mood.discipline += rules.praise.discipline;
  mood.happiness += (discipline / rules.praiseDisciplineDivisor) + rules.praise.happiness;
}

void PartnerMood::enterMap() {
  core_->state.mood.areaFrames = 0;
}

void PartnerMood::rollTamerLevel(std::int32_t percent, std::int32_t amount) {
  if (core_->random.below(constants::Percent) < percent) {
    core_->emit(EventKind::TamerLevelChanged, amount);
  }
}

void PartnerMood::feel(const MoodChange& change) {
  if (core_->careFree()) {
    return;
  }
  core_->changeMood(change);
  core_->clampBoundaries();
}

void PartnerMood::countCareMistake(CareMistakeCause cause) {
  if (!core_->strategies().careMistakes->counts(cause, core_->state, *core_->species)) {
    return;
  }
  ++core_->state.evolution.careMistakes;
  core_->emit(EventKind::CareMistake, static_cast<std::int32_t>(cause));
}

void PartnerMood::tickTiredness(const FrameTime& time, const CareContext& context) {
  // partner_impl.c: tickTirednessMechanics.
  const CareRules& care = core_->care();
  const TirednessRules& rules = care.tiredness;
  MoodState& state = core_->state.mood;
  if (state.areaFrames > 0 && state.areaFrames % care.mood.areaEffectFrames == 0) {
    if (context.area == AreaResponse::Liked) {
      core_->changeMood(care.mood.likedArea);
    } else if (context.area == AreaResponse::Disliked) {
      core_->changeMood(care.mood.dislikedArea);
    }
  }
  if (state.subTiredness >= rules.subTirednessThreshold) {
    state.tiredness = std::min(state.tiredness + 1, care.limits.tirednessMax);
    state.subTiredness = 0;
  }
  if (state.tiredness >= care.hunger.tiredHungerTiredness) {
    ++core_->state.hunger.tiredHungerFrames;
  } else {
    core_->state.hunger.tiredHungerFrames = 0;
  }
  if (state.tiredness < rules.tiredThreshold) {
    core_->state.conditions.clear(Condition::Tired);
    return;
  }
  core_->setCondition(Condition::Tired, EventKind::BecameTired);
  if (every(time, rules.tiredHappinessFrames)) {
    state.happiness += core_->happinessChange(rules.tiredHappiness);
  }
}

void PartnerMood::tickSulking(const FrameTime& time) {
  // partner_impl.c: tickUnhappinessMechanics.
  const MoodRules& rules = core_->care().mood;
  MoodState& mood = core_->state.mood;
  Conditions& conditions = core_->state.conditions;
  if (conditions.none() && mood.happiness < 0 && every(time, rules.sulkCheckFrames) &&
      core_->random.below(constants::Percent) < std::abs(mood.happiness) - mood.discipline) {
    core_->setCondition(Condition::Sulking, EventKind::StartedSulking);
  }
  if (!conditions.has(Condition::Sulking)) {
    return;
  }
  if (every(time, rules.sulkRecoveryFrames)) {
    ++mood.happiness;
  }
  if (every(time, rules.sulkStatLossFrames)) {
    loseStatsToSulking();
  }
  if (mood.happiness >= 0) {
    conditions.clear(Condition::Sulking);
  }
}

void PartnerMood::loseStatsToSulking() {
  const CareRules& care = core_->care();
  PartnerStats& stats = core_->state.stats;
  for (const Stat stat : AllStats) {
    stats.base[stat] -= stats.base[stat] * care.mood.sulkStatLossPercent / constants::Percent;
    stats.base[stat] = std::max(stats.base[stat], care.limits.statMin);
  }
  stats.currentHp = std::min(stats.currentHp, stats.base[Stat::Hp]);
  stats.currentMp = std::min(stats.currentMp, stats.base[Stat::Mp]);
}

void PartnerMood::tickTimers() {
  MoodState& mood = core_->state.mood;
  ++mood.areaFrames;
  if (mood.areaFrames > core_->care().mood.areaTimerLimitFrames) {
    mood.areaFrames = 0;
  }
  TrainingBoost& boost = core_->state.training.boost;
  --boost.frames;
  if (boost.frames <= 0) {
    boost.stats = {};
    boost.frames = 0;
  }
}

} // namespace dwe::game::partner
