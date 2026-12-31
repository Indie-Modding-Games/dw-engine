#include <CardDuelFigures.hpp>
#include <DuelFigureDirector.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <string>

using namespace dwe::game::card_duel;
using dwe::animation::ActingKind;
using dwe::animation::ActingNote;

namespace {

constexpr std::string_view Acts = R"(
events:
  hit:
    own: [{play: hit, at: 0.1}]
    other: [{play: attack}]
  point:
    own: [{play: cheer, until: 1.5}]
  touch:
    own: [{play: touch}]
  draw:
    own: [{do: look, to: cards, at: 0.1, for: 0.9}]
moments:
  hit: [{do: lean, by: [-10, 0, 0], for: 0.5}]
  attack: {lead: 0.5, notes: [{do: hop, height: 0.1, at: 0.2}]}
  cheer: [{do: clip, clip: 4, at: 0, fade_out: 0.4}, {do: hop, height: 0.1, at: 3}]
  touch: [[{do: hop, height: 0.1}], [{do: sink, height: -0.1}]]
  rest: [[{do: lean, by: [1, 0, 0]}], [{do: lean, by: [2, 0, 0]}], [{do: lean, by: [3, 0, 0]}]]
aims:
  cards: {point: [4, 0, 0], nod_at_least: 14}
  sky: {nod: -22, turn: 16}
rest: {between: [0.3, 0.8], same_side_after: 0.7, clear_before: 0.25}
)";

double seconds(const ActingNote& note) {
  return note.kind == ActingKind::Clip && note.seconds == 0.0 ? 5.0 : note.seconds;
}

FigureDirector director(const FigureActs& acts, const FigureCreature* rival = nullptr) {
  FigureCast left{
      .creature = nullptr, .world = glm::mat4{1.0F}, .head = {0, 5, 0}, .length = seconds};
  left.world[3] = {-20, 0, 0, 1};
  FigureCast right = left;
  right.creature = rival;
  right.world[3] = {20, 0, 0, 1};
  return FigureDirector{acts, {left, right}, 1};
}

} // namespace

TEST_CASE("a blow known ahead starts the attack before it lands and the hit when it does") {
  const auto acts = parseFigureActs(Acts);
  REQUIRE(acts);
  FigureDirector duel = director(*acts);
  const auto notes = duel.happens("hit", 0, 10.0, 9.0);
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].side == 0);
  CHECK(notes[0].notes.front().at == doctest::Approx(10.1));
  CHECK(notes[1].side == 1);
  CHECK(notes[1].notes.front().at == doctest::Approx(9.7));
  CHECK(notes[1].clearAt == doctest::Approx(9.45));
  CHECK(duel.happens("nothing known", 0, 10.0, 9.0).empty());
}

TEST_CASE("a blow told late is wound up quicker and still lands on time") {
  const auto acts = parseFigureActs(Acts);
  REQUIRE(acts);
  FigureDirector duel = director(*acts);
  const auto notes = duel.happens("hit", 0, 10.0, 9.6);
  REQUIRE(notes.size() == 2);
  CHECK(notes[1].notes.front().at == doctest::Approx(9.76));
  const auto last = duel.happens("hit", 0, 10.0, 9.99);
  CHECK(last[1].notes.front().at == doctest::Approx(9.85));
}

TEST_CASE("a creature's own moment comes before the plain one") {
  const auto acts = parseFigureActs(Acts);
  REQUIRE(acts);
  FigureCreature creature;
  creature.moments["hit"] = {
      {.lead = 0.0, .notes = {{.note = {.kind = ActingKind::Lie}, .aim = {}}}}};
  FigureDirector duel = director(*acts, &creature);
  CHECK(duel.happens("hit", 1, 1.0, 0.0).front().notes.front().kind == ActingKind::Lie);
  CHECK(duel.happens("hit", 0, 1.0, 0.0).front().notes.front().kind == ActingKind::Lean);
}

TEST_CASE("a moment with an end is cut there, and what would begin later is left out") {
  const auto acts = parseFigureActs(Acts);
  REQUIRE(acts);
  FigureDirector duel = director(*acts);
  const auto notes = duel.happens("point", 0, 2.0, 2.0);
  REQUIRE(notes.size() == 1);
  REQUIRE(notes[0].notes.size() == 1);
  CHECK(notes[0].notes.front().seconds == doctest::Approx(1.9));
}

TEST_CASE("touches play the ways of a moment one after another") {
  const auto acts = parseFigureActs(Acts);
  REQUIRE(acts);
  FigureDirector duel = director(*acts);
  CHECK(duel.happens("touch", 0, 0, 0).front().notes.front().kind == ActingKind::Hop);
  CHECK(duel.happens("touch", 0, 0, 0).front().notes.front().kind == ActingKind::Sink);
  CHECK(duel.happens("touch", 0, 0, 0).front().notes.front().kind == ActingKind::Hop);
}

TEST_CASE("each figure looks at the table's middle from its own side") {
  const auto acts = parseFigureActs(Acts);
  REQUIRE(acts);
  const FigureDirector duel = director(*acts);
  const glm::vec3 left = duel.look("cards", 0);
  const glm::vec3 right = duel.look("cards", 1);
  CHECK(left.y > 20.0F);
  CHECK(right.y == doctest::Approx(-left.y));
  CHECK(left.x == doctest::Approx(14.0F));
  CHECK(duel.look("sky", 0).y == doctest::Approx(-16.0F));
}

TEST_CASE("gestures of rest take turns, never two at once, and wait for the duel") {
  const auto acts = parseFigureActs(Acts);
  REQUIRE(acts);
  FigureDirector duel = director(*acts);
  std::vector<std::size_t> sides;
  std::vector<float> seen;
  double busy = 0.0;
  for (double now = 0.0; now < 20.0; now += 0.05) {
    for (const FigureNotes& notes : duel.rest(now)) {
      CHECK(now >= busy);
      CHECK(notes.notes.front().idle);
      busy = now + notes.notes.front().seconds;
      sides.push_back(notes.side);
      if (notes.side == 0) {
        seen.push_back(notes.notes.front().amount.x);
      }
    }
  }
  REQUIRE(sides.size() > 6);
  CHECK(std::ranges::adjacent_find(sides) == sides.end());
  REQUIRE(seen.size() >= 3);
  std::ranges::sort(seen.begin(), seen.begin() + 3);
  CHECK(std::vector<float>(seen.begin(), seen.begin() + 3) == std::vector<float>{1, 2, 3});
  FigureDirector busyDuel = director(*acts);
  CHECK_FALSE(busyDuel.happens("point", 0, 0.0, 0.0).empty());
  CHECK_FALSE(busyDuel.happens("point", 1, 0.0, 0.0).empty());
  CHECK(busyDuel.rest(1.0).empty());
}

TEST_CASE("the game's own acts read whole; a line they do not know is an error") {
  std::ifstream file{DWE_GAME_PACK "/duel/figure_acts.yaml"};
  const std::string text{std::istreambuf_iterator<char>{file}, {}};
  const auto acts = parseFigureActs(text);
  REQUIRE_MESSAGE(acts, acts.error().message);
  for (const std::string_view event :
       {"turn", "place", "draw", "hit", "evolve", "knockout", "point", "win", "touch"}) {
    CHECK(acts->events.contains(event));
  }
  CHECK_FALSE(parseFigureActs("events: {hit: {own: [{do: fly}]}}\nmoments: {}\naims: {}\n"
                              "rest: {between: [0, 1], same_side_after: 1, clear_before: 0}\n"));
  CHECK_FALSE(parseFigureActs("events: {hit: {own: [{do: look, to: moon}]}}\nmoments: {}\n"
                              "aims: {}\n"
                              "rest: {between: [0, 1], same_side_after: 1, clear_before: 0}\n"));
}

TEST_CASE("a table's places, light and creatures are read as they are written") {
  const std::string matrix = "[[1, 0, 0, 5], [0, 1, 0, 6], [0, 0, 1, 7], [0, 0, 0, 1]]";
  const std::string light = "{direction: [0, -1, 0], color: [1, 0.5, 0]}";
  const auto place = [&](std::string_view species, std::string_view box) {
    return std::format("{{species: {}, world: {}, box: {}, ambient: [0.1, 0.2, 0.3], "
                       "lights: [{}, {}, {}]}}",
                       species, matrix, box, light, light, light);
  };
  const auto text = [&](std::string_view box) {
    return std::format("tables:\n  snow:\n    view: {}\n    field_of_view: 22\n    player: {}\n"
                       "    rival: {}\ncreatures:\n  one: {{idle: 3, legs: [[1, 2, 3]], "
                       "loose: [{{joint: 4, hertz: 3, damping: 0.4, push: 0.2, limit: 12, "
                       "bend: [0, 30, 0]}}]}}\n",
                       matrix, place("one", box), place("two", box));
  };
  const auto figures = parseDuelFigures(text("[0, 10, 200, 400]"));
  REQUIRE_MESSAGE(figures, figures.error().message);
  const FigureTable& table = figures->tables.at("snow");
  CHECK(table.view[3] == glm::vec4{5, 6, 7, 1});
  CHECK(table.places[1].species == "two");
  CHECK(table.places[0].box.w == 400.0F);
  CHECK(table.places[0].lights[2].second.y == 0.5F);
  CHECK(figures->creatures.at("one").body.legs.front()[2] == 3);
  CHECK(figures->creatures.at("one").body.loose.front().limitDegrees == 12.0F);
  CHECK(figures->creatures.at("one").body.loose.front().bend.y == 30.0F);
  CHECK_FALSE(parseDuelFigures(text("[200, 10, 200, 400]")));
}
