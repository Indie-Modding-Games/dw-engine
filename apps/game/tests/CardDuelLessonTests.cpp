#include <CardDuelLoader.hpp>
#include <CardLesson.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "GamePackUi.hpp"
#include "SettingValues.hpp"
#include "card_duel/CardDuelPresenter.hpp"
#include "card_duel/CardDuelScreen.hpp"
#include "card_duel/CardDuelTable.hpp"
#include "core/settings/UserConfig.hpp"
#include "packages/game/card_duel/tests/support/CardPackFixture.hpp"

namespace dwe::app {
namespace {

namespace duel = game::card_duel;
using duel::LessonAct;

constexpr duel::CardId Creature = 0;
constexpr duel::CardId Evolution = 1;
constexpr duel::CardId Charged = 5;
constexpr duel::CardId Option = duel::test::FixtureFirstOption;

duel::CardDuelData lessonData() {
  auto cards = duel::parseDuelCards(duel::test::fixtureCardsYaml());
  auto decks = duel::parseDuelDecks(duel::test::fixtureDecksYaml(2));
  auto ai = duel::parseDuelAiLists(duel::test::fixtureAiYaml());
  REQUIRE(cards);
  REQUIRE(decks);
  REQUIRE(ai);
  return {std::move(*cards), std::move(*decks), std::move(*ai)};
}

duel::CardLesson lessonOf(std::vector<duel::LessonStep> steps) {
  duel::CardLesson lesson{};
  lesson.seed = 1;
  lesson.skill = 2;
  lesson.teacher = 1;
  lesson.ending = "done";
  lesson.playerDeck.assign(duel::DeckSize, Creature);
  std::ranges::copy(std::vector<duel::CardId>{Creature, Charged, Evolution, Option},
                    lesson.playerDeck.begin());
  lesson.teacherDeck.assign(duel::DeckSize, Creature);
  lesson.steps = std::move(steps);
  return lesson;
}

std::vector<duel::LessonStep> firstTurn() {
  return {{.line = "goal", .zone = "gems"},
          {.line = "place", .act = LessonAct::Place, .card = Creature},
          {.line = "charge", .act = LessonAct::Charge, .card = Charged},
          {.line = "evolve", .act = LessonAct::Evolve, .card = Evolution},
          {.line = "attack", .turn = 2, .act = LessonAct::Attack, .attack = 0},
          {.line = "free", .turn = 3}};
}

struct Taught {
  explicit Taught(const duel::CardLesson& lesson) {
    const auto setup = duel::lessonMatch(lesson, data);
    REQUIRE(setup);
    REQUIRE(table.start(data, *setup, &lesson));
    turnPages();
  }

  void turnPages() {
    while (table.play().pages().first() != nullptr) {
      table.act("confirm");
    }
  }
  void act(std::string_view action) {
    table.act(action);
    turnPages();
  }
  [[nodiscard]] std::string line() const {
    const auto* told = table.lesson()->told();
    return told == nullptr ? "" : told->line;
  }
  [[nodiscard]] std::size_t moves() const { return table.play().match()->duel().moves().size(); }

  duel::CardDuelData data = lessonData();
  CardDuelTable table;
};

TEST_CASE("a lesson says its lines in order and only takes the move it asks for") {
  Taught taught{lessonOf(firstTurn())};
  CHECK(taught.line() == "goal");
  taught.act("card:0");
  taught.act("menu");
  CHECK(taught.moves() == 0);
  CHECK_FALSE(taught.table.over().panel.isOpen());
  taught.act("confirm");
  CHECK(taught.line() == "place");
  CHECK(taught.moves() == 0);
  taught.act("right");
  taught.act("card:1");
  taught.act("charge");
  CHECK(taught.moves() == 0);
  taught.act("confirm");
  CHECK(taught.moves() > 0);
  CHECK(taught.line() == "charge");
  taught.act("confirm");
  CHECK(taught.line() == "charge");
  taught.act("charge");
  CHECK(taught.line() == "evolve");
  taught.act("card:2");
  CHECK(taught.line() == "attack");
  taught.act("attack:1");
  CHECK(taught.line() == "attack");
  taught.act("attack:0");
  CHECK(taught.line() != "attack");
}

TEST_CASE("a lesson's lines wait under the menu and How to play, and its settings follow") {
  Taught taught{lessonOf(firstTurn())};
  const CardDuelLook look;
  const auto settings = [&] { return cardDuelSettings(taught.table, look); };
  CHECK(test::textOf(settings(), "card_duel.lesson.line") == "goal");
  CHECK(test::textOf(settings(), "card_duel.lesson.do") == "read");
  CHECK(test::numberOf(settings(), "card_duel.lesson.step") == 1);
  CHECK(test::numberOf(settings(), "card_duel.lesson.steps") == 6);
  taught.table.guideReady(false);
  CHECK_FALSE(taught.table.over().guide);
  taught.act("cancel");
  CHECK(taught.table.over().menu.open);
  CHECK(test::textOf(settings(), "card_duel.lesson.line").empty());
  taught.act("entry:3");
  CHECK(taught.table.over().guide);
  CHECK(test::numberOf(settings(), "card_duel.guide") == 1);
  taught.act("cancel");
  CHECK_FALSE(taught.table.over().guide);
  CHECK(test::textOf(settings(), "card_duel.lesson.line") == "goal");
}

TEST_CASE("a lesson whose turn went by leaves its missed lines out and ends with the duel") {
  Taught taught{lessonOf({{.line = "place", .act = LessonAct::Place, .card = Option},
                          {.line = "late", .turn = 3},
                          {.line = "never", .turn = 999}})};
  CHECK(taught.line().empty());
  bool late = false;
  for (int guard = 0; guard < 2000 && taught.table.view() == CardDuelView::Duel; ++guard) {
    late = late || taught.line() == "late";
    CHECK(taught.line() != "place");
    if (taught.line() == "done") {
      break;
    }
    taught.table.act("confirm");
  }
  CHECK(late);
  CHECK(taught.line() == "done");
  taught.table.act("confirm");
  CHECK(taught.line().empty());
  CHECK(taught.table.view() == CardDuelView::Duel);
  taught.table.act("confirm");
  CHECK(taught.table.view() == CardDuelView::Closed);
}

TEST_CASE("a UI that does not draw How to play gets no entry for it in the menu") {
  Taught taught{lessonOf({})};
  taught.act("cancel");
  taught.act("up");
  CHECK(taught.table.over().menu.cursor == 2);
  taught.act("entry:3");
  CHECK_FALSE(taught.table.over().guide);
  taught.act("cancel");
  taught.table.guideReady(false);
  taught.act("cancel");
  taught.act("up");
  taught.act("up");
  CHECK(taught.table.over().menu.cursor == 3);
}

TEST_CASE("How to play alone closes with any action") {
  const duel::CardDuelData data = lessonData();
  CardDuelTable table;
  table.showGuide(data);
  CHECK(test::textOf(cardDuelSettings(table, {}), "card_duel.view") == "guide");
  CHECK(test::numberOf(cardDuelSettings(table, {}), "card_duel.guide") == 1);
  table.act("cancel");
  CHECK(table.view() == CardDuelView::Closed);
}

TEST_CASE("How to play opens by itself over the first duel only, in a run that keeps settings") {
  const test::GamePackUi pack{"en"};
  const duel::CardDuelData data = lessonData();
  duel::MatchSetup setup;
  setup.duel.sides = {duel::sideOf(*data.deck(0)), duel::sideOf(*data.deck(1))};
  CardDuelLook look;
  look.guide = {Creature, Evolution, Charged, Option};
  UserConfig config;
  CardDuelScreen screen{*pack.ui};
  screen.keepIn(&config);
  CHECK_FALSE(screen.guideDue());
  const auto file = std::filesystem::temp_directory_path() / "dwe_card_guide_settings.yaml";
  config.file = file;
  REQUIRE(screen.startDuel(data, setup, look));
  CHECK_FALSE(screen.table().over().guide);
  CHECK(screen.guideDue());
  screen.act(GuideReadyAction);
  CHECK(screen.table().over().guide);
  CHECK_FALSE(screen.guideDue());
  REQUIRE(screen.startDuel(data, setup, look));
  screen.act(GuideReadyAction);
  CHECK_FALSE(screen.table().over().guide);
  std::filesystem::remove(file);
}

} // namespace
} // namespace dwe::app
