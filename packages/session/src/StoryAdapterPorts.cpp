#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <RulesetRandom.hpp>
#include <SessionAudio.hpp>
#include <SessionMessages.hpp>
#include <StoryAdapterPorts.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::session {
namespace {

// A trigger or variable number the state can hold; any other becomes -1, which it refuses.
std::int32_t stateIndex(std::int64_t index) {
  return std::in_range<std::int32_t>(index) ? static_cast<std::int32_t>(index) : -1;
}

} // namespace

core::Result<bool> StoryStateLink::trigger(std::int64_t trigger) const {
  return state_->trigger(stateIndex(trigger));
}

core::Result<void> StoryStateLink::setTrigger(std::int64_t trigger, bool set) {
  core::logDebug("[port:story] {} (script_interp.c:{}): trigger {}",
                 set ? "setTrigger" : "unsetTrigger", set ? 2430 : 2441, trigger);
  return state_->setTrigger(stateIndex(trigger), set);
}

core::Result<std::int64_t> StoryStateLink::variable(std::int64_t variable) const {
  const auto value = state_->variable(stateIndex(variable));
  if (!value) {
    return std::unexpected{value.error()};
  }
  return std::int64_t{*value};
}

core::Result<void> StoryStateLink::setVariable(std::int64_t variable, std::int64_t value) {
  // StoryOrders keeps a value within its variable's range: a byte for the base set, at most a
  // 32-bit integer for the extra variables.
  DWE_ASSERT(std::in_range<std::int32_t>(value));
  core::logDebug("[port:story] writePStat (script_interp.c:2775): variable {} = {}", variable,
                 value);
  return state_->setVariable(stateIndex(variable), static_cast<std::int32_t>(value));
}

std::int64_t StoryRandomRelay::next() {
  DWE_ASSERT(source_ != nullptr);
  // The high bits of the session's generator are its best ones.
  constexpr std::uint32_t DroppedBits = 17;
  const auto drawn = std::int64_t{source_->next() >> DroppedBits};
  core::logDebug("[port:story] rand (math.c:5): {}", drawn);
  return drawn;
}

void StorySoundRelay::playSound(std::int64_t slot, std::int64_t sound) {
  if (target_ != nullptr) {
    target_->playSound(slot, sound);
  }
}

void StoryMusicRelay::playBgm(std::int64_t font) {
  if (target_ != nullptr) {
    target_->playBgm(font);
  }
}

void StoryMusicRelay::resetBgm() {
  if (target_ != nullptr) {
    target_->resetBgm();
  }
}

void StoryMusicRelay::enterMap() {
  if (target_ != nullptr) {
    target_->enterMap();
  }
}

void StoryMusicRelay::mapHeadDone() {
  if (target_ != nullptr) {
    target_->mapHeadDone();
  }
}

std::optional<game::story::TunedRoll> StoryRoamingRares::tuned(std::int64_t variable,
                                                               std::int64_t highest) const {
  if (!chance_ || !runner_->has_value()) {
    return std::nullopt;
  }
  const std::vector<game::story::SectionRef> running = (*runner_)->sections().running();
  if (running.empty()) {
    return std::nullopt;
  }
  const auto roll = std::ranges::find_if(rolls_, [&](const RoamingRareRoll& candidate) {
    return candidate.section == running.back() && candidate.variable == variable &&
           candidate.highest == highest;
  });
  if (roll == rolls_.end()) {
    return std::nullopt;
  }
  core::logDebug("{}", messages::formatMessage(messages::RoamingRareRollTuned, roll->section.script,
                                               roll->section.section, *chance_));
  return game::story::TunedRoll{.hitsAtMost = roll->hitsAtMost, .percent = *chance_};
}

void StorySessionPorts::bind(GameSession& session) {
  random.bind(session.random());
  sound.bind(session.audio().sound());
  music.bind(session.audio().music());
}

} // namespace dwe::session
