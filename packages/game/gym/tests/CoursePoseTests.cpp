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

TEST_CASE("gym.md HP: the push plays in place but for one frame on each beat (trn_hp.c)") {
  using dwe::game::gym::HpCourse;
  GymRules gym = gymRules();
  HpCourse hp;
  hp.facing = 2560;
  hp.workAnimation = 27;
  hp.beatFrames = 120;
  hp.beatSoundEvery = 10;
  gym.courses.front().detail = hp;
  FakePorts ports;
  CourseRun run = runOf(gym);
  // One frame to start, one to arrive and start the push.
  frames(run, ports, 2);
  CHECK_FALSE(ports.partnerHeld);
  // The session's frames 0 to 1198 (the 1200th ends it and starts the done clip): animFlag 2 is
  // cleared on frames 0, 120, ..., 1080 only.
  int free = 0;
  for (int counter = 0; counter < 1199; ++counter) {
    frames(run, ports, 1);
    CHECK(ports.partnerHeld == (counter % 120 != 0));
    free += ports.partnerHeld ? 0 : 1;
  }
  CHECK(free == 10);
}

TEST_CASE("gym.md offense: the punches play in place, the first one too (trn_off.c)") {
  using dwe::game::gym::OffenseCourse;
  GymRules gym = gymRules();
  gym.defaultPunch = {.animation = 46, .frames = 10};
  OffenseCourse offense;
  offense.swingFrames = 41;
  gym.courses.front().detail = offense;
  FakePorts ports;
  CourseRun run = runOf(gym);
  // Arrived: the first punch is held from its first frame.
  frames(run, ports, 2);
  CHECK(ports.partnerHeld);
  // Through the punch and the bag's swing, the punch stays held; a new punch is held from the
  // frame after it starts.
  int free = 0;
  for (int frame = 0; frame < 200; ++frame) {
    frames(run, ports, 1);
    free += ports.partnerHeld ? 0 : 1;
  }
  CHECK(free <= 4);
  CHECK(ports.partnerHeld);
}

TEST_CASE("gym.md MP: the lit water drops to 20 pixels above the partner's head row") {
  // trn_mp.c: moveMapObjects(.., 0, screen.vy - 0x14), screen from getDrawPosition of the head.
  MpCourse waterfall;
  waterfall.objects = ObjectGroup{.first = 164, .count = 8};
  waterfall.headLift = 20;
  GymRules gym = gymRules();
  gym.courses.front().detail = waterfall;
  FakePorts ports;
  ports.headRow = 54; // the original's row, measured with the partner under the waterfall
  CourseRun run = runOf(gym);
  frames(run, ports, 4);
  CHECK(ports.row == 34);
}
