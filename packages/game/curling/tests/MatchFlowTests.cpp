#include <Curling.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "CurlingTestSupport.hpp"

using namespace dwe::game::curling;
using namespace dwe::game::curling::testing;

TEST_CASE("setupMatch: the racks and the obstacles take the original's draws in order") {
  const CurlingRules rules = originalRules();
  constexpr std::uint32_t Seed = 0x1234ABCD;
  Random random = Random::original(Seed);
  const Match match{rules, Opponent::Penguinmon, random};

  Random mirror = Random::original(Seed);
  const auto roll = [&mirror](std::uint32_t limit) {
    return static_cast<std::int32_t>(mirror.next() % limit);
  };
  constexpr std::array<std::int32_t, 3> ObstacleX{0x2C1, 0xEB, -0xEB};
  const std::int32_t obstacles = roll(3);
  for (std::size_t team = 0; team < Teams; ++team) {
    static_cast<void>(mirror.next());
    for (std::size_t index = 0; index < StonesPerTeam; ++index) {
      const Stone& stone = match.teams().at(team).stones.at(index);
      const std::int32_t type = rules.stoneTypes.at(static_cast<std::size_t>(roll(10)));
      CAPTURE(team);
      CAPTURE(index);
      CHECK(stone.type == type);
      CHECK(stone.weight == rules.weights.at(static_cast<std::size_t>(type)));
      CHECK(stone.speed == 0);
      if (team < ObstacleTeam) {
        CHECK(stone.state == Waiting);
        CHECK(stone.position.x == (team == 0 ? -700 : 700));
        CHECK(stone.height == (static_cast<std::int32_t>(index) * 170) - 80);
      } else if (std::cmp_less(index, obstacles)) {
        CHECK(stone.state == Sliding);
        const std::int32_t x = ObstacleX.at(index) - roll(0x13F);
        const std::int32_t z = -(roll(1000) + 1000);
        CHECK(stone.position.x == x);
        CHECK(stone.position.z == z);
      } else {
        CHECK(stone.state == Out);
      }
    }
  }
  CHECK(match.phase() == Phase::Placing);
  CHECK(match.turn().team == 0);
}

TEST_CASE("finishMatch: 2 a win of 10 or more, 1 a win, 0 a draw or a loss") {
  const CurlingRules rules = originalRules();
  struct Case {
    std::int32_t player;
    std::int32_t rival;
    std::int32_t result;
  };
  for (const Case expected :
       {Case{.player = 10, .rival = 3, .result = 2}, Case{.player = 5, .rival = 3, .result = 1},
        Case{.player = 3, .rival = 3, .result = 0}, Case{.player = 3, .rival = 12, .result = 0}}) {
    CAPTURE(expected.player);
    CAPTURE(expected.rival);
    Random random{7};
    Match match{rules, Opponent::MetalMamemon, random};
    auto teams = emptyRink();
    teams.at(PlayerTeam).score = expected.player;
    teams.at(PlayerTeam).thrown = 5;
    teams.at(OpponentTeam).score = expected.rival;
    teams.at(OpponentTeam).thrown = 5;
    match.setScene(teams, Phase::Turn, OpponentTeam, 4);
    Heard heard;
    for (std::int32_t frame = 0; frame < 40 && !match.finished(); ++frame) {
      CurlingButtons buttons;
      buttons.confirmPressed = frame % 2 == 0;
      heard.add(match.tick(buttons, random));
    }
    REQUIRE(match.finished());
    CHECK(match.result() == expected.result);
    CHECK(heard.has(CurlingEvent::Kind::Finished, expected.result, 0));
    // The throwers and the partner turn to the camera in their pose.
    for (std::size_t who = 0; who < 3; ++who) {
      CHECK(match.facing(who) == 0x800);
      CHECK(heard.has(CurlingEvent::Kind::Animation, static_cast<std::int32_t>(who), 2));
    }
    CHECK(heard.has(CurlingEvent::Kind::Sound, 8, expected.result != 0 ? 7 : 8));
  }
}

namespace {

struct Played {
  std::int32_t result = -1;
  std::array<std::int32_t, 2> scores{};
  std::array<Point, StonesPerTeam * 2> stones{};
  std::int32_t frames = 0;
  std::int32_t finishedEvents = 0;
};

// A whole match: the player throws with the meter past 1800 and pages through every box.
Played playMatch(const CurlingRules& rules, Opponent opponent, std::uint64_t seed,
                 bool demonstration) {
  Random random{seed};
  Match match{rules, opponent, random};
  Played played;
  bool askedRules = false;
  for (; played.frames < 60000 && !match.finished(); ++played.frames) {
    CurlingButtons buttons;
    const bool odd = played.frames % 2 != 0;
    if (match.phase() == Phase::Prompt && demonstration && !askedRules && match.promptOption()) {
      buttons.downPressed = true;
      askedRules = true;
    } else if (match.phase() == Phase::Power) {
      buttons.confirmPressed = match.turn().power >= 1800;
    } else {
      buttons.confirmPressed = odd;
    }
    for (const CurlingEvent& event : match.tick(buttons, random)) {
      if (event.kind == CurlingEvent::Kind::Finished) {
        ++played.finishedEvents;
      }
    }
  }
  played.result = match.finished() ? match.result() : -1;
  played.scores = {match.teams().at(PlayerTeam).score, match.teams().at(OpponentTeam).score};
  for (std::size_t team = 0; team < 2; ++team) {
    for (std::size_t index = 0; index < StonesPerTeam; ++index) {
      played.stones.at((team * StonesPerTeam) + index) =
          match.teams().at(team).stones.at(index).position;
    }
    CHECK(match.teams().at(team).thrown == 5);
  }
  return played;
}

} // namespace

TEST_CASE("a whole match with a fixed seed plays to its end, the same every time") {
  const CurlingRules rules = originalRules();
  for (const Opponent opponent : {Opponent::Penguinmon, Opponent::MetalMamemon}) {
    for (const bool demonstration : {false, true}) {
      CAPTURE(static_cast<int>(opponent));
      CAPTURE(demonstration);
      const Played first = playMatch(rules, opponent, 2024, demonstration);
      REQUIRE(first.result >= 0);
      CHECK(first.finishedEvents == 1);
      const std::int32_t expected =
          first.scores[0] > first.scores[1] ? (first.scores[0] >= rules.perfectScore ? 2 : 1) : 0;
      CHECK(first.result == expected);
      const Played again = playMatch(rules, opponent, 2024, demonstration);
      CHECK(again.result == first.result);
      CHECK(again.scores == first.scores);
      CHECK(again.frames == first.frames);
      for (std::size_t index = 0; index < first.stones.size(); ++index) {
        CHECK(again.stones.at(index).x == first.stones.at(index).x);
        CHECK(again.stones.at(index).z == first.stones.at(index).z);
      }
    }
  }
}
