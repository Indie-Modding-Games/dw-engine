#include <CollectionRecord.hpp>
#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <MedalsAdapter.hpp>
#include <SaveStorage.hpp>
#include <StoryAdapter.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DigimonRows.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

namespace {

namespace session = dwe::session;
using session::CollectionRecord;
using session::MedalsAdapter;
using session::StoryAdapter;
using session::testing::errorOf;
using session::testing::TestPacks;

const std::string collectionsDigimonTable =
    "digimon:\n" + session::testing::digimonYamlRow("agum", 3, 3, "X");

// A base medal as dwx extracts it and one the pack adds without an index, with its award list.
constexpr std::string_view MedalTable = R"(medals:
- id: "first_cup"
  index: 0
  name: "First Cup"
  description: ["One", "", ""]
- id: "veteran"
  name: "Veteran"
  description: ["Reach tamer level 2", "", ""]
  picture: "texture/test/veteran"
  award:
  - kind: tamer_level
    at_least: 2
)";

struct Collected {
  std::unique_ptr<session::GameSession> game;
  StoryAdapter* story = nullptr;
  CollectionRecord* record = nullptr;
  MedalsAdapter* medals = nullptr;
};

Collected collected(const TestPacks& packs, bool withRecord = true) {
  auto story = std::make_unique<StoryAdapter>(session::StoryAdapterDesc{.files = &packs.files()});
  auto record = withRecord ? std::make_unique<CollectionRecord>() : nullptr;
  auto medals = std::make_unique<MedalsAdapter>(session::MedalsAdapterDesc{
      .story = story.get(), .files = &packs.files(), .record = record.get()});
  Collected made{
      .game = nullptr, .story = story.get(), .record = record.get(), .medals = medals.get()};
  std::vector<std::unique_ptr<session::SessionSystem>> systems;
  systems.push_back(std::move(story));
  if (record) {
    systems.push_back(std::move(record));
  }
  systems.push_back(std::move(medals));
  made.game = session::testing::newGameWith(packs, std::move(systems));
  return made;
}

// The table's medal with this id (the game pack adds its own medals next to the test's).
const dwe::assets::MedalEntry& medalOf(const Collected& made, std::string_view id) {
  REQUIRE(made.medals->table().has_value());
  const auto& medals = made.medals->table()->medals;
  const auto found = std::ranges::find(medals, id, &dwe::assets::MedalEntry::id);
  REQUIRE(found != medals.end());
  return *found;
}

} // namespace

TEST_CASE("a pack's medal is given by its award list and kept by id") {
  const TestPacks packs{{"data/digimon.yaml", collectionsDigimonTable},
                        {"data/medals.yaml", MedalTable}};
  const auto made = collected(packs);
  REQUIRE(made.medals->table().has_value());
  const auto& veteran = medalOf(made, "veteran");
  CHECK(veteran.added);
  CHECK(veteran.picture == "texture/test/veteran");
  made.medals->check(*made.game);
  CHECK_FALSE(made.record->holdsMedal("veteran"));
  CHECK_FALSE(made.medals->awardPending());

  made.game->progress().setTamerLevel(2);
  made.medals->check(*made.game);
  CHECK(made.record->holdsMedal("veteran"));
  CHECK(made.medals->holds(veteran));
  CHECK(made.medals->awardPending());
  CHECK(made.medals->heldCount() == 1);
  // The base medals stay story triggers: the pack's medal takes none.
  CHECK_FALSE(
      made.story->state().trigger(session::FirstMedalTrigger + veteran.index).value_or(false));
}

TEST_CASE("a medal of a game option is never given while the option is off") {
  constexpr std::string_view OptionTable = R"(medals:
- id: "veteran"
  name: "Veteran"
  description: ["Reach tamer level 2", "", ""]
  option: poop_cleanup
  award:
  - kind: tamer_level
    at_least: 2
)";
  const TestPacks packs{{"data/digimon.yaml", collectionsDigimonTable},
                        {"data/medals.yaml", OptionTable}};
  const auto made = collected(packs);
  REQUIRE(made.medals->table().has_value());
  CHECK(medalOf(made, "veteran").option == "poop_cleanup");
  session::MedalOptions off;
  off.off.emplace("poop_cleanup");
  made.medals->setOptions(off);
  made.game->progress().setTamerLevel(2);
  made.medals->check(*made.game);
  CHECK_FALSE(made.record->holdsMedal("veteran"));
  CHECK_FALSE(made.medals->awardPending());

  made.medals->setOptions({});
  made.medals->check(*made.game);
  CHECK(made.record->holdsMedal("veteran"));
}

TEST_CASE("the collections record travels in the save and an older save loads empty") {
  const TestPacks packs{{"data/digimon.yaml", collectionsDigimonTable},
                        {"data/medals.yaml", MedalTable}};
  const auto saved = collected(packs);
  saved.record->giveMedal("veteran");
  saved.record->markCupWon("test_pack:fire_cup");
  auto file = saved.game->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));

  const auto loaded = collected(packs);
  const auto read = loaded.game->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded.record->holdsMedal("veteran"));
  CHECK(loaded.record->cupWon("test_pack:fire_cup"));
  CHECK_FALSE(loaded.record->cupWon("grade_d"));

  const auto older = collected(packs, false);
  auto olderFile = older.game->saves().saveFile();
  REQUIRE_MESSAGE(olderFile.has_value(), errorOf(olderFile));
  const auto reloaded = collected(packs);
  reloaded.record->giveMedal("veteran");
  const auto readOlder = reloaded.game->saves().loadFile(*olderFile);
  REQUIRE_MESSAGE(readOlder.has_value(), errorOf(readOlder));
  CHECK(reloaded.record->medalCount() == 0);
}

namespace {

constexpr std::string_view TieredTable = R"(medals:
- id: "climber"
  name: "Climber"
  description: ["", "", ""]
  picture: "texture/test/climber"
  award:
  - kind: tamer_level
    at_least: 2
  tiers:
  - {id: bronze, at: 2, tint: "#c08040"}
  - {id: silver, at: 3, tint: "#d0d8e0"}
  - {id: gold, at: 5}
)";

} // namespace

TEST_CASE("a medal's tiers climb with its count, one notice per climb, kept in the save") {
  const TestPacks packs{{"data/digimon.yaml", collectionsDigimonTable},
                        {"data/medals.yaml", TieredTable}};
  const auto made = collected(packs);
  made.medals->check(*made.game);
  CHECK(made.record->tierOf("climber") == 0);
  CHECK_FALSE(made.medals->takeTierNotice().has_value());

  made.game->progress().setTamerLevel(3);
  made.medals->check(*made.game);
  CHECK(made.record->tierOf("climber") == 2);
  const auto notice = made.medals->takeTierNotice();
  REQUIRE(notice.has_value());
  CHECK(notice->medal == "Climber");
  CHECK(notice->tier == "silver");
  CHECK_FALSE(made.medals->takeTierNotice().has_value());
  made.medals->check(*made.game);
  CHECK_FALSE(made.medals->takeTierNotice().has_value());

  const session::MedalGoals goals = made.medals->goalsOf(*made.game, 0);
  REQUIRE(goals.tiers.size() == 3);
  CHECK(goals.tiers[2].count == 3);
  CHECK(goals.tiers[2].at == 5);
  CHECK(goals.tint == "#d0d8e0");

  auto file = made.game->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  const auto loaded = collected(packs);
  REQUIRE(loaded.game->saves().loadFile(*file).has_value());
  CHECK(loaded.record->tierOf("climber") == 2);

  auto older = *file;
  auto& state = older.sections.at(std::string{CollectionRecord::SaveName}).state;
  dwe::core::YamlNode before = dwe::core::YamlNode::mapping();
  before.set("medals", *state.find("medals"));
  before.set("cups_won", *state.find("cups_won"));
  state = std::move(before);
  const auto reloaded = collected(packs);
  REQUIRE(reloaded.game->saves().loadFile(older).has_value());
  CHECK(reloaded.record->tierOf("climber") == 0);
}
