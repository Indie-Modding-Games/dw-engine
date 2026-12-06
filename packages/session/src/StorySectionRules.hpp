#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>
#include <SectionHost.hpp>
#include <StoryOrders.hpp>
#include <StoryRunner.hpp>
#include <StoryState.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

// The ruleset section of the story (rules/<id>/story.yaml).
inline constexpr std::string_view StorySection = "story";

// The raised triggers of the species past the base range (RaisedSpeciesLimit): species
// RaisedSpeciesLimit + k is raised as trigger firstTrigger + k, for k below `species`. They live in
// the ruleset's extra triggers, so a mod with more species keeps them where scripts can test them.
struct ExtraRaisedRange {
  std::int32_t firstTrigger = game::story::BaseTriggerCount;
  std::int32_t species = 0;

  friend bool operator==(const ExtraRaisedRange&, const ExtraRaisedRange&) = default;
};

// A map entry's roll that places a roaming rare: the section's store_random into `variable` from
// 0 to `highest` places it on `hitsAtMost` or less.
struct RoamingRareRoll {
  game::story::SectionRef section;
  std::int64_t variable = 0;
  std::int64_t highest = 0;
  std::int64_t hitsAtMost = 0;

  friend bool operator==(const RoamingRareRoll&, const RoamingRareRoll&) = default;
};

struct StorySectionRules {
  // Engine ticks per frame of the original: the engine ticks at 60 Hz and the original's story ran
  // at 20 frames a second, so the original's is 3.
  std::uint32_t ticksPerFrame = 0;
  game::story::StoryRules rules;
  game::story::StoryFlowRules flow;
  // What the ruleset adds to the original's 800 triggers and 256 variables (`capacity`; none when
  // the section leaves it out).
  game::story::StoryCapacity capacity;
  ExtraRaisedRange extraRaised;
  std::vector<RoamingRareRoll> roamingRares;
  // Variables each co-op player keeps for itself (`player_own_variables`): a reward a script gives
  // once per player, as the meat farm's days since its last meat.
  std::vector<std::int32_t> playerOwnVariables;
  // Triggers each co-op player keeps for itself (`player_own_triggers`), as the shop job's
  // halfway line.
  std::vector<std::int32_t> playerOwnTriggers;
  // Maps the co-op group enters together (`coop_group_maps`, story lock map patterns): in free
  // roam a guest goes in only where the host stands (coop-free-roam.md).
  std::vector<std::string> coopGroupMaps;
};

core::Result<StorySectionRules> readStoryRules(const ruleset::Section& section);

} // namespace dwe::session
