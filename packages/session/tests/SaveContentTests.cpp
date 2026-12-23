#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>
#include <NewGameInterview.hpp>
#include <Ruleset.hpp>
#include <RulesetPatches.hpp>
#include <SaveFile.hpp>
#include <SessionPackRecord.hpp>
#include <TableComposition.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "SessionRig.hpp"
#include "packages/engine/assets/tests/map_documents.hpp"
#include "session_fixture.hpp"
#include "story_lua_fixture.hpp"

using dwe::assets::AssetId;
using dwe::assets::VirtualFileSystem;
using dwe::game::save::SaveFile;
using dwe::session::GameSession;
using dwe::session::testing::errorOf;
using dwe::session::testing::session_rig::throughText;

namespace {

constexpr std::string_view BaseStory = R"lua(-- dwx lua 3: a module of the tests
local story <const> = story
return { script = 1, sections = { [1] = function()
  story.set_trigger(1)
  return story.ENDED
end } }
)lua";

constexpr std::string_view FarStory = R"lua(
return { script = 1, rewrites = { [1] = function()
  story.set_trigger(2)
  return story.ENDED
end } }
)lua";

constexpr std::string_view BaseQuiz = R"(axes: [[calm, loud]]
questions:
  - {id: base_q, prompt: base.q, answers: [{text: base.a, points: {calm: 1}}, {text: base.b, points: {loud: 1}}]}
results:
  - {id: calm, traits: [calm], partner: agum}
  - {id: loud, traits: [loud], partner: bota}
)";

constexpr std::string_view FarQuiz = R"(axes: [[calm, loud]]
questions:
  - {id: "far:q", prompt: far.q, answers: [{text: far.a, points: {calm: 2}}, {text: far.b, points: {loud: 2}}]}
results:
  - {id: calm, traits: [calm], partner: puni}
)";

constexpr std::string_view FarRules =
    "id: far\nname: Far\nversion: 1.0.0\nextends: original\nsections: []\n"
    "section_patches: [life]\ntable_patches: [moves]\n";

// The game pack over a stand-in base, and an expansion that changes one of everything.
class ExpansionPacks {
public:
  ExpansionPacks() {
    memory_.addFile("base/pack.yaml", dwe::test_support::StandInBaseManifest);
    for (const std::string_view role : dwe::session::testing::OriginalTables) {
      memory_.addFile(std::format("base/data/{}.yaml", role), std::format("{}: []\n", role));
    }
    memory_.addFile("base/data/moves.yaml", "moves:\n- {id: spark, index: 0, power: 10}\n");
    memory_.addFile("base/map/town/data.yaml", dwe::assets::testing::fixtureMap());
    memory_.addFile("base/map/town/background_day.png", "png");
    memory_.addFile("base/story/001.lua", BaseStory);
    memory_.addFile("base/data/new_game_interview.yaml", BaseQuiz);

    memory_.addFile("far/pack.yaml",
                    "id: far\nversion: 1.0.0\nlayer: mods\napi: \"1.x\"\nexpansion: true\n");
    memory_.addFile("far/data/moves.yaml", "moves:\n- {id: \"far:gust\", power: 30}\n");
    memory_.addFile("far/map/town/patch.yaml", "warps:\n- {exit: 0, target_exit: 7}\n");
    memory_.addFile("far/story/patches/town.lua", FarStory);
    memory_.addFile("far/data/new_game_interview.yaml", FarQuiz);
    memory_.addFile("far/rules/far/ruleset.yaml", FarRules);
    memory_.addFile("far/rules/far/section_patches/life.yaml", "lives: 5\n");
    memory_.addFile("far/rules/far/table_patches/moves.yaml", "moves:\n- {id: spark, power: 99}\n");
    memory_.addFile("far_species/pack.yaml",
                    "id: far_species\nversion: 1.0.0\nlayer: mods\napi: \"1.x\"\npriority: 1\n"
                    "dependencies:\n- {id: far, min_version: 1.0.0}\n");
    const std::array packs{
        dwe::test_support::enginePack(memory_, "base"),
        dwe::test_support::enginePack(disk_, DWE_GAME_PACK),
        dwe::assets::PackLocation{.fileSystem = &memory_, .root = "far"},
        dwe::assets::PackLocation{.fileSystem = &memory_, .root = "far_species"},
    };
    files_ = dwe::test_support::mountTestPacks(packs);
  }

  [[nodiscard]] const VirtualFileSystem& files() const { return *files_; }

private:
  dwe::assets::MemoryFileSystem memory_;
  dwe::assets::DiskFileSystem disk_;
  std::unique_ptr<VirtualFileSystem> files_;
};

std::unique_ptr<GameSession> gameOn(const VirtualFileSystem& files, std::string_view rules) {
  auto desc = dwe::session::testing::testSessionDesc(files);
  desc.species = dwe::session::testing::madeUpTable();
  desc.rulesetId = rules;
  return dwe::session::testing::startedSession(std::move(desc));
}

SaveFile saveOf(const VirtualFileSystem& files, std::string_view rules) {
  auto saved = gameOn(files, rules)->saves().saveFile();
  REQUIRE_MESSAGE(saved.has_value(), errorOf(saved));
  return throughText(*saved);
}

std::vector<std::string> packsOf(const SaveFile& file) {
  std::vector<std::string> ids;
  for (const auto& pack : dwe::session::savedPacksOf(file)) {
    ids.push_back(pack.id);
  }
  return ids;
}

// What one loaded save plays with.
struct Seen {
  std::vector<std::string> story;
  int exit = 0;
  std::vector<std::string> questions;
  std::string calmPartner;
  bool addedMove = false;
  std::string sparkPower;
  std::string ruleset;
  std::string lives;
  std::vector<std::string> savedAgain;

  bool operator==(const Seen&) const = default;
};

// Loads a save on the packs mounted for the whole run, as the game does.
Seen load(const VirtualFileSystem& mounted, const SaveFile& save) {
  const VirtualFileSystem files = mounted.without(dwe::session::packsUnknownTo(save, mounted));
  const auto session = gameOn(files, save.header.rulesetId);
  auto loaded = session->saves().loadFile(save);
  REQUIRE_MESSAGE(loaded.has_value(), errorOf(loaded));
  const dwe::ruleset::Ruleset& rules = session->rules().store().current();

  Seen seen;
  story_play::StoryPlay story{files};
  seen.story = story.play({.script = 1, .section = 1}, 1).events;
  const auto map = dwe::assets::loadMapDocument(files, "town");
  REQUIRE_MESSAGE(map.has_value(), errorOf(map));
  seen.exit = map->warp(0)->targetExit;
  const auto quiz = dwe::session::loadNewGameInterview(files);
  REQUIRE_MESSAGE(quiz.has_value(), errorOf(quiz));
  for (const auto& question : (*quiz)->questions) {
    seen.questions.push_back(question.id);
  }
  seen.calmPartner =
      interviewPartner(**quiz, std::vector<std::size_t>((*quiz)->questions.size(), 0));
  const auto table = dwe::ruleset::readRulesetTableText(files, rules, "moves");
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  const auto moves = dwe::core::parseYaml(table->text);
  REQUIRE(moves.has_value());
  for (const auto& move : moves->find("moves")->items()) {
    if (move.find("id")->text().contains("spark")) {
      seen.sparkPower = move.find("power")->text();
    }
    seen.addedMove = seen.addedMove || move.find("id")->text() == "far:gust";
  }
  seen.ruleset = rules.info().id;
  seen.lives = rules.section("life")->node.find("lives")->text();
  auto again = session->saves().saveFile();
  REQUIRE_MESSAGE(again.has_value(), errorOf(again));
  seen.savedAgain = packsOf(*again);
  return seen;
}

} // namespace

TEST_CASE("each save loaded in one run plays with the packs it was written with, and no other") {
  const ExpansionPacks packs;
  const std::vector<std::string> far{"far"};
  const SaveFile plain = saveOf(packs.files().without(far), "original");
  const SaveFile expanded = saveOf(packs.files(), "far");
  CHECK(packsOf(plain) == std::vector<std::string>{"base", "game"});
  CHECK(packsOf(expanded) == std::vector<std::string>{"base", "game", "far", "far_species"});

  const Seen first = load(packs.files(), plain);
  CHECK(first == Seen{.story = {"trigger 1 = 1"},
                      .exit = 2,
                      .questions = {"base_q"},
                      .calmPartner = "agum",
                      .addedMove = false,
                      .sparkPower = "10",
                      .ruleset = "original",
                      .lives = "3",
                      .savedAgain = {"base", "game"}});
  const Seen second = load(packs.files(), expanded);
  CHECK(second == Seen{.story = {"trigger 2 = 1"},
                       .exit = 7,
                       .questions = {"base_q", "far:q"},
                       .calmPartner = "puni",
                       .addedMove = true,
                       .sparkPower = "99",
                       .ruleset = "far",
                       .lives = "5",
                       .savedAgain = {"base", "game", "far", "far_species"}});
  CHECK(load(packs.files(), plain) == first);
}

TEST_CASE("a save from before the packs section plays without any expansion") {
  const ExpansionPacks packs;
  SaveFile older = saveOf(packs.files().without(std::vector<std::string>{"far"}), "original");
  older.sections.erase(std::string{dwe::session::PacksSectionName});
  CHECK(dwe::session::packsUnknownTo(older, packs.files()) ==
        std::vector<std::string>{"far", "far_species"});
}

TEST_CASE("a pack that comes with a mod of the save plays with it, listed or not") {
  const ExpansionPacks packs;
  const SaveFile before =
      saveOf(packs.files().without(std::vector<std::string>{"far_species"}), "far");
  CHECK(packsOf(before) == std::vector<std::string>{"base", "game", "far"});
  CHECK(dwe::session::packsUnknownTo(before, packs.files()).empty());
}

namespace {

// Packs of the mods layer by id, each with what goes after its first lines, over a stand-in base.
class ModStack {
public:
  explicit ModStack(const std::vector<std::pair<std::string, std::string>>& mods) {
    memory_.addFile("base/pack.yaml", dwe::test_support::StandInBaseManifest);
    std::vector packs{dwe::test_support::enginePack(memory_, "base")};
    for (const auto& [id, rest] : mods) {
      memory_.addFile(
          id + "/pack.yaml",
          std::format("id: {}\nversion: 1.0.0\nlayer: mods\napi: \"1.x\"\n{}", id, rest));
    }
    for (const auto& [id, rest] : mods) {
      packs.push_back({.fileSystem = &memory_, .root = id});
    }
    files_ = dwe::test_support::mountTestPacks(packs);
  }

  [[nodiscard]] const VirtualFileSystem& files() const { return *files_; }

private:
  dwe::assets::MemoryFileSystem memory_;
  std::unique_ptr<VirtualFileSystem> files_;
};

SaveFile savedWith(const std::vector<std::string>& ids) {
  std::string text;
  for (const std::string& id : ids) {
    text += std::format("- {{id: {}, version: 1.0.0}}\n", id);
  }
  auto packs = dwe::core::parseYaml(text);
  REQUIRE(packs.has_value());
  SaveFile file;
  file.sections[std::string{dwe::session::PacksSectionName}].state = std::move(*packs);
  return file;
}

std::string needs(std::string_view id) {
  return std::format("dependencies:\n- {{id: {}, min_version: 1.0.0}}\n", id);
}

} // namespace

TEST_CASE("only expansions and what depends on them leave a save that does not know them") {
  const ModStack stack{{{"far", "expansion: true\npriority: 5\n"},
                        {"far_tweak", needs("far")},
                        {"new_species", ""},
                        {"species_tweak", needs("new_species")}}};
  CHECK(dwe::session::packsUnknownTo(savedWith({"base"}), stack.files()) ==
        std::vector<std::string>{"far_tweak", "far"});
  CHECK(dwe::session::packsUnknownTo(savedWith({"base", "far"}), stack.files()).empty());
}

TEST_CASE("an expansion over another is its own; one a pack of the save needs stays") {
  const ModStack stack{
      {{"far", "expansion: true\n"}, {"farther", "expansion: true\n" + needs("far")}}};
  CHECK(dwe::session::packsUnknownTo(savedWith({"base", "far"}), stack.files()) ==
        std::vector<std::string>{"farther"});
  CHECK(dwe::session::packsUnknownTo(savedWith({"base", "farther"}), stack.files()).empty());
}

TEST_CASE("without expansions every save plays with every pack") {
  const ModStack alone{{}};
  CHECK(dwe::session::packsUnknownTo(savedWith({}), alone.files()).empty());
  const ModStack mods{{{"new_species", ""}, {"new_look", "expansion: false\n"}}};
  CHECK(dwe::session::packsUnknownTo(savedWith({"base"}), mods.files()).empty());
}
