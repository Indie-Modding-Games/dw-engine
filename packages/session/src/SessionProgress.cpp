#include <CoreLog.hpp>
#include <SessionParts.hpp>
#include <SessionProgress.hpp>

#include <algorithm>
#include <utility>

namespace dwe::session {

namespace {

// The roll of a chance in percent (tamer.c: addTamerLevel rolls randomLimit(100)).
constexpr std::int32_t PercentRoll = 100;

// clock.c: tickPlaytime: a minute is 1200 frames (one real minute at the original's 20 frames a
// second, measured: 140 frames in 420 vblanks); the hours stop at 999 and the minutes then stay at
// 59, so the count never shows past 999:59.
constexpr double MaxPlaySeconds = ((999.0 * 60.0) + 59.0) * 60.0 + 59.0;

} // namespace

SessionProgress::SessionProgress(SessionParts& parts) : parts_(&parts) {}

const TamerState& SessionProgress::tamer() const {
  return parts_->state->tamer;
}

void SessionProgress::addTamerLevel(std::int32_t chancePercent, std::int32_t amount) {
  SessionState& state = *parts_->state;
  if (state.random.below(PercentRoll) >= chancePercent) {
    return;
  }
  // tamer.c: addTamerLevel announces the change when the new level, before it is kept within the
  // limits, is still within them (TAMER_LEVEL_AWARD_PENDING; up for a positive amount).
  const TamerRules& rules = state.rules.tamer;
  const std::int32_t level = state.tamer.level + amount;
  if (level >= rules.levelMin && level <= rules.levelMax) {
    award_ = amount >= 1 ? TamerLevelChange::Up : TamerLevelChange::Down;
    core::logDebug("[port:medals] addTamerLevel (tamer.c:1309): level {} -> {}, announced",
                   state.tamer.level, level);
  }
  changeTamerLevel(amount);
}

void SessionProgress::setTamerLevel(std::int32_t level) {
  changeTamerLevel(level - parts_->state->tamer.level);
}

void SessionProgress::setTamerRecord(const TamerRecord& record) {
  parts_->state->tamer.record = record;
}

void SessionProgress::setTamerLook(TamerLook look) {
  parts_->state->tamer.look = std::move(look);
}

void SessionProgress::changeTamerLevel(std::int32_t change) {
  // tamer.c: addTamerLevel keeps the level within its limits.
  SessionState& state = *parts_->state;
  const TamerRules& rules = state.rules.tamer;
  state.tamer.level = std::clamp(state.tamer.level + change, rules.levelMin, rules.levelMax);
}

void SessionProgress::countPlayTime(double realSeconds) {
  if (!parts_->state->playing) {
    return;
  }
  run_.playSeconds = std::min(run_.playSeconds + realSeconds, MaxPlaySeconds);
}

void SessionProgress::restart(PlayerNames names, double playSeconds) {
  run_ = {.names = std::move(names), .playSeconds = playSeconds};
  award_.reset();
}

bool SessionProgress::gameCleared() const {
  return parts_->state->ending.cleared;
}

void SessionProgress::markGameCleared(std::optional<std::string> continueMap) {
  core::logDebug("[port:save] gameClearSave (main_menu.c:5322): MAIN_STATE 2, continues on {}",
                 continueMap.value_or("the current map"));
  parts_->state->ending.cleared = true;
  parts_->state->ending.map = std::move(continueMap);
}

void SessionProgress::resumeStory() {
  SessionState& state = *parts_->state;
  if (state.ending.cleared) {
    core::logDebug("[port:save] openSaveMachine (main_menu.c:5276): MAIN_STATE 1");
  }
  state.ending.cleared = false;
  state.ending.map.reset();
}

} // namespace dwe::session
