#include <CoreStoryModules.hpp>
#include <PartnerRoutines.hpp>
#include <SaveAutosave.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "StoryStageRig.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

// One story event per stage of the story lock (rules/original/story_lock.yaml), E0 being the
// opening of a new game: each plays a stand-in section shaped like the stage's event through the
// story's runner and scenes, and checks what the event leaves and that the stage opens the way in.
// Every number of the scripts here is made up but the ruleset's own
// (rules/original/story_scenes.yaml: the recruits' first trigger, the battle's variables, the new
// game's map).

using dwe::session::testing::TestPacks;
using namespace story_stages;

namespace {

constexpr std::uint16_t MapHeadScript = 0;
constexpr std::uint16_t StagesEventScript = 901;
constexpr std::uint16_t SequenceScript = 902;
constexpr std::uint16_t EventSection = 1;

// rules/original/story_scenes.yaml.
constexpr std::int32_t NewGameMap = 204;
constexpr std::int32_t FirstRecruit = 200;
constexpr std::int32_t OutcomeVariable = 255;
constexpr std::int32_t StagesFixedFightTrigger = 1;
constexpr std::int32_t SellingTrigger = 3;

constexpr std::int32_t DoneTrigger = 600;

constexpr SectionRef Event{.script = StagesEventScript, .section = EventSection};

// A story module of the base pack: `body` holds its routines and its return table.
std::string storyModule(std::uint16_t script, std::string_view body) {
  return std::format("{}{}: a stand-in for script {}\nlocal story <const> = story\n"
                     "local ENDED <const> = story.ENDED\n{}",
                     dwe::core::story_modules::HeaderPrefix, dwe::core::story_modules::Version,
                     script, body);
}

std::string modulePath(std::uint16_t script) {
  return std::format("story/{:03}.lua", script);
}

StageRig stageRig(const TestPacks& packs, std::string_view stage) {
  return StageRig{packs.files(), stage, dwe::session::testing::fixtureFormsTable()};
}

std::string eventModule(std::string_view routine) {
  return storyModule(StagesEventScript,
                     std::string{"local routines = {}\nfunction routines.at_0001()\n"} +
                         std::string{routine} +
                         "\nend\nreturn { script = 901, sections = { [1] = routines.at_0001 } }\n");
}

std::string mapHead(std::string_view sections) {
  return storyModule(MapHeadScript, std::string{"return { script = 0, sections = {\n"} +
                                        std::string{sections} + "\n} }\n");
}

const std::string quietMapHead = mapHead("");

bool closedBefore(const StageRig& rig, std::string_view before, std::string_view from,
                  std::string_view to) {
  return !rig.lockAt(before).exitOpen(from, to);
}

bool autosavedFor(const StageRig& rig, dwe::game::save::AutosaveReason reason) {
  return std::ranges::contains(rig.log().autosaves, reason);
}

} // namespace

TEST_CASE("E0, the opening: the new game's map head asks for the names and leaves for the town") {
  const std::string head = mapHead(R"lua(
  [204] = function()
    if story.trigger(600) then return ENDED end
    story.call_routine(32)
    story.set_trigger(600)
    story.warp_to(10, 1, 0)
    return ENDED
  end,)lua");
  const TestPacks packs{{modulePath(MapHeadScript), head}};
  StageRig rig = stageRig(packs, "stage_1");

  rig.story().field().mapEntered(NewGameMap);
  rig.run();

  CHECK(rig.log().screens == std::vector{StoryScreen::NewGameMenu});
  CHECK(rig.trigger(DoneTrigger));
  CHECK(rig.log().mapChanges == std::vector<MapChange>{{.map = 10, .exit = 1}});
  CHECK(rig.story().lock().mapOpen("topn01"));
  CHECK(rig.story().lock().mapOpen("twna01"));
  CHECK_FALSE(rig.story().lock().mapOpen("trop01"));
}

TEST_CASE("E1, the Native Forest: a resident joins the city and the game autosaves") {
  constexpr std::int32_t Resident = FirstRecruit + 3;
  const TestPacks packs{{modulePath(MapHeadScript), quietMapHead},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  if story.trigger(203) then return ENDED end
  story.set_trigger(203)
  return ENDED)lua")}};
  StageRig rig = stageRig(packs, "stage_1");

  rig.play(Event);
  rig.runFor(AutosaveFrames);

  CHECK(rig.trigger(Resident));
  CHECK(autosavedFor(rig, dwe::game::save::AutosaveReason::RecruitJoin));
  CHECK(rig.story().lock().exitOpen("mayo00", "mayo01"));
  CHECK_FALSE(rig.story().lock().exitOpen("mayo05", "trop01"));
}

TEST_CASE("E2, the jungle: a boss fight won lets its section go on") {
  const TestPacks packs{{modulePath(MapHeadScript), quietMapHead},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  story.set_var(250, 2)
  story.set_var(251, 252)
  story.start_battle(0)
  if story.var(255) == 1 then story.set_trigger(600) end
  return ENDED)lua")}};
  StageRig rig = stageRig(packs, "stage_2");

  rig.play(Event);

  REQUIRE(rig.log().battles.size() == 1);
  CHECK_FALSE(rig.log().battles.front().fixedFight);
  CHECK(rig.variable(OutcomeVariable) == 1);
  CHECK(rig.trigger(DoneTrigger));
  CHECK(rig.scenes().battleCounters().started == 1);
  CHECK(rig.story().lock().exitOpen("mayo05", "trop01"));
  CHECK(closedBefore(rig, "stage_1", "mayo05", "trop01"));
}

TEST_CASE("E3, Mt. Panorama: a fight lost moves the script to the map head's defeat section") {
  const std::string head = mapHead(R"lua(
  [1246] = function()
    story.set_trigger(600)
    return ENDED
  end,)lua");
  const TestPacks packs{{modulePath(MapHeadScript), head},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  story.set_var(250, 2)
  story.set_var(251, 252)
  story.start_battle(0)
  story.set_trigger(601)
  return ENDED)lua")}};
  StageRig rig = stageRig(packs, "stage_3");
  rig.app().answerBattlesWith(BattleOutcome::Defeat);

  rig.play(Event);

  REQUIRE(rig.log().battles.size() == 1);
  CHECK(rig.trigger(DoneTrigger));
  CHECK_FALSE(rig.trigger(DoneTrigger + 1));
  CHECK(rig.story().lock().exitOpen("mayo02_2", "miha00"));
  CHECK(closedBefore(rig, "stage_2", "mayo02_2", "miha00"));
}

TEST_CASE("E4, the Great Canyon: the bird's trips open their screen and the section waits for it") {
  const TestPacks packs{{modulePath(MapHeadScript), quietMapHead},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  story.call_routine(10)
  story.set_trigger(600)
  return ENDED)lua")}};
  StageRig rig = stageRig(packs, "stage_4");

  rig.play(Event);

  CHECK(rig.log().screens == std::vector{StoryScreen::BirdTransport});
  CHECK(rig.trigger(DoneTrigger));
  CHECK(rig.story().lock().exitOpen("trop03", "gcan01"));
  CHECK(closedBefore(rig, "stage_3", "trop03", "gcan01"));
}

TEST_CASE("E5, Freezeland: a fixed fight won makes the whale a resident") {
  constexpr std::int32_t Whale = FirstRecruit + 24;
  const TestPacks packs{{modulePath(MapHeadScript), quietMapHead},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  story.set_trigger(1)
  story.set_var(250, 2)
  story.set_var(251, 252)
  story.start_battle(0)
  if story.var(255) ~= 1 then return ENDED end
  story.unset_trigger(1)
  story.set_trigger(224)
  return ENDED)lua")}};
  StageRig rig = stageRig(packs, "stage_5");

  rig.play(Event);
  rig.runFor(AutosaveFrames);

  REQUIRE(rig.log().battles.size() == 1);
  CHECK(rig.log().battles.front().fixedFight);
  CHECK_FALSE(rig.trigger(StagesFixedFightTrigger));
  CHECK(rig.trigger(Whale));
  CHECK(autosavedFor(rig, dwe::game::save::AutosaveReason::RecruitJoin));
  CHECK(rig.story().lock().exitOpen("gcan03", "frzl01"));
  CHECK(closedBefore(rig, "stage_4", "gcan03", "frzl01"));
}

TEST_CASE("E6, Factorial Town: a sequence runs on in another script and counts its rounds") {
  const std::string sequence = storyModule(SequenceScript, R"lua(
local routines = {}
function routines.at_0001()
  story.add_to_var(40, 1)
  if story.var(40) < 3 then return story.jump_to_file(902, 1) end
  story.set_trigger(600)
  return ENDED
end
return { script = 902, sections = { [1] = routines.at_0001 } }
)lua");
  const TestPacks packs{{modulePath(MapHeadScript), quietMapHead},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  story.set_var(40, 0)
  return story.jump_to_file(902, 1))lua")},
                        {modulePath(SequenceScript), sequence}};
  StageRig rig = stageRig(packs, "stage_6");

  rig.play(Event);

  CHECK(rig.variable(40) == 3);
  CHECK(rig.trigger(DoneTrigger));
  CHECK(rig.story().lock().mapOpen("fact01"));
  CHECK(rig.story().lock().mapOpen("map_239"));
  CHECK_FALSE(rig.lockAt("stage_5").mapOpen("fact01"));
}

TEST_CASE("E7, the optional modules: a shopkeeper opens the shop, or the recycle shop") {
  const TestPacks packs{{modulePath(MapHeadScript), quietMapHead},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  story.call_routine(8)
  return ENDED)lua")}};
  StageRig rig = stageRig(packs, "stage_7");

  rig.play(Event);
  REQUIRE(rig.story().state().setTrigger(SellingTrigger, true).has_value());
  rig.play(Event);

  CHECK(rig.log().screens == std::vector{StoryScreen::Shop, StoryScreen::RecycleShop});
  CHECK(rig.story().lock().exitOpen("gias08", "stic01"));
  CHECK(closedBefore(rig, "stage_6", "gias08", "stic01"));
}

TEST_CASE("E8, Mt. Infinity: the ending scene plays and the game ends") {
  const TestPacks packs{{modulePath(MapHeadScript), quietMapHead},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  story.call_routine(53)
  return ENDED)lua")}};
  StageRig rig = stageRig(packs, "stage_8");

  rig.play(Event);

  CHECK(rig.log().partnerScenes == std::vector{dwe::game::story::PartnerScene::Ending});
  CHECK(rig.log().gameEnded);
  CHECK(rig.story().lock().mapOpen("mgen01"));
  CHECK_FALSE(rig.lockAt("stage_7").mapOpen("mgen01"));
  CHECK_FALSE(rig.story().lock().exitOpen("frzl05", "mgen11"));
}

TEST_CASE("E9, the post-game: the way into the Back Dimension opens only after the ending") {
  const TestPacks packs{{modulePath(MapHeadScript), quietMapHead},
                        {modulePath(StagesEventScript), eventModule(R"lua(
  if story.var(16) == 0 then return ENDED end
  story.warp_to(180, 2, 0)
  return ENDED)lua")}};
  StageRig rig = stageRig(packs, "stage_9");

  rig.play(Event);
  CHECK(rig.log().mapChanges.empty());
  REQUIRE(rig.story().state().setVariable(16, 1).has_value());
  rig.play(Event);

  CHECK(rig.log().mapChanges == std::vector<MapChange>{{.map = 180, .exit = 2}});
  CHECK(rig.story().lock().exitOpen("frzl05", "mgen11"));
  CHECK(closedBefore(rig, "stage_8", "frzl05", "mgen11"));
}
