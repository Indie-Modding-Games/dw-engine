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

TEST_CASE("gym.md cancel: holding the original's cancel ends the session with its gains") {
  const GymRules gym = gymRules();
  FakePorts ports;
  CourseRun run = runOf(gym);
  frames(run, ports, 10);
  CHECK(ports.awards == 0);
  // trn_speed.c: POLLED_INPUT & CANCEL_BUTTON: the button held, not a new press, ends it.
  frames(run, ports, 1, GymInput{.cancelHeld = true});
  CHECK(ports.awards == 1);
  REQUIRE(run.countup().has_value());
  // Held on into the box, it does not skip the count (trn_hud.c: a new press only).
  frames(run, ports, 5, GymInput{.cancelHeld = true});
  CHECK_FALSE(run.countup()->done());
}

TEST_CASE("gym.md cancel: without cancel the session runs its 1200 frames") {
  const GymRules gym = gymRules();
  FakePorts ports;
  CourseRun run = runOf(gym);
  frames(run, ports, 1200);
  CHECK(ports.awards == 0);
  frames(run, ports, 2);
  CHECK(ports.awards == 1);
}

TEST_CASE("gym.md cut short: a session cancelled lets its actors go once the award is counted") {
  const GymRules gym = gymRules();
  FakePorts ports;
  CourseRun run = runOf(gym);
  frames(run, ports, 10);
  frames(run, ports, 1, GymInput{.cancel = true});
  frames(run, ports, 400, GymInput{.confirm = true});
  CHECK(ports.awards == 1);
  CHECK(run.finished());
  CHECK(ports.trainings == std::vector<bool>{true, false});
}

TEST_CASE("gym.md watching: the player plays its watch clip and turns to the partner every frame") {
  GymRules gym = gymRules();
  gym.watchAnimation = 10;
  FakePorts ports;
  CourseRun run = runOf(gym);
  frames(run, ports, 5);
  // tamer.c: tamerTickTraining: clip 10 once, then entityLookAtLocation every frame.
  CHECK(ports.tamerClips == std::vector<std::int32_t>{10});
  CHECK(ports.tamerLooks == 5);
}

TEST_CASE("gym.md watching: the brains course leads the player itself (tamerSetState(-1))") {
  GymRules gym = gymRules();
  gym.watchAnimation = 10;
  gym.courses.front().detail = BrainCourse{};
  FakePorts ports;
  CourseRun run = runOf(gym);
  frames(run, ports, 1);
  CHECK(ports.tamerLooks == 0);
  CHECK(std::ranges::find(ports.tamerClips, 10) == ports.tamerClips.end());
}

TEST_CASE("gym.md sounds: no looping voice is left once a session ends, however it ends") {
  // trn_mp.c, trn_def.c and trn2_reward.c: playSound2 at the start, thunkStopSoundMask at the end.
  MpCourse waterfall;
  waterfall.loopSound = 2;
  DefenseCourse log;
  log.loopSound = 4;
  log.swings = {DefenseSwing{.dx = 50, .limit = 50, .push = false}};
  TreadmillCourse treadmill;
  treadmill.loopSound = 14;
  const auto courses =
      std::array{CourseDetail{waterfall}, CourseDetail{log}, CourseDetail{treadmill}};
  for (const CourseDetail& detail : courses) {
    for (const bool cancelled : {false, true}) {
      GymRules gym = gymRules();
      gym.courses.front().detail = detail;
      gym.courses.front().cycleFrames = 60;
      FakePorts ports;
      CourseRun run = runOf(gym);
      frames(run, ports, 5);
      CHECK(ports.loops >= 1);
      frames(run, ports, 400, GymInput{.cancelHeld = cancelled});
      CHECK(run.finished());
      CHECK(ports.playing.empty());
    }
  }
}
