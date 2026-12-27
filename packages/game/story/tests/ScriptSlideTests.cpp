#include <ScriptMotion.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <functional>

#include "MotionFloor.hpp"

namespace {

using namespace dwe::game::story;
using namespace dwe::game::story::tests;

constexpr std::int64_t Boss = 10;
constexpr glm::vec3 BossStart{-4000.0F, 0.0F, 600.0F};

// mgen06's boss on the floor, and its order (script 194, section 0x35): entity_move_to(10, -4562,
// 41, 20).
struct BossFloor {
  Floor floor;
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};

  explicit BossFloor(glm::vec3 start) { floor.actors[Boss] = {.slot = 7, .position = start}; }
  void slide() { motion.slides().moveTo(Boss, -4562, 41, 20); }
  [[nodiscard]] std::function<bool()> done() { return motion.waits().waitFor(Boss); }
};

} // namespace

TEST_CASE("a move to a point ordered while another runs goes on with that one's step") {
  // mgen06's boss (script 194, section 0x35): play_animation(10, 28), entity_move_to(10, -4562,
  // 41, 20), delay(20), and again. Measured in the original: the second order comes while the
  // first slide is still on its way, and the slide goes on with the first step (-107, -12 there)
  // until it is past the point (tamer.c: tickEntityMoveTo keeps one step, MOVE_TO_DELTA_X/Z, while
  // PREVIOUS_CAMERA_POS_INITIALIZED is set). Taking a new step from where it stands would make a
  // short one that the clip's own steps beat, and wait_for_entity(10) would never end.
  BossFloor boss{BossStart};
  Floor& floor = boss.floor;
  ScriptMotion& motion = boss.motion;
  boss.slide();
  runFrames(motion, floor, 11);
  // Whole units, divided toward zero: (-562 / 20, -641 / 20).
  CHECK(floor.actors[Boss].velocity.x * FrameSeconds == doctest::Approx(-28.0F));
  CHECK(floor.actors[Boss].velocity.z * FrameSeconds == doctest::Approx(-32.0F));
  boss.slide();
  const auto done = boss.done();
  int frame = 0;
  for (; frame < 40 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
    // The clip's own steps carry it on past the point once it is nearly there.
    floor.actors[Boss].position.x -= 60.0F;
  }
  REQUIRE(done());
  CHECK(frame <= 12);
  // The script's z runs the other way: twenty steps of 32 from 600 leave it at -40, short of the
  // point (-41), and the 21st takes it past and leaves it there.
  CHECK(floor.actors[Boss].position.z == doctest::Approx(600.0F - (21.0F * 32.0F)));
}

TEST_CASE("a move to a point ordered after one ended takes a new step") {
  BossFloor boss{BossStart};
  Floor& floor = boss.floor;
  ScriptMotion& motion = boss.motion;
  boss.slide();
  const auto first = boss.done();
  runFrames(motion, floor, 40, first);
  REQUIRE(first());
  floor.actors[Boss].position = {-5487.0F, 0.0F, 47.0F};
  boss.slide();
  motion.scriptFrame();
  // Measured in the original (third order of section 0x35): (925 / 20, 88 / 20) = (46, 4).
  CHECK(floor.actors[Boss].velocity.x * FrameSeconds == doctest::Approx(46.0F));
  CHECK(floor.actors[Boss].velocity.z * FrameSeconds == doctest::Approx(-4.0F));
}

TEST_CASE("a move to a point closer than its count ends at once where it stands") {
  // tickEntityMoveTo's step is 0 on an axis shorter than the count, and a 0 step is there once
  // at or past the point the way up. It sets the axis on the point, but the animation puts it
  // back where it stands on its next tick (anim.c: applyRootMomentum).
  BossFloor boss{{-4552.0F, 0.0F, -41.0F}};
  ScriptMotion& motion = boss.motion;
  boss.slide();
  const auto done = boss.done();
  motion.scriptFrame();
  CHECK_FALSE(done());
  motion.scriptFrame();
  REQUIRE(done());
  CHECK(boss.floor.actors[Boss].position.x == -4552.0F);
}

TEST_CASE("a move to a point ends where the step that takes it past the point leaves it") {
  // The item shop keeper with the crate as the town's market opens (script 163, map entry):
  // entity_move_to(7, -1232, 2903, 10) from (225, -143). Measured in the original: steps of
  // (-1457 / 10, 3046 / 10) = (-145, 304) and it stops at (-1370, 3201), eleven steps on, not on
  // the point: tickEntityMoveTo sets each axis on the point once past it, but the animation's own
  // position, which the step moved too, overwrites it on its next tick (anim.c:
  // applyRootMomentum).
  constexpr std::int64_t Keeper = 7;
  Floor floor;
  floor.actors[Keeper] = {.slot = 4, .position = {225.0F, 0.0F, 143.0F}};
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.slides().moveTo(Keeper, -1232, 2903, 10);
  const auto done = motion.waits().waitFor(Keeper);
  const int frame = runFrames(motion, floor, 40, done);
  REQUIRE(done());
  CHECK(frame == 12);
  CHECK(floor.actors[Keeper].position.x == doctest::Approx(-1370.0F));
  CHECK(floor.actors[Keeper].position.z == doctest::Approx(-3201.0F)); // z runs the other way
}

TEST_CASE("a move to an axis position ends where the step that takes it past leaves it") {
  // tickEntityMoveToAxis sets the axis on the position the same way, and the animation puts it
  // back where the step left it.
  constexpr std::int64_t Keeper = 7;
  Floor floor;
  floor.actors[Keeper] = {.slot = 4, .position = {225.0F, 0.0F, 0.0F}};
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.slides().moveToAxis(Keeper, -1232, 0, 10);
  const auto done = runMoveOf(motion, floor, Keeper, 40);
  REQUIRE(done());
  CHECK(floor.actors[Keeper].position.x == doctest::Approx(225.0F - (11.0F * 145.0F)));
}

TEST_CASE("a move to a point still ends on its own count when nothing holds it back") {
  BossFloor boss{BossStart};
  Floor& floor = boss.floor;
  ScriptMotion& motion = boss.motion;
  boss.slide();
  const auto done = boss.done();
  const int frame = runFrames(motion, floor, 200, done);
  REQUIRE(done());
  CHECK(frame <= 23);
}

TEST_CASE("the camera's pan to the player starts where the player stands and holds its slot") {
  // start_battle after a victory (script_interp.c:1949): SCRIPT_MOVEMENT[10] pans to entity 0xFD
  // in 10 frames; checkCameraMovement starts it on the first frame and frees the slot on the frame
  // after the pan is over.
  Floor floor;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {126.0F, 0.0F, -949.0F}};
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.scene().cameraToCharacter(PlayerScriptId, 10);
  CHECK(motion.cameraMoving());
  motion.scriptFrame();
  floor.panning = true;
  REQUIRE(floor.pans.size() == 1);
  CHECK(floor.pans[0].first == glm::vec3{126.0F, 0.0F, -949.0F});
  CHECK(floor.pans[0].second == doctest::Approx(10.0F * FrameSeconds));
  motion.scriptFrame();
  CHECK(motion.cameraMoving());
  floor.panning = false;
  motion.scriptFrame();
  CHECK_FALSE(motion.cameraMoving());
  CHECK(floor.pans.size() == 1);
}

TEST_CASE("a move to a point whose step rounds to zero on the way up still ends") {
  constexpr std::int64_t Walker = 10;
  Floor floor;
  floor.actors[Walker] = {.slot = 7, .position = {-4570.0F, 0.0F, -60.0F}};
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.slides().moveTo(Walker, -4562, 41, 20);
  const auto done = runMoveOf(motion, floor, Walker, 10);
  REQUIRE(done());
  CHECK(floor.actors[Walker].velocity == glm::vec3{0.0F});

  floor.actors[Walker].position = {-4570.0F, 0.0F, 0.0F};
  motion.slides().moveToAxis(Walker, -4562, 0, 20);
  const auto alongAxis = motion.waits().waitFor(Walker);
  runFrames(motion, floor, 10, alongAxis);
  REQUIRE(alongAxis());
}

TEST_CASE("a fall goes faster every frame and ends exactly on its floor") {
  BossFloor boss{BossStart};
  boss.motion.slides().fall(Boss, 1000.0F, 4000.0F);
  const auto done = boss.done();
  float height = BossStart.y;
  float last = 0.0F;
  int frame = 0;
  for (; frame < 60 && !done(); ++frame) {
    boss.motion.scriptFrame();
    boss.floor.step();
    const float now = boss.floor.actors[Boss].position.y;
    CHECK(now <= height);
    if (now > -1000.0F && now < height) {
      CHECK(height - now > last);
      last = height - now;
    }
    height = now;
  }
  REQUIRE(done());
  // Seven tenths of a second, against the 0.71 of a fall without steps.
  CHECK(frame <= 24);
  CHECK(boss.floor.actors[Boss].position.y == doctest::Approx(-1000.0F));
  CHECK(boss.floor.actors[Boss].velocity == glm::vec3{0.0F});
}

TEST_CASE("a fall from above ends where the character stood") {
  BossFloor boss{BossStart};
  boss.motion.slides().fallFrom(Boss, 800.0F, 4000.0F);
  CHECK(boss.floor.actors[Boss].position.y == doctest::Approx(800.0F));
  const auto done = boss.done();
  runFrames(boss.motion, boss.floor, 60, done);
  REQUIRE(done());
  CHECK(boss.floor.actors[Boss].position.x == doctest::Approx(BossStart.x));
  CHECK(boss.floor.actors[Boss].position.y == doctest::Approx(BossStart.y));
}
