#include <GameSession.hpp>
#include <SaveMigration.hpp>
#include <StoryAdapter.hpp>
#include <StorySaveSection.hpp>
#include <StoryScenes.hpp>
#include <StoryStateYaml.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "StoryAdapterFixture.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

using dwe::session::FirstRaisedTrigger;
using dwe::session::SessionSystem;
using dwe::session::StoryAdapter;
using dwe::session::testing::digimonYamlRow;
using dwe::session::testing::TestPacks;
using namespace dwe::session::testing::story;
using dwe::session::StorySaveName;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGameWith;

namespace {

constexpr std::int32_t PlayedTrigger = 300;

} // namespace

TEST_CASE(
    "a new game's story sets what data/new_game_story and its skipped opening set, and raises the first partner") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto [session, story] = storySession(packs);
  CHECK(isSet(*story, NewGameTrigger));
  for (const std::int32_t opening : {54, 55, 75}) {
    CHECK(isSet(*story, opening));
  }
  // main.c: main raises the partner the game starts with, and no other.
  CHECK(isSet(*story, FirstRaisedTrigger + FirstPartnerNumber));
  CHECK_FALSE(isSet(*story, FirstRaisedTrigger + OtherPartnerNumber));
  CHECK(story->state().triggersSet() == 5);
}

TEST_CASE("without data/new_game_story a new game's story has only the first partner raised") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable}};
  const auto [session, story] = storySession(packs);
  CHECK(story->state().triggersSet() == 1);
  CHECK(isSet(*story, FirstRaisedTrigger + FirstPartnerNumber));
}

TEST_CASE("a new game raises a first partner numbered past the raised triggers") {
  // A randomized starter can be any partner species, as one the original never raises (101).
  constexpr std::int32_t PastTriggers = 101;
  const std::string table = "digimon:\n" + digimonYamlRow("agum", PastTriggers, 3);
  const TestPacks packs{{"data/digimon.yaml", table}};
  const auto [session, story] = storySession(packs);
  CHECK(story->record().raised(PastTriggers));
  CHECK(story->record().raisedSpecies() == std::set<std::int32_t>{PastTriggers});
  CHECK(story->state().triggersSet() == 0);
  REQUIRE(story->startNewGame(*session).has_value());
  CHECK(story->record().raised(PastTriggers));
}

TEST_CASE("the player page counts the medals the story's triggers hold") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable}};
  const auto [session, story] = storySession(packs);
  CHECK(story->record().medalCount() == 0);
  using dwe::session::FirstMedalTrigger;
  using dwe::session::MedalCount;
  REQUIRE(story->state().setTrigger(FirstMedalTrigger, true).has_value());
  REQUIRE(story->state().setTrigger(FirstMedalTrigger + MedalCount - 1, true).has_value());
  // script_common.c: hasMedal; renderPlayerInfoView counts medals 0 to 17 only.
  REQUIRE(story->state().setTrigger(FirstMedalTrigger + MedalCount, true).has_value());
  CHECK(story->record().medalCount() == 2);
}

TEST_CASE("the player page shows the medals and the item boxes the story's triggers hold") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable}};
  const auto [session, story] = storySession(packs);
  using dwe::session::FirstMedalTrigger;
  using dwe::session::FirstPlayerItemTrigger;
  // script_common.c: hasMedal is trigger 0x16c + medal.
  REQUIRE(story->state().setTrigger(FirstMedalTrigger + 3, true).has_value());
  CHECK(story->record().hasMedal(3));
  CHECK_FALSE(story->record().hasMedal(2));
  CHECK_FALSE(story->record().hasMedal(-1));
  // renderPlayerInfoView: the item boxes are triggers 45 (the old rod) to 48.
  CHECK(FirstPlayerItemTrigger == 45);
  REQUIRE(story->state().setTrigger(FirstPlayerItemTrigger + 1, true).has_value());
  CHECK(story->record().hasPlayerItem(1));
  CHECK_FALSE(story->record().hasPlayerItem(0));
  CHECK_FALSE(story->record().hasPlayerItem(4));
}

TEST_CASE("the story is saved in its section and loaded back") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto saved = storySession(packs);
  REQUIRE(saved.story->state().setTrigger(PlayedTrigger, true).has_value());
  auto file = saved.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  REQUIRE(file->sections.contains(std::string{StorySaveName}));
  CHECK(file->sections.at(std::string{StorySaveName}).version ==
        dwe::game::story::StoryStateVersion);

  const auto loaded = storySession(packs);
  CHECK_FALSE(isSet(*loaded.story, PlayedTrigger));
  const auto read = loaded.session->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded.story->state() == saved.story->state());
}

TEST_CASE("a save neither keeps nor brings back the triggers of a story fight") {
  constexpr std::int32_t FixedFightTrigger = 1;
  constexpr std::int32_t TamerlessTrigger = 2;
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto unaware = storySession(packs);
  REQUIRE(unaware.story->state().setTrigger(FixedFightTrigger, true).has_value());
  REQUIRE(unaware.story->state().setTrigger(TamerlessTrigger, true).has_value());
  REQUIRE(unaware.story->state().setTrigger(PlayedTrigger, true).has_value());
  auto stale = unaware.session->saves().saveFile();
  REQUIRE_MESSAGE(stale.has_value(), errorOf(stale));

  const auto loaded = storySession(packs);
  loaded.story->saves().setBattleTriggers({FixedFightTrigger, TamerlessTrigger});
  const auto read = loaded.session->saves().loadFile(*stale);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK_FALSE(isSet(*loaded.story, FixedFightTrigger));
  CHECK_FALSE(isSet(*loaded.story, TamerlessTrigger));
  CHECK(isSet(*loaded.story, PlayedTrigger));

  auto adapter =
      std::make_unique<StoryAdapter>(dwe::session::StoryAdapterDesc{.files = &packs.files()});
  StoryAdapter* story = adapter.get();
  std::vector<std::unique_ptr<SessionSystem>> systems;
  systems.push_back(std::move(adapter));
  systems.push_back(
      std::make_unique<dwe::session::StoryScenes>(dwe::session::StoryScenesDesc{.story = story}));
  const auto fighting = newGameWith(packs, std::move(systems));
  REQUIRE(story->state().setTrigger(FixedFightTrigger, true).has_value());
  REQUIRE(story->state().setTrigger(PlayedTrigger, true).has_value());
  auto midFight = fighting->saves().saveFile();
  REQUIRE_MESSAGE(midFight.has_value(), errorOf(midFight));
  CHECK(isSet(*story, FixedFightTrigger));
  const auto reloaded = storySession(packs);
  const auto again = reloaded.session->saves().loadFile(*midFight);
  REQUIRE_MESSAGE(again.has_value(), errorOf(again));
  CHECK_FALSE(isSet(*reloaded.story, FixedFightTrigger));
  CHECK(isSet(*reloaded.story, PlayedTrigger));
}

TEST_CASE("a save made before the story section loads, with the story as a new game leaves it") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto saved = storySession(packs);
  auto file = saved.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  file->sections.erase(std::string{StorySaveName});

  const auto loaded = storySession(packs);
  REQUIRE(loaded.story->state().setTrigger(PlayedTrigger, true).has_value());
  const auto read = loaded.session->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  // What the new game sets, and nothing the loaded session had played; which partner came first is
  // not saved.
  CHECK(isSet(*loaded.story, NewGameTrigger));
  CHECK(isSet(*loaded.story, 55));
  CHECK_FALSE(isSet(*loaded.story, PlayedTrigger));
  CHECK_FALSE(isSet(*loaded.story, FirstRaisedTrigger + FirstPartnerNumber));
  // The rest of the save loads as it was.
  CHECK(loaded.session->partner().state() == saved.session->partner().state());
}

TEST_CASE("a story section saved at version 1 still loads") {
  const TestPacks packs{{"data/digimon.yaml", digimonTable},
                        {"data/new_game_story.yaml", newGameStory}};
  const auto saved = storySession(packs);
  REQUIRE(saved.story->state().setTrigger(PlayedTrigger, true).has_value());
  REQUIRE(saved.story->state().setVariable(20, 9).has_value());
  auto file = saved.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  auto& section = file->sections.at(std::string{StorySaveName});
  // What a version 1 save holds: the 100 trigger bytes and the 35 variables, nothing else.
  section.version = 1;
  section.state = dwe::game::save::withoutKey(section.state, "extra_variables");

  const auto loaded = storySession(packs);
  const auto read = loaded.session->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(isSet(*loaded.story, PlayedTrigger));
  CHECK(loaded.story->state().variable(20).value() == 9);
}

TEST_CASE("a confirm cell pressed between frames is asked for at the next frame") {
  // tamer.c: checkMapInteraction reads the press once a frame; the field reads it on any tick.
  dwe::session::FrameCells cells;
  const std::vector<std::int32_t> step{51};
  const std::vector<std::int32_t> pressed{81};
  CHECK(cells.take(pressed, 81, false).empty());
  CHECK(cells.take({}, std::nullopt, false).empty());
  CHECK(cells.take({}, std::nullopt, true) == std::vector<std::int32_t>{81});
  // Asked once: the next frame has it no more.
  CHECK(cells.take({}, std::nullopt, true).empty());
  // A step cell asks on the frame's own tick only, and a press on the frame tick is not doubled.
  CHECK(cells.take(step, std::nullopt, false).empty());
  CHECK(cells.take({}, std::nullopt, true).empty());
  CHECK(cells.take(pressed, 81, true) == std::vector<std::int32_t>{81});
  // A new map forgets a press its frame did not reach.
  CHECK(cells.take(pressed, 81, false).empty());
  cells.clear();
  CHECK(cells.take({}, std::nullopt, true).empty());
}
