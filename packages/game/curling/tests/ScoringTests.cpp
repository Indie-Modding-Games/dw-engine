#include <Curling.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

#include "CurlingTestSupport.hpp"

using namespace dwe::game::curling;
using namespace dwe::game::curling::testing;

TEST_CASE_FIXTURE(RinkScene,
                  "updateRingMarkers: sliding stones light the first free ring they are over") {
  // Two stones sliding over the centre: the first lights it, the second the ring around it; a
  // resting stone on the left target lights nothing.
  playerStone() = sliding({.x = 0, .z = -1718}, 300, Up);
  rivalStone() = sliding({.x = 20, .z = -1700}, 300, Up);
  rivalStone(1) = sliding({.x = -400, .z = -2318}, 0, 0);
  start(Phase::Rolling);
  CHECK(match.litRings() == 0);
  match.tick({}, random);
  CHECK(match.litRings() == 0b0011);

  // Out of the rolling and the tally, every ring is dark.
  start(Phase::Select, PlayerTeam, 1);
  match.tick({}, random);
  CHECK(match.litRings() == 0);
}

TEST_CASE_FIXTURE(
    RinkScene,
    "updateRingMarkers: the tally lights the ring a stone newly scores in as it blinks") {
  playerStone() = sliding({.x = -400, .z = -2318}, 0, 0);
  racksWaitFrom(teams, 1);
  rivalStone().state = Waiting;
  start(Phase::Rings);
  std::int32_t lit = 0;
  std::int32_t dark = 0;
  for (std::int32_t frame = 0; frame < FrameCap && match.phase() != Phase::NextThrower; ++frame) {
    match.tick({}, random);
    if (match.phase() != Phase::Tally) {
      continue;
    }
    CHECK((match.litRings() & ~0b1000U) == 0);
    (match.litRings() != 0 ? lit : dark) += 1;
  }
  CHECK(lit > 0);
  CHECK(dark > 0);
  CHECK(match.litRings() == 0);
}

TEST_CASE("classifyStoneRings and the tally: each team scores its rings, newest first") {
  for (const bool skip : {false, true}) {
    CAPTURE(skip);
    RinkScene scene;
    scene.playerStone(0) = sliding({.x = 0, .z = -1718}, 0, 0);
    scene.playerStone(1) = sliding({.x = 410, .z = -2300}, 0, 0);
    scene.rivalStone(0) = sliding({.x = -400, .z = -2318}, 0, 0);
    scene.rivalStone(1) = sliding({.x = 0, .z = -1300}, 0, 0); // short of the line
    scene.readRingsAfterThreeThrows();

    Heard heard;
    const std::int32_t frame = scene.tallyToNextThrower(skip, heard);
    const Match& match = scene.match;
    const auto& player = match.teams().at(PlayerTeam);
    const auto& rival = match.teams().at(OpponentTeam);
    CHECK(player.stones.at(0).ring == 1);
    CHECK(player.stones.at(1).ring == 3);
    CHECK(rival.stones.at(0).ring == (0x10 | 4));
    CHECK(rival.stones.at(1).ring == 0);
    CHECK(player.thrown == 2);
    CHECK(rival.thrown == 2);
    CHECK(player.score == 2 - 2);
    CHECK(rival.score == 2);
    for (const Team& team : match.teams()) {
      for (const Stone& stone : team.stones) {
        CHECK(stone.state < 100);
      }
    }
    if (!skip) {
      CHECK(heard.has(CurlingEvent::Kind::Sound, 8, 6));
      CHECK(heard.has(CurlingEvent::Kind::Sound, 8, 5));
      CHECK(heard.has(CurlingEvent::Kind::Tally, 1, 4));
      CHECK(frame > 200);
    } else {
      CHECK(frame < 10);
    }
  }
}

TEST_CASE_FIXTURE(
    RinkScene,
    "classifyStoneRings measures with SquareRoot0: 146 off the centre is in the ring of 145") {
  // kar.c: KAR_distance: the table root of 146 * 146 is 145.
  playerStone() = sliding({.x = 146, .z = -1718}, 0, 0);
  playerStone(1) = sliding({.x = 0, .z = -1718 - 147}, 0, 0);
  readRingsAfterThreeThrows();
  Heard heard;
  static_cast<void>(tallyToNextThrower(true, heard));
  CHECK(placed(PlayerTeam).ring == 1);
  CHECK(placed(PlayerTeam, 1).ring == 2);
}
