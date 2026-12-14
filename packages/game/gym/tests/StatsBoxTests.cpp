#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "GymFakePorts.hpp"

using namespace dwe::game::gym;
using namespace dwe::game::gym::testing;

TEST_CASE("gym.md stats box: it grows five frames, waits 100, then counts a point a frame") {
  using dwe::game::gym::CountRules;
  using dwe::game::gym::StatCountup;
  const CountRules rules{
      .delayFrames = 100, .soundSlot = 0, .sound = 22, .hpMpMax = 9999, .statMax = 999};
  StatCountup countup{rules, {800, 600, 80, 60, 70, 70}, {0, 0, 0, 8, 0, 2}};
  // The creating frame draws the first outline; four more frames grow it, and confirm waits.
  for (int frame = 0; frame < 4; ++frame) {
    CHECK_FALSE(countup.standing());
    countup.finish();
    CHECK_FALSE(countup.tickFrame());
  }
  CHECK(countup.standing());
  CHECK(countup.left()[3] == 8);
  // trn_hud.c: the tick counts the 100 down and the render of the 100th frame counts.
  for (int frame = 0; frame < 99; ++frame) {
    CHECK_FALSE(countup.tickFrame());
  }
  CHECK(countup.tickFrame());
  CHECK(countup.shown()[3] == 61);
  CHECK(countup.left()[3] == 7);
}

TEST_CASE("gym.md stats box: points_per_frame counts several points a frame, capped") {
  using dwe::game::gym::CountRules;
  using dwe::game::gym::StatCountup;
  const CountRules rules{.delayFrames = 1,
                         .soundSlot = 0,
                         .sound = 22,
                         .hpMpMax = 9999,
                         .statMax = 999,
                         .pointsPerFrame = 5};
  StatCountup countup{rules, {800, 600, 80, 997, 70, 70}, {0, 0, 7, 4, 0, 0}};
  for (int frame = 0; frame < 4; ++frame) {
    countup.tickFrame();
  }
  CHECK(countup.tickFrame());
  CHECK(countup.shown()[2] == 85);
  CHECK(countup.left()[2] == 2);
  CHECK(countup.tickFrame());
  CHECK(countup.shown()[2] == 87);
  CHECK(countup.tickFrame());
  CHECK(countup.shown()[3] == 999);
  CHECK(countup.done());
}

TEST_CASE("gym.md stats box: the outline moves a quarter of the way a frame (ui.c)") {
  using dwe::game::gym::BoxRect;
  using dwe::game::gym::GrowingBox;
  GrowingBox box;
  box.open(BoxRect{.x = -3, .y = -20, .w = 10, .h = 10},
           BoxRect{.x = -94, .y = -78, .w = 188, .h = 96});
  box.tickFrame();
  CHECK(box.outline() == BoxRect{.x = -3, .y = -20, .w = 10, .h = 10});
  box.tickFrame();
  // -3 + (-91 / 4), 7 + (87 / 4): whole pixels, truncated.
  CHECK(box.outline() == BoxRect{.x = -25, .y = -34, .w = 53, .h = 31});
  box.tickFrame();
  box.tickFrame();
  box.tickFrame();
  CHECK(box.outline() == BoxRect{.x = -94, .y = -78, .w = 188, .h = 96});
  CHECK(box.standing());
  box.tickFrame();
  CHECK_FALSE(box.outline().has_value());
  box.close();
  for (int frame = 0; frame < 5; ++frame) {
    CHECK_FALSE(box.closed());
    box.tickFrame();
  }
  CHECK(box.outline() == BoxRect{.x = -3, .y = -20, .w = 10, .h = 10});
  CHECK(box.closed());
}
