#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <SessionStoryLua.hpp>
#include <SessionStoryProps.hpp>
#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>
#include <StoryState.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "StoryAdapterFixture.hpp"
#include "StoryPropsFixture.hpp"
#include "adapter_fixture.hpp"
#include "packages/session/src/story_routines/routines.hpp"
#include "packages/session/src/story_scenes_context.hpp"
#include "story_lua_fixture.hpp"

using dwe::session::MoodBubbleShown;
using dwe::session::WhiteFadeStarted;
using dwe::session::testing::takeAll;

namespace {

// The game pack's rules/original/story_scenes.yaml, read.
dwe::session::StoryScenesRules gamePackSceneRules() {
  std::ifstream in{std::filesystem::path{DWE_GAME_PACK} / "rules/original/story_scenes.yaml"};
  REQUIRE(in);
  const std::string text{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node);
  auto rules = dwe::session::readStoryScenesRules(
      {.name = "story_scenes", .owner = "original", .file = "story_scenes.yaml", .node = *node});
  REQUIRE_MESSAGE(rules.has_value(), rules.error().message);
  return std::move(*rules);
}

// A new game's story on the test packs and the scenes' context on it, for the routines.
struct StoryRoutineRig {
  dwe::session::testing::TestPacks packs;
  dwe::session::testing::story::StorySession session =
      dwe::session::testing::story::storySession(packs);
  dwe::session::StoryAdapter& state = *session.story;
  dwe::session::StoryScenesContext scenes{dwe::session::StoryScenesDesc{.story = &state}};
};

} // namespace

TEST_CASE("the Beetle Cup entry writes the cup, the partner and the entry day of routine 33") {
  // script_interp.c:1796: 0x95 on any day but 0x16, which writes 0x16.
  const auto before = dwe::session::beetleCupEntry(3, 21);
  CHECK(before.entryDay == 0x95);
  CHECK(before.cup == 0x16);
  CHECK(before.entrant == 21);
  CHECK(dwe::session::beetleCupEntry(0x16, 1).entryDay == 0x16);
  CHECK(dwe::session::beetleCupEntry(0x17, 1).entryDay == 0x95);
  dwe::session::StoryScenesContext scenes{dwe::session::StoryScenesDesc{}};
  REQUIRE(dwe::session::registerBeetleCupEntryRoutine(scenes));
  // Without a game the routine only goes on.
  const auto entered = scenes.routines.call(33);
  REQUIRE(entered);
  CHECK(std::holds_alternative<dwe::game::story::RoutineGoesOn>(*entered));
}

TEST_CASE("the mist goes in 7 frames from the boot palettes and in 1 once the trigger cleared it") {
  using dwe::session::MistPalettes;
  // overworld.c: MIST_CLUT_Y starts at 0x50 and 0x10; tickRemoveMist adds 0x10 a frame.
  MistPalettes boot;
  int frames = 1;
  while (!dwe::session::removeMistOneFrame(boot)) {
    ++frames;
    REQUIRE(frames < 20);
  }
  CHECK(frames == 7);
  CHECK(boot.mist05 == 0xc0);
  CHECK(boot.others == 0x80);
  // renderMist already put the palettes of no mist: the first tick ends it.
  MistPalettes cleared{.mist05 = dwe::session::MistClearedMist05,
                       .others = dwe::session::MistClearedOthers};
  CHECK(dwe::session::removeMistOneFrame(cleared));
  CHECK(cleared.mist05 == 0xc0);
  CHECK(cleared.others == 0x80);
  dwe::session::StoryScenesContext scenes{dwe::session::StoryScenesDesc{}};
  REQUIRE(dwe::session::registerRemoveMistRoutine(scenes));
  CHECK(scenes.routines.registered(37));
}

TEST_CASE("the mist shows on its screens with the palettes the story leaves (renderMist)") {
  using dwe::session::MistLook;
  using dwe::session::MistPalettes;
  using dwe::session::mistThisFrame;
  MistPalettes mist;
  // renderMapOverlays: 115-119, 121, 0xa3 and 0xdc; not mist06 (120) nor File City.
  CHECK_FALSE(mistThisFrame(120, mist, false, false).has_value());
  CHECK_FALSE(mistThisFrame(204, mist, false, false).has_value());
  // A map whose entry says `mist` (an added one, numbered past the original's) is one more of the
  // others.
  const auto marked = mistThisFrame(300, mist, false, false, true);
  REQUIRE(marked.has_value());
  CHECK(marked->frontPalette == 1);
  // MIST_CLUT_Y 0x10 for mist01-04 and 07, 0x50 for mist05 (0x77): palettes 1 and 5.
  const auto mist01 = mistThisFrame(115, mist, false, false);
  REQUIRE(mist01.has_value());
  CHECK(mist01->backPalette == 0);
  CHECK(mist01->frontPalette == 1);
  const auto mist05 = mistThisFrame(0x77, mist, false, false);
  REQUIRE(mist05.has_value());
  CHECK(mist05->frontPalette == 5);
  // The sewer: palette 0 for both layers, whatever MIST_CLUT_Y holds; gone with trigger 0x155.
  const auto sewer = mistThisFrame(0xa3, mist, false, false);
  REQUIRE(sewer.has_value());
  CHECK(sewer->frontPalette == 0);
  CHECK_FALSE(mistThisFrame(0xdc, mist, false, true).has_value());
  CHECK(mistThisFrame(117, mist, false, true).has_value());
  // Trigger 0x94 on 0xdc leaves the palettes as they are; on any other mist screen it clears them
  // for good (measured: MIST_CLUT_Y 0xc0 and 0x80 frames after setting it on mist01).
  CHECK(mistThisFrame(0xdc, mist, true, false).has_value());
  CHECK(mist.mist05 == 0x50);
  const auto cleared = mistThisFrame(116, mist, true, false);
  REQUIRE(cleared.has_value());
  CHECK(cleared->backPalette == 0);
  CHECK(cleared->frontPalette == 8);
  CHECK(mist.mist05 == 0xc0);
  CHECK(mist.others == 0x80);
  // Off the trigger the palettes stay cleared; mist05 reads palette 12.
  CHECK(mistThisFrame(0x77, mist, false, false)->frontPalette == 12);
  // Off the mist screens nothing changes.
  MistPalettes untouched;
  CHECK_FALSE(mistThisFrame(1, untouched, true, false).has_value());
  CHECK(untouched.mist05 == 0x50);
}

TEST_CASE("routines 51 and 52 load the boss's and the ending's sound banks and go on") {
  // script_interp.c:1846, 1853: loadMapSounds2(0x15) and loadMapSounds2(0x14).
  CHECK(dwe::session::loadRoutineSounds(51) == 0x15);
  CHECK(dwe::session::loadRoutineSounds(52) == 0x14);
  CHECK_FALSE(dwe::session::loadRoutineSounds(50).has_value());
  // script_interp.c:1845: 51 also loads the boss's own bank: readVBALLSection(5, 0x73).
  CHECK(dwe::session::loadRoutineSpeciesBank(51) ==
        dwe::session::RoutineSpeciesBank{.slot = 5, .type = 0x73});
  CHECK_FALSE(dwe::session::loadRoutineSpeciesBank(52).has_value());
  dwe::session::StoryScenesContext scenes{dwe::session::StoryScenesDesc{}};
  REQUIRE(dwe::session::registerBossAndEndingLoadRoutines(scenes));
  for (const std::int64_t routine : {51, 52}) {
    const auto loaded = scenes.routines.call(routine);
    REQUIRE(loaded);
    CHECK(std::holds_alternative<dwe::game::story::RoutineGoesOn>(*loaded));
  }
  // Without a game nothing holds slot 8.
  CHECK_FALSE(scenes.marks.routineSoundsMap.has_value());
}

TEST_CASE("routine 53 waits for the ending scene's sync and then ends the game") {
  using dwe::game::story::RoutineWaits;
  using dwe::game::story::TaskDone;
  using dwe::game::story::TaskRunning;
  dwe::session::StoryScenesContext scenes{dwe::session::StoryScenesDesc{}};
  REQUIRE(dwe::session::registerStartEndingRoutine(scenes));
  const auto started = scenes.routines.call(53);
  REQUIRE(started);
  const auto* waits = std::get_if<RoutineWaits>(&*started);
  REQUIRE(waits != nullptr);
  // The scene is playing: tamerTickEnding has not set SOME_SCRIPT_SYNC_BIT yet.
  scenes.sync.begin();
  CHECK(std::holds_alternative<TaskRunning>(waits->task->tick()));
  CHECK(std::holds_alternative<TaskRunning>(waits->task->tick()));
  CHECK_FALSE(scenes.requests.gameEnded);
  scenes.sync.finish();
  CHECK(std::holds_alternative<TaskDone>(waits->task->tick()));
  CHECK(scenes.requests.gameEnded);
}

TEST_CASE("routine 54 asks for the ending's save and waits for it to close") {
  // script_interp.c:1833: gameClearSave, then scriptTickMainMenu until CURRENT_MENU is -1.
  StoryRoutineRig rig;
  dwe::session::StoryScenesContext& scenes = rig.scenes;
  REQUIRE(dwe::session::registerClearSaveRoutine(scenes));
  const auto started = scenes.routines.call(54);
  REQUIRE(started);
  REQUIRE(scenes.requests.screenRequests.size() == 1);
  CHECK(scenes.requests.screenRequests.front().screen == dwe::session::StoryScreen::ClearSave);
  CHECK(scenes.requests.screenRequests.front().waits);
}

TEST_CASE("the game pack's ending gives record 39 as the ending's species with three techniques") {
  // main_menu.c: awardMachinedramonData: species 0x73 and the animations 0x2E, 0x30 and 0x32,
  // its moves[0], [2] and [4] (utils2.c: entityGetTechFromAnim).
  const auto rules = gamePackSceneRules();
  REQUIRE(rules.ending.has_value());
  CHECK(rules.ending->slot == 39);
  CHECK(rules.ending->species == "muge");
  CHECK(rules.ending->techniques ==
        std::vector<std::string>{"megaton_punch", "thunder_justice", "all_range_beam"});
}

TEST_CASE("the game pack's shop job joins from a tally of 3072 and pays better from 1792") {
  // Script 49, section 0x52: after 20 customers (variable 123) it pays by variable 243, the high
  // byte routine 56 writes: up to 6 the lowest pay, up to 11 the better one, from 12 the join.
  const auto rules = gamePackSceneRules();
  REQUIRE(rules.shopJob.has_value());
  const dwe::session::ShopJobRules& job = *rules.shopJob;
  CHECK(job.map == "gcan11");
  CHECK(job.customersVariable == 123);
  CHECK(job.customers == 20);
  CHECK(job.tallyFrom(job.betterPayFrom) == 1792);
  CHECK(job.tallyFrom(job.joinsFrom) == 3072);
}

TEST_CASE("routines 45 and 46 fade to white and back over the frames variable 254 holds") {
  StoryRoutineRig rig;
  dwe::session::StoryAdapter& state = rig.state;
  dwe::session::StoryScenesContext& scenes = rig.scenes;
  scenes.rules.operandVariable = 254;
  REQUIRE(dwe::session::registerWhiteFadeRoutines(scenes));
  // ogre03's script 48: set_pstat(254, 40), call_routine(45) ... call_routine(46).
  REQUIRE(state.state().setVariable(254, 40));
  const auto out = scenes.routines.call(45);
  REQUIRE(out);
  CHECK(std::holds_alternative<dwe::game::story::RoutineGoesOn>(*out));
  REQUIRE(state.state().setVariable(254, 20));
  const auto in = scenes.routines.call(46);
  REQUIRE(in);
  CHECK(std::holds_alternative<dwe::game::story::RoutineGoesOn>(*in));
  const auto taken = takeAll(scenes);
  REQUIRE(taken.size() == 2);
  CHECK(std::get<WhiteFadeStarted>(taken[0]).toWhite);
  CHECK(std::get<WhiteFadeStarted>(taken[0]).frames == 40);
  CHECK_FALSE(std::get<WhiteFadeStarted>(taken[1]).toWhite);
  CHECK(std::get<WhiteFadeStarted>(taken[1]).frames == 20);
}

TEST_CASE(
    "routine 28 puts the mood of variable 248 over the character of 247, and 5 takes it away") {
  StoryRoutineRig rig;
  dwe::session::StoryAdapter& state = rig.state;
  dwe::session::StoryScenesContext& scenes = rig.scenes;
  REQUIRE(dwe::session::registerMoodBubbleRoutine(scenes));
  // Script 199 (the canyon shop): set_pstat(247, 6), set_pstat(248, 3), call_routine(28); 248 = 5
  // before the next question takes it away.
  REQUIRE(state.state().setVariable(247, 6));
  REQUIRE(state.state().setVariable(248, 3));
  const auto shown = scenes.routines.call(28);
  REQUIRE(shown);
  CHECK(std::holds_alternative<dwe::game::story::RoutineGoesOn>(*shown));
  REQUIRE(state.state().setVariable(248, 5));
  REQUIRE(scenes.routines.call(28));
  const auto taken = takeAll(scenes);
  REQUIRE(taken.size() == 2);
  CHECK(std::get<MoodBubbleShown>(taken[0]).character == 6);
  CHECK(std::get<MoodBubbleShown>(taken[0]).mood == 3);
  CHECK(std::get<MoodBubbleShown>(taken[1]).character == 6);
  CHECK_FALSE(std::get<MoodBubbleShown>(taken[1]).mood.has_value());
}

TEST_CASE("routine 40 starts the final boss's charge on character 5 and goes on") {
  // script_interp.c:1856: EAB_startBuildup(ENTITY_TABLE[scriptIdToEntityId(5)]); mgen99's script
  // calls it right after set_digimon(115, slot 0).
  dwe::session::StoryScenesContext scenes{dwe::session::StoryScenesDesc{}};
  REQUIRE(dwe::session::registerBossBuildupRoutine(scenes));
  const auto started = scenes.routines.call(40);
  REQUIRE(started);
  CHECK(std::holds_alternative<dwe::game::story::RoutineGoesOn>(*started));
  const auto taken = takeAll(scenes);
  REQUIRE(taken.size() == 1);
  CHECK(std::get<dwe::session::BossBuildupStarted>(taken[0]).character == 5);
}

TEST_CASE("routines 30, 31 and 56 keep the shop's tally the story's pages show as {shopvar}") {
  // script_interp.c:1787-1797: 0x1e clears SHOP_VARIABLE, 0x1f adds pstat 243 * 256 + pstat 244,
  // 0x38 writes it back into them; the canyon shop's job (script 199) adds 40 and then 3 * 256
  // + 32.
  StoryRoutineRig rig;
  dwe::session::StoryAdapter& state = rig.state;
  dwe::session::StoryScenesContext& scenes = rig.scenes;
  scenes.rules.tallyHighVariable = 243;
  scenes.rules.tallyLowVariable = 244;
  REQUIRE(dwe::session::registerShopTallyRoutines(scenes));
  state.setShopTally(77);
  REQUIRE(scenes.routines.call(30));
  CHECK(state.shopTally() == 0);
  REQUIRE(state.state().setVariable(243, 0));
  REQUIRE(state.state().setVariable(244, 40));
  REQUIRE(scenes.routines.call(31));
  REQUIRE(state.state().setVariable(243, 3));
  REQUIRE(state.state().setVariable(244, 32));
  REQUIRE(scenes.routines.call(31));
  CHECK(state.shopTally() == 840);
  REQUIRE(scenes.routines.call(56));
  CHECK(state.state().variable(243).value_or(-1) == 3);
  CHECK(state.state().variable(244).value_or(-1) == 72);
}

TEST_CASE("routine 270 asks for the moment of the ledge its operand names") {
  using dwe::session::LedgeMoment;
  using dwe::session::LedgeMoves;
  StoryRoutineRig rig;
  rig.scenes.rules.operandVariable = 254;
  REQUIRE(dwe::session::registerLedgeFallRoutine(rig.scenes));
  for (const std::int32_t moment : {1, 2, 3, 4, 0, 5}) {
    REQUIRE(rig.state.state().setVariable(254, moment));
    const auto called =
        rig.scenes.routines.call(static_cast<std::int32_t>(dwe::session::LedgeFallRoutine));
    REQUIRE(called);
    CHECK(std::holds_alternative<dwe::game::story::RoutineGoesOn>(*called));
  }
  const auto taken = takeAll(rig.scenes);
  REQUIRE(taken.size() == 4);
  CHECK(std::get<LedgeMoves>(taken[0]).moment == LedgeMoment::Tremble);
  CHECK(std::get<LedgeMoves>(taken[1]).moment == LedgeMoment::Break);
  CHECK(std::get<LedgeMoves>(taken[1]).seconds == 0.0F);
  CHECK(std::get<LedgeMoves>(taken[2]).moment == LedgeMoment::Land);
  CHECK(std::get<LedgeMoves>(taken[2]).seconds > 0.0F);
  CHECK(std::get<LedgeMoves>(taken[3]).moment == LedgeMoment::LandAlone);
}
