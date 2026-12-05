#pragma once

#include <StoryPlayerRecord.hpp>
#include <StoryRunner.hpp>
#include <StorySectionRules.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

// Which triggers and variables belong to one player rather than to the world co-op players share
// (multiplayer.md, "Shared world interactions"): the raised species, the medals and the player
// page's items are the player's own, and so are the script flow's own (the freeze, the talk's
// facing, the next map's name), which follow that player's scripts, and the ruleset's
// player_own_variables (a reward each player gets once). The rest is the world.
class StoryCoopShares {
public:
  // The record and the runner's flow rules must outlive the shares.
  StoryCoopShares(const StoryPlayerRecord& record, const game::story::StoryFlowRules& flow)
      : record_{&record}, flow_{&flow} {}

  // Takes the player's own lists and the group maps of the rules read.
  void follow(const StorySectionRules& story);
  [[nodiscard]] bool playerOwnTrigger(std::int32_t trigger) const;
  [[nodiscard]] bool playerOwnVariable(std::int32_t variable) const;
  // Whether the ruleset's coop_group_maps lists map `mapId`.
  [[nodiscard]] bool coopGroupMap(std::string_view mapId) const;

private:
  const StoryPlayerRecord* record_;
  const game::story::StoryFlowRules* flow_;
  std::vector<std::int32_t> variables_;
  std::vector<std::int32_t> triggers_;
  std::vector<std::string> groupMaps_;
};

} // namespace dwe::session
