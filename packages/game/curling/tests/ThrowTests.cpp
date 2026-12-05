#include <CoreOriginalMath.hpp>
#include <Curling.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

#include "CurlingTestSupport.hpp"

using namespace dwe::game::curling;
using namespace dwe::game::curling::testing;

TEST_CASE_FIXTURE(
    RinkScene,
    "handleAimScroll: Up and Down scroll while the player aims, Left and Right once fast") {
  playerStone().state = 0;
  start(Phase::Aim);

  CurlingButtons up;
  up.up = true;
  auto events = match.tick(up, random);
  CHECK(Heard{{events.begin(), events.end()}}.has(CurlingEvent::Kind::Scroll, 0, -10));

  CurlingButtons left;
  left.left = true;
  for (std::int32_t frame = 1; frame < 10; ++frame) {
    events = match.tick(left, random);
    CHECK_FALSE(hasKind(events, CurlingEvent::Kind::Scroll));
  }
  events = match.tick(left, random);
  CHECK(Heard{{events.begin(), events.end()}}.has(CurlingEvent::Kind::Scroll, -8, 0));

  // The opponent's aim scrolls nothing.
  rivalStone().state = 0;
  start(Phase::Aim, OpponentTeam, 0);
  events = match.tick(up, random);
  CHECK_FALSE(hasKind(events, CurlingEvent::Kind::Scroll));
}

TEST_CASE_FIXTURE(RinkScene,
                  "the camera follows the thrown stone by its step each frame until it stops") {
  // KAR_tickMatchState state 0xB: moveCameraByDiff from the stone's place on the frame before.
  holdAtMark().angle = Up;
  start(Phase::Release);
  // The throw's last frame keeps where the stone is before its first slide.
  Point start = PlayerMark;
  for (std::int32_t frame = 0; frame < FrameCap && match.phase() != Phase::Rolling; ++frame) {
    start = placed(PlayerTeam).position;
    CHECK_FALSE(hasKind(match.tick({}, random), CurlingEvent::Kind::Follow));
  }
  REQUIRE(match.phase() == Phase::Rolling);

  Point followed = start;
  std::int32_t steps = 0;
  for (std::int32_t frame = 0; frame < FrameCap && match.phase() == Phase::Rolling; ++frame) {
    // The state runs before the stones move: each step is the one of the frame before.
    const Point before = placed(PlayerTeam).position;
    for (const CurlingEvent& event : match.tick({}, random)) {
      if (event.kind != CurlingEvent::Kind::Follow) {
        continue;
      }
      CHECK(event.a == before.x - followed.x);
      CHECK(event.b == before.z - followed.z);
      followed = before;
      ++steps;
    }
  }
  REQUIRE(match.phase() != Phase::Rolling);
  const Point end = placed(PlayerTeam).position;
  CHECK(steps > 10);
  CHECK(followed.x == end.x);
  CHECK(followed.z == end.z);
  // The weakest throw (no power) still slides well up the ice.
  CHECK(end.z < start.z - 500);
}

TEST_CASE("facing: the thrower faces 0 to aim and turns against the aim, the stone slides so") {
  // KAR_beginAiming: rotation 0 and the aim at -0x400; KAR_turnAimLeft / KAR_turnAimRight turn
  // the thrower by -delta; state 8 gives the stone the thrower's facing (KAR_renderScene clears it
  // in the player's hand and the second opponent's, not beside the first).
  const CurlingRules rules = originalRules();
  Random random{7};
  Match match{rules, Opponent::Penguinmon, random};
  CHECK_FALSE(match.facing(0).has_value());
  playToSelect(match, random, [](std::span<const CurlingEvent> /*events*/) {});
  CHECK(match.facing(0) == 0);
  CHECK(match.facing(1) == 0);
  CHECK_FALSE(match.facing(2).has_value());

  CurlingButtons confirm;
  confirm.confirmPressed = true;
  auto events = match.tick(confirm, random);
  REQUIRE(match.phase() == Phase::Aim);
  CHECK(Heard{{events.begin(), events.end()}}.has(CurlingEvent::Kind::Animation, 0, 0x23));
  CHECK(match.facing(0) == 0);
  CHECK(match.turn().aim == -0x400);
  CurlingButtons left;
  left.left = true;
  for (std::int32_t frame = 0; frame < 5; ++frame) {
    match.tick(left, random);
  }
  CHECK(match.turn().aim < -0x400);
  CHECK(match.facing(0) == -0x400 - match.turn().aim);

  // The first opponent's throw: its stone keeps the facing it let go with.
  auto teams = emptyRink();
  teams.at(OpponentTeam).stones.at(0).state = 0;
  teams.at(OpponentTeam).stones.at(0).angle = -0x500;
  teams.at(OpponentTeam).plannedPower = 1000;
  match.setScene(teams, Phase::Aim, OpponentTeam, 0);
  for (std::int32_t frame = 0; frame < FrameCap && match.phase() != Phase::Rolling; ++frame) {
    match.tick({}, random);
  }
  REQUIRE(match.phase() == Phase::Rolling);
  REQUIRE(match.facing(1).has_value());
  CHECK(*match.facing(1) != 0);
  CHECK(match.teams().at(OpponentTeam).stones.at(0).spin == *match.facing(1));
}

TEST_CASE_FIXTURE(
    RinkScene, "aimArrow: 15 dots 200 apart ahead of the thrower, off the walls, while it aims") {
  // KAR_renderAimArrow: states 6 and 7 only; the dots run along the thrower's facing from the
  // stone, mirrored at x = +-0x2EE; one dot is left out, moving down the line every 3 frames.
  holdAtMark();
  start(Phase::Select);
  CurlingButtons confirm;
  confirm.confirmPressed = true;
  match.tick(confirm, random);
  REQUIRE(match.phase() == Phase::Aim);
  match.tick({}, random);
  REQUIRE(match.aimArrow().has_value());
  {
    // Facing 0: straight up the ice (-z) from the stone, 200 a dot.
    const AimArrow& arrow = *match.aimArrow();
    const Point from = placed(PlayerTeam).position;
    for (std::size_t dot = 0; dot < AimDots; ++dot) {
      CAPTURE(dot);
      CHECK(arrow.dots.at(dot).x == from.x);
      CHECK(arrow.dots.at(dot).z == from.z - (200 * static_cast<std::int32_t>(dot + 1)));
      CHECK(arrow.shades.at(dot) >= 0x40);
      CHECK(arrow.shades.at(dot) < 0x40 + 0xBF);
    }
    // The head points along the line: ratan2 of straight up less 0xC00, turned back.
    CHECK(arrow.headTurn == -((dwe::core::original::ratan2(200, 0) - 0xC00) % 0x1000));
  }
  // The gap moves one dot every three frames.
  std::size_t hidden = match.aimArrow()->hidden;
  std::int32_t moves = 0;
  for (std::int32_t frame = 0; frame < 9; ++frame) {
    match.tick({}, random);
    if (match.aimArrow()->hidden != hidden) {
      CHECK(match.aimArrow()->hidden == hidden + 1);
      hidden = match.aimArrow()->hidden;
      ++moves;
    }
  }
  CHECK(moves == 3);

  // Turned hard left the line meets the left wall and comes back.
  CurlingButtons left;
  left.left = true;
  for (std::int32_t frame = 0; frame < 40; ++frame) {
    match.tick(left, random);
  }
  REQUIRE(match.aimArrow().has_value());
  for (const Point& dot : match.aimArrow()->dots) {
    CHECK(dot.x >= -0x2EE);
    CHECK(dot.x <= 0x2EE);
  }
  const auto& dots = match.aimArrow()->dots;
  CHECK(std::ranges::any_of(dots, [&](const Point& dot) { return dot.x > dots.front().x; }));

  // No line once the power gauge runs.
  for (std::int32_t frame = 0; frame < FrameCap && match.phase() != Phase::Power; ++frame) {
    match.tick(confirm, random);
  }
  REQUIRE(match.phase() == Phase::Power);
  CHECK_FALSE(match.aimArrow().has_value());
}

TEST_CASE_FIXTURE(RinkScene,
                  "the rolling sound starts at the release and stops when the rings are read") {
  // KAR_tickMatchState: state 9 keeps playSound2(8, 0)'s voices, state 0xC stops them.
  holdAtMark().angle = Up;
  start(Phase::Release);
  auto events = match.tick({}, random);
  CHECK(Heard{{events.begin(), events.end()}}.has(CurlingEvent::Kind::RollingSound, 8, 0));
  bool stopped = false;
  for (std::int32_t frame = 0; frame < FrameCap && !stopped; ++frame) {
    const Phase before = match.phase();
    events = match.tick({}, random);
    for (const CurlingEvent& event : events) {
      if (event.kind == CurlingEvent::Kind::SoundStop) {
        CHECK(before == Phase::Rings);
        stopped = true;
      }
    }
  }
  CHECK(stopped);
}
