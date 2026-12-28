#include <CardDuelRules.hpp>
#include <CardLesson.hpp>
#include <CoreYaml.hpp>
#include <Ruleset.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace {

using namespace dwe::game::card_duel;

std::string originalSection(std::string_view name) {
  const std::ifstream file{std::filesystem::path{DWE_ORIGINAL_RULES} /
                           std::format("{}.yaml", name)};
  std::ostringstream text;
  text << file.rdbuf();
  return text.str();
}

dwe::ruleset::Section sectionOf(std::string_view name, const std::string& yaml) {
  auto node = dwe::core::parseYaml(yaml);
  REQUIRE(node);
  return {.name = std::string{name},
          .owner = "original",
          .file = std::format("{}.yaml", name),
          .node = std::move(*node)};
}

std::string swapped(std::string text, std::string_view from, std::string_view to) {
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

} // namespace

TEST_CASE("the lesson asks only for cards the player has drawn by then") {
  const auto lesson =
      parseCardLesson(sectionOf(CardLessonSectionName, originalSection(CardLessonSectionName)));
  REQUIRE(lesson);
  REQUIRE(lesson->playerDeck.size() == DeckSize);
  REQUIRE(lesson->teacherDeck.size() == DeckSize);
  CHECK(lesson->steps.front().line == "goal");
  CHECK_FALSE(lesson->ending.empty());
  for (const LessonStep& step : lesson->steps) {
    CAPTURE(step.line);
    if (step.card) {
      const auto drawn = lesson->playerDeck.begin() + static_cast<int>(HandSize * step.turn);
      CHECK(std::ranges::find(lesson->playerDeck.begin(), drawn, *step.card) != drawn);
    }
  }
}

TEST_CASE("a lesson with a wrong step does not load") {
  const std::string good = originalSection(CardLessonSectionName);
  const auto fails = [&](std::string_view from, std::string_view to) {
    return !parseCardLesson(sectionOf(CardLessonSectionName, swapped(good, from, to)));
  };
  CHECK(fails("do: place, card: 27", "do: place"));
  CHECK(fails("do: place", "do: jump"));
  CHECK(fails("attack: 0}", "attack: 3}"));
  CHECK(fails("{turn: 3, line: free}", "{turn: 1, line: free}"));
  CHECK(fails("player_deck: [27, 29,", "player_deck: [27,"));
}

TEST_CASE("How to play's cards are four, or none in a ruleset without them") {
  const std::string good = originalSection(CardDuelSectionName);
  const auto rules = parseCardDuelRules(sectionOf(CardDuelSectionName, good));
  REQUIRE(rules);
  CHECK(rules->guide.size() == GuideCards);
  const auto none = parseCardDuelRules(
      sectionOf(CardDuelSectionName, swapped(good, "guide: [27, 26, 132, 206]", "")));
  REQUIRE(none);
  CHECK(none->guide.empty());
  CHECK_FALSE(parseCardDuelRules(
      sectionOf(CardDuelSectionName, swapped(good, "guide: [27, 26, 132, 206]", "guide: [27]"))));
}
