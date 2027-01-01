#include <GameSession.hpp>
#include <MapVisits.hpp>
#include <Notebook.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryPackState.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "PackStoryRig.hpp"

using dwe::session::Notebook;
using dwe::session::NotebookDesc;
using dwe::session::NotebookGoal;
using dwe::session::NotebookState;
using dwe::session::testing::packStoryDigimon;
using dwe::session::testing::TestPacks;

namespace {

constexpr std::string_view Goals = R"(notebook: {owned_trigger: 90, texts: notes, map: art/map}
goals:
  - id: tower
    tallies:
      - {id: points, goal: 5, points: [{points: 2, triggers: [10, 11]}, {points: 1, triggers: [12]}]}
      - {id: homes, goal: 3, variable: 7}
    entries:
      - {id: guard, place: one, at: [0.5, 0.25], drawing: art/guard, done: [{trigger: 10}]}
      - {id: smith, place: two, at: [0, 0], drawing: art/smith, done: [{wide: 3, bit: 2}]}
      - {id: far, place: two, at: [0, 0], drawing: art/far, done: [{trigger: 13}], packs: [absent]}
  - id: woods
    renewed_maps: true
    entries:
      - {id: glade, place: glade, at: [0, 0], drawing: art/glade, done: [{visited: glade}]}
      - {id: herd, place: glade, at: [0, 0], drawing: art/herd, done: [{variable: 7, at_least: 2}]}
  - id: beyond
    packs: [absent]
    entries:
      - {id: gate, place: gate, at: [0, 0], drawing: art/gate, done: [{trigger: 14}]}
)";

constexpr std::string_view Additions = R"(notebook: {owned_trigger: 90, texts: notes, map: art/map}
goals:
  - id: woods
    additions: true
    entries: [{id: glade, place: glade, at: [0, 0], drawing: art/glade, done: [{trigger: 12}]}]
  - id: tower
    entries:
      - {id: cellar, additions: true, place: one, at: [0, 0], drawing: art/cellar, done: [{trigger: 11}]}
      - {id: guard, place: one, at: [0, 0], drawing: art/guard, done: [{trigger: 10}]}
)";

struct Rig {
  dwe::session::testing::PackStoryRig game;
  dwe::session::MapVisits* visits = nullptr;
  Notebook* notebook = nullptr;

  void tick() const { notebook->tick(*game.session, {}); }
  [[nodiscard]] const NotebookGoal& goal(std::size_t at) const {
    return notebook->table()->goals.at(at);
  }
  [[nodiscard]] std::int32_t level(std::size_t at, std::size_t entry) const {
    return notebook->log().mark(goal(at), goal(at).entries.at(entry)).level;
  }
};

Rig rigOf(const TestPacks& packs) {
  Rig rig;
  auto story = std::make_unique<dwe::session::StoryAdapter>(
      dwe::session::StoryAdapterDesc{.files = &packs.files()});
  auto packState = std::make_unique<dwe::session::StoryPackState>();
  auto visits = std::make_unique<dwe::session::MapVisits>();
  auto notebook = std::make_unique<Notebook>(NotebookDesc{.files = &packs.files(),
                                                          .story = story.get(),
                                                          .packState = packState.get(),
                                                          .visits = visits.get()});
  auto orders = std::make_unique<dwe::session::StoryGameOrders>(
      dwe::session::StoryGameOrdersDesc{.files = &packs.files(), .story = story.get()});
  orders->attachWorld(nullptr, notebook.get());
  rig.game.story = story.get();
  rig.game.packState = packState.get();
  rig.visits = visits.get();
  rig.notebook = notebook.get();
  std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
  systems.push_back(std::move(story));
  systems.push_back(std::move(packState));
  systems.push_back(std::move(visits));
  systems.push_back(std::move(notebook));
  systems.push_back(std::move(orders));
  rig.game.session = dwe::session::testing::newGameWith(packs, std::move(systems));
  return rig;
}

TestPacks packsWith(std::string_view goals) {
  return TestPacks{{"data/digimon.yaml", packStoryDigimon}, {"data/notebook.yaml", goals}};
}

} // namespace

TEST_CASE("without its table there is no notebook") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const Rig rig = rigOf(packs);
  CHECK(rig.notebook->state() == NotebookState::Off);
  runPackStory(rig.game, "assert(story.notebook_state() == 'off')\n"
                         "assert(story.notebook_hint() == nil)");
}

TEST_CASE("a sign names exactly one way to know that an entry is finished") {
  CHECK_FALSE(dwe::session::parseNotebook(
                  "notebook: {owned_trigger: 1, texts: t, map: m}\ngoals:\n"
                  "  - {id: a, entries: [{id: b, place: c, at: [0, 0], drawing: d,\n"
                  "     done: [{trigger: 1, variable: 2}]}]}\n")
                  .has_value());
}

TEST_CASE("a goal that a pack adds under its own name leaves the pack out of its texts") {
  const auto table = dwe::session::parseNotebook(
      "notebook: {owned_trigger: 1, texts: notes, map: m}\ngoals:\n"
      "  - {id: \"extra:hills\", entries: [{id: b, place: c, at: [0, 0], drawing: d,\n"
      "     done: [{trigger: 1}]}]}\n  - {id: tower, entries: []}\n");
  REQUIRE(table.has_value());
  CHECK(table->goals.at(0).texts == "notes.hills");
  CHECK(table->goals.at(1).texts == "notes.tower");
}

TEST_CASE("the goals and entries of packs that are not mounted are hidden") {
  const TestPacks packs = packsWith(Goals);
  const Rig rig = rigOf(packs);
  REQUIRE(rig.notebook->goals().size() == 2);
  CHECK(rig.goal(0).entries.size() == 2);
  rig.notebook->setOptions({.renewedMaps = false});
  CHECK(rig.notebook->goals().size() == 1);
}

TEST_CASE("a game that keeps the original's content gets it without the places closed there") {
  const TestPacks packs = packsWith(Additions);
  const Rig rig = rigOf(packs);
  CHECK(rig.notebook->goals().size() == 2);
  rig.notebook->setOptions({.additions = false});
  CHECK(rig.notebook->state() == NotebookState::Waiting);
  REQUIRE(rig.notebook->goals().size() == 1);
  CHECK(rig.goal(0).entries.size() == 1);
  rig.notebook->setOptions({});
  CHECK(rig.notebook->goals().size() == 2);
}

TEST_CASE("the story hands it over and each talk tells the next hint once") {
  const TestPacks packs = packsWith(Goals);
  const Rig rig = rigOf(packs);
  runPackStory(rig.game, R"(
    assert(story.notebook_state() == 'waiting')
    story.give_notebook()
    assert(story.notebook_state() == 'owned')
    assert(story.notebook_hint() == 'notes.tower.guard.say_1')
    assert(story.notebook_hint() == 'notes.tower.guard.say_1')
    assert(story.tell_notebook_hint() == 'notes.tower.guard.say_1')
    assert(story.tell_notebook_hint() == 'notes.tower.guard.say_2')
    assert(story.tell_notebook_hint() == 'notes.tower.guard.say_3')
    assert(story.tell_notebook_hint() == 'notes.tower.smith.say_1'))");
  CHECK(rig.level(0, 0) == 3);
  CHECK(rig.level(0, 1) == 1);
}

TEST_CASE("the open goal's hints come first, then the other goals'") {
  const TestPacks packs = packsWith(Goals);
  const Rig rig = rigOf(packs);
  rig.notebook->log().openAt("woods");
  CHECK(rig.notebook->tellHint() == "notes.woods.glade.say_1");
  for (int told = 0; told < 5; ++told) {
    CHECK(rig.notebook->tellHint());
  }
  CHECK(rig.notebook->tellHint() == "notes.tower.guard.say_1");
  CHECK(rig.notebook->goal()->id == "tower");
  for (int told = 0; told < 5; ++told) {
    CHECK(rig.notebook->tellHint());
  }
  CHECK_FALSE(rig.notebook->tellHint());
}

TEST_CASE("with the hints off only what the player does is written down") {
  const TestPacks packs = packsWith(Goals);
  const Rig rig = rigOf(packs);
  rig.notebook->setOptions({.hints = false});
  CHECK_FALSE(rig.notebook->tellHint());
  REQUIRE(rig.game.story->state().setTrigger(10, true));
  rig.tick();
  CHECK(rig.level(0, 0) == 4);
  CHECK(rig.level(0, 1) == 0);
}

TEST_CASE("what is finished counts before the notebook arrives and never goes back") {
  const TestPacks packs = packsWith(Goals);
  const Rig rig = rigOf(packs);
  auto& story = rig.game.story->state();
  REQUIRE(story.setTrigger(10, true));
  REQUIRE(rig.game.packState->setWide(3, 4));
  REQUIRE(story.setVariable(7, 2));
  rig.visits->visit("glade");
  rig.tick();
  CHECK(rig.level(0, 0) == 4);
  CHECK(rig.level(0, 1) == 4);
  CHECK(rig.level(1, 0) == 4);
  CHECK(rig.level(1, 1) == 4);
  CHECK_FALSE(rig.notebook->hint());
  CHECK(rig.notebook->finished(rig.goal(0)));
  REQUIRE(story.setTrigger(10, false));
  rig.tick();
  CHECK(rig.level(0, 0) == 4);
}

TEST_CASE("an entry that the story can take back opens again at its last hint") {
  const TestPacks packs = packsWith(R"(notebook: {owned_trigger: 90, texts: notes, map: art/map}
goals:
  - id: tower
    entries:
      - {id: guard, place: one, at: [0, 0], drawing: art/guard, lost: true, done: [{trigger: 10}]}
)");
  const Rig rig = rigOf(packs);
  auto& story = rig.game.story->state();
  REQUIRE(story.setTrigger(10, true));
  rig.tick();
  CHECK(rig.notebook->finished(rig.goal(0)));
  REQUIRE(story.setTrigger(10, false));
  rig.tick();
  CHECK(rig.level(0, 0) == 3);
  CHECK_FALSE(rig.notebook->finished(rig.goal(0)));
  REQUIRE(story.setTrigger(10, true));
  rig.tick();
  CHECK(rig.level(0, 0) == 4);
}

TEST_CASE("the tallies count a variable or the points of the triggers set") {
  const TestPacks packs = packsWith(Goals);
  const Rig rig = rigOf(packs);
  auto& story = rig.game.story->state();
  REQUIRE(story.setTrigger(11, true));
  REQUIRE(story.setTrigger(12, true));
  REQUIRE(story.setVariable(7, 1));
  CHECK(rig.notebook->count(rig.goal(0).tallies.at(0)) == 3);
  CHECK(rig.notebook->count(rig.goal(0).tallies.at(1)) == 1);
}

TEST_CASE("a goal with a sign of its own takes more than its entries, and its counts say what") {
  constexpr std::string_view Own = R"(notebook: {owned_trigger: 90, texts: notes, map: art/map}
goals:
  - id: gate
    done: [{trigger: 20}]
    tallies:
      - {id: neighbour, goal: 1, points: [{points: 1, triggers: [15]}]}
      - {id: grown, goal: 1, partner_not: [agum]}
      - {id: other, goal: 1, partner_not: [beta]}
    entries:
      - {id: guard, place: one, at: [0, 0], drawing: art/guard, done: [{trigger: 10}]}
)";
  const TestPacks packs = packsWith(Own);
  const Rig rig = rigOf(packs);
  auto& story = rig.game.story->state();
  const auto count = [&](std::size_t at) {
    return rig.notebook->count(rig.goal(0).tallies.at(at));
  };
  REQUIRE(rig.game.session->partner().state().species == "agum");
  REQUIRE(story.setTrigger(10, true));
  rig.tick();
  CHECK(rig.level(0, 0) == 4);
  CHECK_FALSE(rig.notebook->finished(rig.goal(0)));
  CHECK(count(0) == 0);
  CHECK(count(1) == 0);
  CHECK(count(2) == 1);
  REQUIRE(story.setTrigger(15, true));
  CHECK(count(0) == 1);
  CHECK_FALSE(rig.notebook->finished(rig.goal(0)));
  REQUIRE(story.setTrigger(20, true));
  CHECK(rig.notebook->finished(rig.goal(0)));
}

TEST_CASE("the notebook is saved, and a save from before it loads empty") {
  const TestPacks packs = packsWith(Goals);
  const Rig rig = rigOf(packs);
  REQUIRE(rig.notebook->give());
  rig.notebook->log().openAt("woods");
  rig.notebook->tellHint();
  rig.notebook->tellHint();
  rig.notebook->log().see(*rig.notebook->goal());
  rig.notebook->tellHint();
  auto file = savedFile(rig.game);

  const Rig loaded = rigOf(packs);
  REQUIRE(loaded.game.session->saves().loadFile(file));
  CHECK(loaded.notebook->state() == NotebookState::Owned);
  CHECK(loaded.notebook->goal()->id == "woods");
  const auto mark = loaded.notebook->log().mark(loaded.goal(1), loaded.goal(1).entries.at(0));
  CHECK(mark.level == 3);
  CHECK(mark.seen == 2);

  file.sections.erase("notebook");
  REQUIRE(loaded.game.session->saves().loadFile(file));
  CHECK(loaded.level(1, 0) == 0);
}

TEST_CASE("the notebook belongs to the world co-op players share") {
  const TestPacks packs = packsWith(Goals);
  const Rig rig = rigOf(packs);
  CHECK_FALSE(rig.game.story->coop().playerOwnTrigger(90));
}
