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

TEST_CASE("gym.md sites: routine 7 picks the course of the map the player is on") {
  GymRules gym = gymRules();
  CourseRules savanna = gym.courses.front();
  savanna.map = "gias09";
  savanna.choice = 2;
  savanna.gains = "speed_alt";
  gym.courses.front().choice = 2;
  gym.courses.push_back(savanna);
  // script_interp.c:1682: the same choice is another course on another training map.
  REQUIRE(gym.courseOfChoice("gias09", 2) != nullptr);
  CHECK(gym.courseOfChoice("gias09", 2)->gains == "speed_alt");
  CHECK(gym.courseOfChoice("trai00", 2)->map == "trai00");
  CHECK(gym.courseOfChoice("gias09", 0) == nullptr);
  CHECK(gym.findCourse("twna01", "speed") == nullptr);
  CHECK(gym.hasMap("gias09"));
}

TEST_CASE("gym.md sites: the savanna's laps start again along z (trn_speed.c, instance 6)") {
  GymRules gym = gymRules();
  gym.courses.front().detail = SpeedCourse{
      .facing = 0, .runAnimation = 4, .lapFrames = 60, .restartAxis = Axis::Z, .restart = 2000};
  FakePorts ports;
  ports.onScreen = false;
  CourseRun run = runOf(gym);
  frames(run, ports, 62);
  REQUIRE_FALSE(ports.placed.empty());
  CHECK(ports.placed.front() == std::pair{Axis::Z, 2000});
}

TEST_CASE("gym.md clip: the speed course lets the run clip carry the partner, never held") {
  // trn_speed.c: state 2 never sets animFlag 2, so the clip's root motion alone moves it; a lap
  // (every 60 frames off screen) puts it back and starts the run clip again.
  GymRules gym = gymRules();
  gym.courses.front().detail = SpeedCourse{
      .facing = 0, .runAnimation = 4, .lapFrames = 60, .restartAxis = Axis::X, .restart = -3000};
  FakePorts ports;
  ports.onScreen = false;
  CourseRun run = runOf(gym);
  int held = 0;
  for (int frame = 0; frame < 600; ++frame) {
    frames(run, ports, 1);
    held += ports.partnerHeld ? 1 : 0;
  }
  CHECK(held == 0);
  REQUIRE(ports.placed.size() >= 9);
  CHECK(ports.placed.front() == std::pair{Axis::X, -3000});
  // The first run clip, then one per lap.
  CHECK(std::ranges::count(ports.partnerClips, 4) ==
        static_cast<std::ptrdiff_t>(ports.placed.size()) + 1);
}

TEST_CASE("gym.md sites: the treadmill runs in place, loops its sound and leaves to its spot") {
  using dwe::game::gym::TreadmillCourse;
  GymRules gym = gymRules();
  gym.courses.front().detail = TreadmillCourse{.waypoint = {.x = 247, .z = 550},
                                               .facing = 2640,
                                               .runAnimation = 4,
                                               .loopSound = 14,
                                               .shown = {.first = 56, .count = 3},
                                               .leaveSpot = {.x = 247, .z = 965}};
  FakePorts ports;
  CourseRun run = runOf(gym);
  frames(run, ports, 1300);
  CHECK(ports.loops == 1);
  CHECK(ports.stops == 1);
  // The count and the rest, then the walk off to (0xf7, 0x3c5), not to the tamer.
  frames(run, ports, 400, GymInput{.confirm = true});
  CHECK(run.finished());
  REQUIRE_FALSE(ports.walkedTo.empty());
  CHECK(ports.walkedTo.back() == std::optional{Point{.x = 247, .z = 965}});
}

TEST_CASE("gym.md sites: only the falling frames count towards the ice's defense session") {
  using dwe::game::gym::DefenseDropCourse;
  GymRules gym = gymRules();
  gym.courses.front().detail = DefenseDropCourse{.workAnimation = 37,
                                                 .falling = {.first = 14, .count = 1},
                                                 .drop = 40,
                                                 .untilRow = 200,
                                                 .hit = {.first = 33, .count = 1},
                                                 .particles = {},
                                                 .hitSound = 16,
                                                 .recoverFrames = 30};
  FakePorts ports;
  CourseRun run = runOf(gym);
  // A drop of 5 frames (0 to 200 by 40) and 30 to recover: 1200 falling frames take 240 drops.
  frames(run, ports, 2 + 1200);
  CHECK(ports.awards == 0);
  CHECK(ports.restarts.size() >= 30);
}

TEST_CASE("gym.md sites: an offense hit swaps the objects and undoes it 46 frames later") {
  using dwe::game::gym::OffenseCourse;
  using dwe::game::gym::OffenseSwap;
  GymRules gym = gymRules();
  gym.defaultPunch = {.animation = 46, .frames = 10};
  OffenseCourse offense;
  offense.hitSound = 16;
  offense.swap = OffenseSwap{.hitShown = {.first = 43, .count = 30},
                             .hitHidden = {.first = 39, .count = 4},
                             .hitRestarted = {.first = 43, .count = 43},
                             .undoShown = {.first = 39, .count = 4},
                             .undoHidden = {.first = 43, .count = 30},
                             .frames = 46};
  gym.courses.front().detail = offense;
  FakePorts ports;
  CourseRun run = runOf(gym);
  // Two frames to arrive, ten to the hit.
  frames(run, ports, 12);
  CHECK(ports.shows == std::vector<std::pair<std::int32_t, bool>>{{39, false}, {43, true}});
  CHECK(ports.restarts == std::vector<std::int32_t>{43});
  frames(run, ports, 46);
  CHECK(ports.shows.size() == 4);
  CHECK(ports.shows.at(2) == std::pair<std::int32_t, bool>{39, true});
  CHECK(ports.shows.at(3) == std::pair<std::int32_t, bool>{43, false});
}

TEST_CASE("gym.md sites: the second battlefield holds every punch, the savanna only the first") {
  using dwe::game::gym::OffenseCourse;
  using dwe::game::gym::OffenseSwap;
  for (const bool holdEachPunch : {true, false}) {
    GymRules gym = gymRules();
    gym.defaultPunch = {.animation = 46, .frames = 10};
    OffenseCourse offense;
    OffenseSwap swap;
    swap.frames = 46;
    swap.holdEachPunch = holdEachPunch;
    offense.swap = swap;
    gym.courses.front().detail = offense;
    FakePorts ports;
    CourseRun run = runOf(gym);
    // Arrive, punch (10), swap (46): the second punch starts; one more frame into it.
    frames(run, ports, 2 + 10 + 46 + 1);
    CHECK(ports.partnerHeld == holdEachPunch);
  }
}
