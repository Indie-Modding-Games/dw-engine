#include <StoryCoopShares.hpp>
#include <StoryLock.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session {

void StoryCoopShares::follow(const StorySectionRules& story) {
  variables_ = story.playerOwnVariables;
  triggers_ = story.playerOwnTriggers;
  groupMaps_ = story.coopGroupMaps;
}

bool StoryCoopShares::playerOwnTrigger(std::int32_t trigger) const {
  return record_->ownsTrigger(trigger) || std::cmp_equal(trigger, flow_->talkFacingTrigger) ||
         std::ranges::contains(triggers_, trigger);
}

bool StoryCoopShares::playerOwnVariable(std::int32_t variable) const {
  return std::cmp_equal(variable, flow_->frozenVariable) ||
         std::cmp_equal(variable, flow_->showNameVariable) ||
         std::ranges::contains(variables_, variable);
}

bool StoryCoopShares::coopGroupMap(std::string_view mapId) const {
  return std::ranges::any_of(
      groupMaps_, [&](const std::string& pattern) { return mapPatternMatches(pattern, mapId); });
}

} // namespace dwe::session
