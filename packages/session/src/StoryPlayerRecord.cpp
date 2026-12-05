#include <CoreLog.hpp>
#include <SessionMessages.hpp>
#include <StoryPlayerRecord.hpp>

#include <cstdint>
#include <optional>
#include <set>
#include <string>

namespace dwe::session {

using messages::formatMessage;

std::optional<std::int32_t> StoryPlayerRecord::raisedTrigger(std::int32_t species) const {
  if (species < 0) {
    return std::nullopt;
  }
  if (species < RaisedSpeciesLimit) {
    return FirstRaisedTrigger + species;
  }
  const std::int32_t past = species - RaisedSpeciesLimit;
  if (past < extraRange_.species) {
    return extraRange_.firstTrigger + past;
  }
  return std::nullopt;
}

bool StoryPlayerRecord::raised(std::int32_t species) const {
  if (const auto trigger = raisedTrigger(species)) {
    return state_->trigger(*trigger).value_or(false);
  }
  return species >= 0 && unnumbered_.contains(species);
}

void StoryPlayerRecord::markRaised(std::int32_t species) {
  if (species < 0) {
    core::logWarning("{}",
                     formatMessage(messages::StoryRaisedUnnumbered, species, RaisedSpeciesLimit));
    return;
  }
  const auto trigger = raisedTrigger(species);
  if (!trigger) {
    unnumbered_.insert(species);
    return;
  }
  if (auto written = state_->setTrigger(*trigger, true); !written) {
    core::logWarning("{}", written.error().message);
  }
}

std::set<std::int32_t> StoryPlayerRecord::raisedSpecies() const {
  std::set<std::int32_t> species;
  for (std::int32_t number = 0; number < RaisedSpeciesLimit + extraRange_.species; ++number) {
    if (raised(number)) {
      species.insert(number);
    }
  }
  species.insert(unnumbered_.begin(), unnumbered_.end());
  return species;
}

bool StoryPlayerRecord::hasMedal(std::int32_t medal) const {
  return medal >= 0 && medal < MedalCount &&
         state_->trigger(FirstMedalTrigger + medal).value_or(false);
}

std::int32_t StoryPlayerRecord::medalCount() const {
  std::int32_t count = 0;
  for (std::int32_t medal = 0; medal < MedalCount; ++medal) {
    if (hasMedal(medal)) {
      ++count;
    }
  }
  return count;
}

bool StoryPlayerRecord::hasPlayerItem(std::int32_t slot) const {
  return slot >= 0 && slot < PlayerItemCount &&
         state_->trigger(FirstPlayerItemTrigger + slot).value_or(false);
}

bool StoryPlayerRecord::ownsTrigger(std::int32_t trigger) const {
  const auto within = [trigger](std::int32_t first, std::int32_t count) {
    return trigger >= first && trigger < first + count;
  };
  return within(FirstRaisedTrigger, RaisedSpeciesLimit) ||
         within(extraRange_.firstTrigger, extraRange_.species) ||
         within(FirstMedalTrigger, MedalCount) || within(FirstPlayerItemTrigger, PlayerItemCount);
}

void StoryPlayerRecord::startNewGame(std::optional<std::int32_t> starter) {
  unnumbered_.clear();
  if (starter && !raisedTrigger(*starter)) {
    unnumbered_.insert(*starter);
  }
}

void StoryPlayerRecord::keepSavedUnnumbered() {
  unnumbered_.clear();
  if (!savedRaised_) {
    return;
  }
  for (const std::int32_t species : savedRaised_()) {
    if (species >= RaisedSpeciesLimit && !raisedTrigger(species)) {
      unnumbered_.insert(species);
    }
  }
}

void StoryPlayerRecord::raiseSaved() {
  unnumbered_.clear();
  if (!savedRaised_) {
    return;
  }
  const std::set<std::int32_t> raised = savedRaised_();
  for (const std::int32_t species : raised) {
    markRaised(species);
  }
  core::logInfo("{}", formatMessage(messages::StoryRaisedFromSave, raised.size()));
}

} // namespace dwe::session
