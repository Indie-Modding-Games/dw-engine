// The live creatures of a duel's table, as far as the screen goes: when they open, what the UI is
// told and what reaches them. A stand-in takes the place of whoever draws them.

#include <CardDuelLoader.hpp>

#include <doctest/doctest.h>

#include <format>
#include <string>
#include <vector>

#include "GamePackUi.hpp"
#include "SettingValues.hpp"
#include "card_duel/CardDuelPresenter.hpp"
#include "card_duel/CardDuelScreen.hpp"
#include "card_duel/figures/FigureGeometry.hpp"
#include "core/settings/CardFiguresOptions.hpp"
#include "core/settings/UserConfig.hpp"
#include "packages/game/card_duel/tests/support/CardPackFixture.hpp"

namespace dwe::app {
namespace {

namespace rules = game::card_duel;

struct StandIn final : CardDuelActors {
  std::optional<std::array<CardDuelFigureView, 2>> open(const CardDuelCast& /*cast*/) override {
    said.emplace_back("open");
    return able ? std::optional{views} : std::nullopt;
  }
  void show() override { said.emplace_back("show"); }
  void happens(std::string_view event, std::size_t side, double seconds) override {
    said.push_back(std::format("{} {} {:.2f}", event, side, seconds));
  }
  void close() override { said.emplace_back("close"); }

  bool able = true;
  std::array<CardDuelFigureView, 2> views{
      CardDuelFigureView{.texture = "runtime/left", .place = {0.0F, 10.0F, 480.0F, 650.0F}},
      CardDuelFigureView{.texture = "runtime/right", .place = {1440.0F, 10.0F, 1920.0F, 650.0F}}};
  std::vector<std::string> said;
};

struct Duel {
  Duel() {
    screen.keepIn(&config, &actors);
    look.cast.emplace();
  }
  void start() {
    rules::MatchSetup setup;
    setup.duel.sides = {rules::sideOf(*data.deck(0)), rules::sideOf(*data.deck(1))};
    REQUIRE(screen.startDuel(data, setup, look));
    actors.said.clear();
  }
  [[nodiscard]] std::string figure(int side) const {
    return test::textOf(cardDuelSettings(screen.table(), screen.shown().look),
                        std::format("card_duel.side.{}.figure", side));
  }

  test::GamePackUi pack{"en"};
  rules::CardDuelData data{rules::parseDuelCards(rules::test::fixtureCardsYaml()).value(),
                           rules::parseDuelDecks(rules::test::fixtureDecksYaml(2)).value(),
                           rules::parseDuelAiLists(rules::test::fixtureAiYaml()).value()};
  UserConfig config;
  StandIn actors;
  CardDuelLook look;
  CardDuelScreen screen{*pack.ui};
};

TEST_CASE("a duel on a table with creatures tells the UI their pictures and places") {
  Duel duel;
  duel.start();
  CHECK(duel.figure(0) == "runtime/left");
  CHECK(duel.figure(1) == "runtime/right");
  const auto settings = cardDuelSettings(duel.screen.table(), duel.screen.shown().look);
  CHECK(test::numberOf(settings, "card_duel.side.1.figure.left") == 1440);
  CHECK(test::numberOf(settings, "card_duel.side.1.figure.width") == 480);
  CHECK(test::numberOf(settings, "card_duel.side.1.figure.height") == 640);
}

TEST_CASE("what the UI shows reaches the creatures, and nothing that is not well said") {
  Duel duel;
  duel.start();
  for (const char* action :
       {"figures_ready", "figure:hit:rival:310", "figure:win:you:-5", "figure:hit:nobody:3",
        "figure:hit:you", "figure:hit:you:soon", "figure:"}) {
    duel.screen.act(action);
  }
  CHECK(duel.actors.said == std::vector<std::string>{"show", "hit 1 0.31", "win 0 0.00"});
}

TEST_CASE("the creatures stay painted with the option off, without a cast or when none can come") {
  Duel duel;
  SUBCASE("still") {
    duel.config.settings.cards.figures = "still";
  }
  SUBCASE("a table without them") {
    duel.look.cast.reset();
  }
  SUBCASE("a model is missing") {
    duel.actors.able = false;
  }
  duel.start();
  CHECK(duel.figure(0).empty());
  duel.screen.act("figures_ready");
  duel.screen.act("figure:hit:you:0");
  CHECK(duel.actors.said.empty());
}

TEST_CASE("the creatures leave with the duel") {
  Duel duel;
  duel.start();
  while (duel.screen.table().play().pages().first() != nullptr) {
    duel.screen.act("confirm");
  }
  for (const char* action : {"cancel", "entry:2", "yes"}) {
    duel.screen.act(action);
  }
  REQUIRE_FALSE(duel.screen.active());
  CHECK(duel.actors.said == std::vector<std::string>{"close"});
}

TEST_CASE("the table's creatures are live until still is saved") {
  CHECK(cardFiguresName(std::nullopt) == "live");
  CHECK(cardFiguresName("still") == "still");
  CHECK(cardFiguresName("other") == "live");
  UserSettings chosen;
  chosen.cards.figures = "still";
  const auto text = formatUserSettings(chosen);
  REQUIRE(text);
  const auto read = parseUserSettings(*text);
  REQUIRE(read);
  CHECK(read->cards.figures == "still");
}

TEST_CASE("a creature's region has room around it and stays in the table's picture") {
  const glm::vec4 left = figureRegion({0.0F, 329.0F, 178.0F, 561.0F});
  CHECK(left == glm::vec4{0.0F, 1.0F, 480.0F, 641.0F});
  const glm::vec4 right = figureRegion({1700.0F, 800.0F, 1920.0F, 1070.0F});
  CHECK(right == glm::vec4{1440.0F, 440.0F, 1920.0F, 1080.0F});
}

TEST_CASE("a region shows the same as that part of the whole table") {
  const glm::vec4 region{960.0F, 200.0F, 1440.0F, 840.0F};
  const glm::vec4 point{3.0F, 1.0F, -50.0F, 1.0F};
  const auto pixel = [&point](const glm::vec4& of) {
    const glm::vec4 clip = regionProjection(22.0F, of) * point;
    const glm::vec2 at = (glm::vec2{clip} / clip.w + 1.0F) / 2.0F;
    return glm::vec2{of} + (at * glm::vec2{of.z - of.x, of.w - of.y});
  };
  const glm::vec2 whole = pixel({0.0F, 0.0F, TablePicture});
  const glm::vec2 part = pixel(region);
  CHECK(part.x == doctest::Approx(whole.x).epsilon(0.001));
  CHECK(part.y == doctest::Approx(whole.y).epsilon(0.001));
}

TEST_CASE("a shadow falls on the ground, away from the light") {
  const glm::mat4 flat = shadowOnGround(glm::normalize(glm::vec3{1.0F, -1.0F, 0.0F}), 2.0F);
  const glm::vec4 at = flat * glm::vec4{0.0F, 5.0F, 1.0F, 1.0F};
  CHECK(at.y == doctest::Approx(2.0F));
  CHECK(at.x > 0.0F);
  CHECK(at.z == doctest::Approx(1.0F));
}

TEST_CASE("a creature is pushed back into its region and out of the table") {
  rules::FigureTable table;
  const glm::vec4 region{0.0F, 0.0F, 480.0F, 640.0F};
  const FigureReach rest{.left = 100.0F, .right = 300.0F, .low = 1.0F};
  CHECK(pushInside(rest, rest, region, table, 60.0F) == glm::vec3{0.0F});
  const FigureReach far{.left = 300.0F, .right = 500.0F, .low = 0.5F};
  const glm::vec3 back = pushInside(far, rest, region, table, 60.0F);
  CHECK(back.x < 0.0F);
  CHECK(back.y == doctest::Approx(0.5F));
}

} // namespace
} // namespace dwe::app
