#include <GameSession.hpp>
#include <StoryAdapter.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "StoryAdapterFixture.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

using dwe::session::FirstRaisedTrigger;
using dwe::session::StoryAdapter;
using dwe::session::testing::TestPacks;
using namespace dwe::session::testing::story;
using dwe::session::testing::errorOf;

namespace {

// A made-up ruleset that extends the original with room for a mod's story: 64 extra triggers, 4
// extra variables up to 100000, and raised triggers from 800 on for 32 species past the base's 63.
constexpr std::string_view ModdedRuleset =
    "id: modded\nname: \"Modded\"\nversion: 0.1.0\nextends: original\nsections: [story]\n";
constexpr std::string_view ModdedStory = R"(ticks_per_frame: 3
variable_max: 255
frozen_variable: 0
frozen_value: 3
talk_facing_trigger: 44
show_name_variable: 6
show_name_by_event: 0
show_name_always: 1
show_name_never: 2
capacity:
  extra_triggers: 64
  extra_variables: 4
  extra_variable_max: 100000
  extra_raised: {first_trigger: 800, species: 32}
)";

} // namespace

TEST_CASE("a ruleset's capacity sizes the story and gives more species raised triggers") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory},
                        {"rules/modded/ruleset.yaml", ModdedRuleset},
                        {"rules/modded/story.yaml", ModdedStory}};
  const auto saved = storySession(packs, "modded");
  StoryAdapter& story = *saved.story;
  CHECK(story.state().triggerCount() == 864);
  CHECK(story.state().variableCount() == 260);
  CHECK(story.statePort()->triggerCount() == 864);

  // Species 63 + 7 is raised as trigger 807; one past the range is kept apart, as before.
  story.record().markRaised(70);
  CHECK(isSet(story, 807));
  CHECK(story.record().raised(70));
  story.record().markRaised(95);
  CHECK_FALSE(story.state().trigger(832).value());
  CHECK(story.record().raised(95));
  CHECK(story.record().raisedSpecies().contains(70));
  CHECK(story.record().raisedSpecies().contains(95));

  REQUIRE(story.state().setVariable(259, 90'000).has_value());
  auto file = saved.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  const auto loaded = storySession(packs, "modded");
  const auto read = loaded.session->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(isSet(*loaded.story, 807));
  CHECK(loaded.story->state().variable(259).value() == 90'000);
}

TEST_CASE("co-op keeps a player's own story facts out of the shared world") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory},
                        {"rules/modded/ruleset.yaml", ModdedRuleset},
                        {"rules/modded/story.yaml", ModdedStory}};
  const auto session = storySession(packs, "modded");
  const StoryAdapter& story = *session.story;
  // The raised species (the base's and the ruleset's), the medals, the item boxes and the talk's
  // facing are the player's own.
  for (const std::int32_t own :
       {FirstRaisedTrigger, FirstRaisedTrigger + 62, 800, 831, dwe::session::FirstMedalTrigger,
        dwe::session::FirstMedalTrigger + 17, dwe::session::FirstPlayerItemTrigger, 48, 44}) {
    CHECK_MESSAGE(story.coop().playerOwnTrigger(own), own);
  }
  // Chests, recruits, doors and story events are the world's.
  for (const std::int32_t world : {0, 43, 49, 100, FirstRaisedTrigger + 63, 832, 863}) {
    CHECK_FALSE_MESSAGE(story.coop().playerOwnTrigger(world), world);
  }
  // The freeze and the next map's name follow each player's scripts.
  CHECK(story.coop().playerOwnVariable(0));
  CHECK(story.coop().playerOwnVariable(6));
  CHECK_FALSE(story.coop().playerOwnVariable(1));
  CHECK_FALSE(story.coop().playerOwnVariable(259));
}

TEST_CASE("co-op: the meat farm's day count is each player's, so every player gets the meat") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto session = storySession(packs);
  CHECK(session.story->coop().playerOwnVariable(31));
  // The other day counters place NPCs on the maps: the world's.
  CHECK_FALSE(session.story->coop().playerOwnVariable(28));
  CHECK_FALSE(session.story->coop().playerOwnVariable(30));
}

TEST_CASE("co-op: the canyon shop's job runs on each player's own counter") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto session = storySession(packs);
  // The customers served, the tally's bytes and what each turn tells the scripts.
  for (const std::int32_t variable : {123, 243, 244, 110, 117, 248}) {
    CHECK_MESSAGE(session.story->coop().playerOwnVariable(variable), variable);
  }
  CHECK(session.story->coop().playerOwnTrigger(101));
  // The shopkeeper joining the city is the world's.
  CHECK_FALSE(session.story->coop().playerOwnTrigger(247));
  CHECK_FALSE(session.story->coop().playerOwnVariable(1));
}

TEST_CASE("co-op: the variables scripts hand to the engine's routines stay in each game") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto session = storySession(packs);
  // A routine's map object and animation, a mood bubble's character and face, the bird's map and
  // entrance: set right before the call that reads them, in the game that runs the script.
  CHECK(session.story->coop().playerOwnVariable(247));
  CHECK(session.story->coop().playerOwnVariable(248));
  // The roll a map entry keeps for its doors (the Toy Mansion) is each game's too.
  CHECK(session.story->coop().playerOwnVariable(110));
  CHECK_FALSE(session.story->coop().playerOwnVariable(246));
  CHECK_FALSE(session.story->coop().playerOwnVariable(249));
}

namespace {

// A stand-in for the plains' map entry (MAPHEAD 0x13, map 19): its roll places Mamemon (trigger 1
// here) until Mamemon joined (213), then a later roll that the tests compare. Map 20's entry rolls
// the same, but no roaming rare roll is listed for it.
constexpr std::string_view MapHeadModule = R"lua(-- dwx lua 3: a module of the tests
local story <const> = story
local ENDED <const> = story.ENDED
local function plains()
  story.store_random(100, 99)
  if story.var(100) <= 2 and not story.trigger(213) then
    story.set_trigger(1)
  end
  story.store_random(101, 99)
  return ENDED
end
return { script = 0, sections = { [19] = plains, [20] = plains } }
)lua";
constexpr std::int32_t Plains = 19;
constexpr std::int32_t Unlisted = 20;
constexpr std::int32_t Placed = 1;
constexpr std::int32_t MamemonJoined = 213;
constexpr int RuleEntryCount = 2000;

struct MapEntries {
  int placed = 0;
  std::vector<std::int32_t> laterRolls;
};

MapEntries enterRepeatedly(std::optional<std::int32_t> percent, std::int32_t map,
                           bool joined = false) {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory},
                        {"story/000.lua", MapHeadModule}};
  const auto [session, story] = storySession(packs);
  story->scripts().ports().roaming.setChance(percent);
  REQUIRE(story->state().setTrigger(MamemonJoined, joined));
  MapEntries entries;
  for (int entry = 0; entry < RuleEntryCount; ++entry) {
    REQUIRE(story->state().setTrigger(Placed, false));
    story->field().mapEntered(map);
    for (int tick = 0; tick < 30 && story->scriptRunning(); ++tick) {
      session->tick(dwe::session::testing::Tick);
    }
    REQUIRE_FALSE(story->scriptRunning());
    entries.placed += isSet(*story, Placed) ? 1 : 0;
    entries.laterRolls.push_back(story->state().variable(101).value_or(-1));
  }
  return entries;
}

} // namespace

TEST_CASE("a roaming rare's tuned chance places it about that often, with the original's draws") {
  const MapEntries original = enterRepeatedly(std::nullopt, Plains);
  const MapEntries tenPercent = enterRepeatedly(10, Plains);
  CHECK(original.placed > RuleEntryCount * 15 / 1000);
  CHECK(original.placed < RuleEntryCount * 45 / 1000);
  CHECK(tenPercent.placed > RuleEntryCount * 7 / 100);
  CHECK(tenPercent.placed < RuleEntryCount * 13 / 100);
  CHECK(tenPercent.laterRolls == original.laterRolls);
}

TEST_CASE("the tuned chance leaves the original's conditions and other rolls alone") {
  CHECK(enterRepeatedly(50, Plains, true).placed == 0);
  const MapEntries unlisted = enterRepeatedly(50, Unlisted);
  const MapEntries original = enterRepeatedly(std::nullopt, Unlisted);
  CHECK(unlisted.placed == original.placed);
  CHECK(unlisted.laterRolls == original.laterRolls);
}

TEST_CASE("co-op free roam: the group maps are the rules' Mt Infinity and ending (#450)") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto session = storySession(packs);
  for (const std::string_view map : {"mgen01", "mgen09", "mgen10", "mgen98", "mgen99", "tend01"}) {
    CHECK_MESSAGE(session.story->coop().coopGroupMap(map), map);
  }
  for (const std::string_view map : {"mgen11", "mgen16", "room08", "drim01", ""}) {
    CHECK_FALSE_MESSAGE(session.story->coop().coopGroupMap(map), map);
  }
  // A ruleset that leaves the key out has none.
  const TestPacks modded{{"data/digimon.yaml", digimonTable},
                         {"data/new_game_story.yaml", newGameStory},
                         {"rules/modded/ruleset.yaml", ModdedRuleset},
                         {"rules/modded/story.yaml", ModdedStory}};
  CHECK_FALSE(storySession(modded, "modded").story->coop().coopGroupMap("mgen01"));
}
