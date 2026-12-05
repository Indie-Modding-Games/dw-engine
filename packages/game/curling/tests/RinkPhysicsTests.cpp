#include <CoreOriginalMath.hpp>
#include <Curling.hpp>

#include <doctest/doctest.h>

#include <cstdint>

#include "CurlingTestSupport.hpp"

using namespace dwe::game::curling;
using namespace dwe::game::curling::testing;

TEST_CASE_FIXTURE(
    RinkScene, "tickStones: a stone slides speed / weight a frame, keeps 98% and stops under 2") {
  playerStone() = sliding({.x = 0, .z = 0}, 900, Up);
  start(Phase::Rolling);

  std::int32_t z = 0;
  std::int32_t speed = 900;
  std::int32_t frames = 0;
  while (speed > 0) {
    const std::int32_t move = speed / 30;
    speed = static_cast<std::int32_t>(static_cast<std::uint32_t>(speed * 98) / 100U);
    if (move < 2) {
      speed = 0;
    }
    z += move * dwe::core::original::rsin(Up) / 4096;
    ++frames;
  }
  for (std::int32_t frame = 0; frame < frames; ++frame) {
    REQUIRE(match.phase() == Phase::Rolling);
    match.tick({}, random);
  }
  const Stone& stone = placed(PlayerTeam);
  CHECK(stone.speed == 0);
  CHECK(stone.position.x == 0);
  CHECK(stone.position.z == z);
  CHECK(z < -1000);
  // The next frame sees every stone still and goes on to the rings.
  match.tick({}, random);
  CHECK(match.phase() == Phase::Rings);
}

TEST_CASE_FIXTURE(RinkScene, "tickStones: a stopped stone near the throwers goes out") {
  playerStone() = sliding({.x = 0, .z = 400}, 120, Up);
  static_cast<void>(roll());
  CHECK(placed(PlayerTeam).state == Out);
}

TEST_CASE_FIXTURE(RinkScene,
                  "tickStones: a stone with spikes pegs itself to the ice when it stops") {
  playerStone() = sliding({.x = 0, .z = 0}, 600, Up, 3, rules.weights.at(3));
  Heard heard = roll();
  heard.add(match.tick({}, random));
  const Stone& stone = placed(PlayerTeam);
  CHECK(stone.pegged());
  CHECK(stone.state == 2);
  CHECK(heard.has(CurlingEvent::Kind::Sound, 8, 4));
}

TEST_CASE_FIXTURE(RinkScene, "bounceOffWall: a stone off the right wall comes back mirrored") {
  playerStone() = sliding({.x = 600, .z = -1000}, 600, 0);
  start(Phase::Rolling);
  Heard heard;
  for (std::int32_t frame = 0; frame < FrameCap && match.phase() == Phase::Rolling; ++frame) {
    heard.add(match.tick({}, random));
    CHECK(placed(PlayerTeam).position.x <= 0x2D5);
  }
  const Stone& stone = placed(PlayerTeam);
  CHECK(heard.has(CurlingEvent::Kind::Sound, 8, 3));
  CHECK(stone.position.x < 600);
  CHECK(stone.position.z == -1000);
  CHECK(stone.angle % 4096 == 2048);
}

TEST_CASE_FIXTURE(RinkScene,
                  "updateCollisions: a thrown stone knocks a resting one on and they end apart") {
  playerStone() = sliding({.x = 0, .z = 0}, 1800, Up);
  rivalStone() = sliding({.x = 0, .z = -500}, 0, 0);
  const Heard heard = roll();
  const Stone& thrown = placed(PlayerTeam);
  const Stone& hit = placed(OpponentTeam);
  CHECK(hit.position.z < -500);
  CHECK(thrown.position.z > hit.position.z);
  CHECK(gap(thrown, hit) >= 0x96);
  CHECK((heard.has(CurlingEvent::Kind::Sound, 8, 1) || heard.has(CurlingEvent::Kind::Sound, 8, 2)));
}

TEST_CASE_FIXTURE(
    RinkScene, "updateCollisions: two stones inside each other moving apart part without a hang") {
  // An original bug (#607): two free stones left inside each other that both move apart have no
  // push between them (KAR_computeSeparation gives none to a stone heading away), so
  // KAR_collideMovingStones put both back where they touched and KAR_updateCollisions ran its last
  // step again for ever.
  playerStone() = sliding({.x = 0, .z = -500}, 1800, -Up);
  rivalStone() = sliding({.x = 0, .z = -640}, 1800, Up);
  static_cast<void>(roll());
  CHECK(gap(placed(PlayerTeam), placed(OpponentTeam)) >= 0x96);
}

TEST_CASE_FIXTURE(
    RinkScene,
    "updateCollisions: a stone that hits another on its side sends it along the line between them") {
  // The fix of the original's knock (#607, after the MIT-licensed dw1horizon project): two free
  // stones swap the part of their speed along the line between their centres and keep the rest.
  // The original shared it by the angle alone, so the hit stone left along the thrower's line.
  playerStone() = sliding({.x = 0, .z = 0}, 1800, Up);
  rivalStone() = sliding({.x = 100, .z = -500}, 0, 0);
  static_cast<void>(roll());
  const Stone& thrown = placed(PlayerTeam);
  const Stone& hit = placed(OpponentTeam);
  CHECK(hit.position.x > 200);
  CHECK(thrown.position.x < 0);
  CHECK(gap(thrown, hit) >= 0x96);
}
