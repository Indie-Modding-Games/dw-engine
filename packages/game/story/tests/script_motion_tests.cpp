#include <MapDocument.hpp>
#include <ScriptMotion.hpp>

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include "MotionFloor.hpp"

namespace {

using dwe::game::story::MotionRules;
using dwe::game::story::PlayerScriptId;
using dwe::game::story::ScriptMotion;
using dwe::game::story::tests::Floor;
using dwe::game::story::tests::FrameSeconds;
using dwe::game::story::tests::runFrames;
using dwe::game::story::tests::runMoveOf;

constexpr std::int64_t Vegiemon = 6;

} // namespace

TEST_CASE("a turn that takes a walking character's slot stops the walk when it ends") {
  // trop03's Vegiemon (script 15, section 0x33): the player walks off toward (-1024, -1820) and,
  // ten frames later, entity_look_at_entity takes slot 0 to face Vegiemon. tickScriptedMovement
  // starts the player's resting animation when the turn is done, which carries nobody: the
  // player stops there instead of running on into the jungle.
  Floor floor;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {-708.0F, 0.0F, 2323.0F}};
  floor.actors[Vegiemon] = {.slot = 3, .position = {911.0F, 0.0F, 2266.0F}};
  ScriptMotion motion{floor, floor,
                      MotionRules{.frameSeconds = FrameSeconds,
                                  .lookTurnPerFrame = std::numbers::pi_v<float> / 8.0F}};
  motion.walks().walkToWithCamera(PlayerScriptId, -1024, -1820, 1);
  runFrames(motion, floor, 10);
  CHECK(glm::length(floor.actors[PlayerScriptId].velocity) > 0.0F);
  motion.poses().lookAt(PlayerScriptId, Vegiemon);
  const auto done = runMoveOf(motion, floor, PlayerScriptId, 30);
  REQUIRE(done());
  CHECK(floor.actors[PlayerScriptId].velocity == glm::vec3{0.0F});
  CHECK(floor.actors[PlayerScriptId].animation == 0);
  const glm::vec3 stopped = floor.actors[PlayerScriptId].position;
  runFrames(motion, floor, 30);
  CHECK(floor.actors[PlayerScriptId].position == stopped);
}

TEST_CASE("a walk to a character takes its first frame whatever stands ahead") {
  // gias04's ambush (script 70, section 0x33): the partner, standing against the player, walks to
  // the bird it hunts while the player walks off. tickEntityWalkTo's first frame tests no step, as
  // the walk's clip has no momentum yet; from the next a character ahead ends the walk.
  constexpr std::int64_t Prey = 5;
  Floor floor;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {0.0F, 0.0F, 0.0F}};
  floor.actors[Prey] = {.slot = 3, .position = {2000.0F, 0.0F, 0.0F}};
  floor.touching = true;
  ScriptMotion motion{floor, floor,
                      MotionRules{.frameSeconds = FrameSeconds,
                                  .lookTurnPerFrame = std::numbers::pi_v<float> / 8.0F}};
  motion.walks().walkToCharacter(PlayerScriptId, 1, Prey);
  const auto done = motion.waits().waitFor(PlayerScriptId);
  motion.scriptFrame();
  floor.step();
  CHECK_FALSE(done());
  CHECK(glm::length(floor.actors[PlayerScriptId].velocity) > 0.0F);
  motion.scriptFrame();
  floor.step();
  CHECK(done());
  CHECK(floor.actors[PlayerScriptId].velocity == glm::vec3{0.0F});
}

TEST_CASE("a walk faces its point as it starts, before the clip's first step") {
  // The same ambush: the player and the partner face each other when the walks start, and the walk
  // clip's first step must already go toward each walk's point (tickEntityWalkTo faces the target
  // on the walk's first frame), not toward the other one.
  constexpr std::int64_t Prey = 5;
  Floor floor;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {0.0F, 0.0F, 0.0F}, .yaw = 1.0F};
  floor.actors[Prey] = {.slot = 3, .position = {0.0F, 0.0F, -2000.0F}};
  ScriptMotion motion{floor, floor,
                      MotionRules{.frameSeconds = FrameSeconds,
                                  .lookTurnPerFrame = std::numbers::pi_v<float> / 8.0F}};
  motion.walks().walkToCharacter(PlayerScriptId, 1, Prey);
  CHECK(floor.actors[PlayerScriptId].yaw ==
        doctest::Approx(dwe::assets::yawOfDirection({0.0F, 0.0F, -1.0F})));
  motion.walks().walkTo(PlayerScriptId, 2000, 0, 1);
  CHECK(floor.actors[PlayerScriptId].yaw ==
        doctest::Approx(dwe::assets::yawOfDirection({1.0F, 0.0F, 0.0F})));
}

TEST_CASE("a walk at a point on its cell's corner from outside the cell stops on the point") {
  // mgen13's way into the back dimension (script 63, section 0x3c): after the fixed fight the
  // boss walks back to (-100, 800) from wherever the fight left it. That point is its cell's
  // corner, and from below and to the right the walk crosses the corner without ever being in the
  // cell (tickEntityWalkTo ends on the cell only): back and forth for ever, and wait_for_entity(6)
  // never ended. The original's whole-unit steps land in the cell after a few passes.
  constexpr std::int64_t Walker = 6;
  Floor floor;
  floor.actors[Walker] = {.slot = 3, .position = {-500.0F, 0.0F, -24.0F}};
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.walks().walkTo(Walker, -100, 800, 0);
  const auto done = runMoveOf(motion, floor, Walker, 120);
  REQUIRE(done());
  CHECK(floor.actors[Walker].position.x == doctest::Approx(-100.0F));
  CHECK(floor.actors[Walker].position.z == doctest::Approx(-800.0F));
  CHECK(floor.actors[Walker].velocity == glm::vec3{0.0F});
}

TEST_CASE("a walk or run at a point near its cell's edge ends from every side") {
  // The steps' transport in the original's script 162 runs the player to (1507, -2574), 7 units
  // inside its cell. From the top of the steps every 50-unit step overshot out of the cell, and the
  // player turned in place for ever.
  const glm::vec3 point{1507.0F, 0.0F, 2574.0F};
  for (const float speed : {600.0F, 1500.0F}) {
    for (int side = 0; side < 32; ++side) {
      const float angle = static_cast<float>(side) * std::numbers::pi_v<float> / 16.0F;
      Floor floor;
      floor.speed = speed;
      floor.actors[PlayerScriptId] = {
          .slot = 0,
          .position = point + glm::vec3{std::cos(angle), 0.0F, std::sin(angle)} * 400.0F};
      ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
      motion.walks().walkTo(PlayerScriptId, 1507, -2574, speed > 1000.0F ? 1 : 0);
      const auto done = runMoveOf(motion, floor, PlayerScriptId, 120);
      CAPTURE(speed);
      CAPTURE(side);
      REQUIRE(done());
      CHECK(dwe::assets::originalCellAt(floor.actors[PlayerScriptId].position) ==
            dwe::assets::originalCellAt(point));
    }
  }
}

TEST_CASE("a walk still ends as it steps into its point's cell, short of the point") {
  // The common case stays the original's: the walk ends on the first step in the cell.
  constexpr std::int64_t Walker = 6;
  Floor floor;
  floor.actors[Walker] = {.slot = 3, .position = {0.0F, 0.0F, -150.0F}};
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.walks().walkTo(Walker, 340, 150, 0);
  const auto done = runMoveOf(motion, floor, Walker, 120);
  REQUIRE(done());
  CHECK(floor.actors[Walker].position.x == doctest::Approx(300.0F));
}

TEST_CASE("a turn to a character exactly behind picks a way and ends") {
  Floor floor;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {0.0F, 0.0F, 0.0F}};
  floor.actors[Vegiemon] = {.slot = 3, .position = {0.0F, 0.0F, 500.0F}};
  const float facingAway =
      std::remainder(dwe::assets::yawOfDirection({0.0F, 0.0F, 500.0F}) + std::numbers::pi_v<float>,
                     2.0F * std::numbers::pi_v<float>);
  floor.actors[PlayerScriptId].yaw = facingAway;
  ScriptMotion motion{floor, floor,
                      MotionRules{.frameSeconds = FrameSeconds,
                                  .lookTurnPerFrame = std::numbers::pi_v<float> / 8.0F}};
  motion.poses().lookAt(PlayerScriptId, Vegiemon);
  const auto done = motion.waits().waitFor(PlayerScriptId);
  for (int frame = 0; frame < 30 && !done(); ++frame) {
    motion.scriptFrame();
  }
  REQUIRE(done());
  CHECK(floor.actors[PlayerScriptId].yaw ==
        doctest::Approx(dwe::assets::yawOfDirection({0.0F, 0.0F, 500.0F})));
}

TEST_CASE("the player's walks to points by a cell's edge end from every side") {
  std::vector<std::pair<std::int64_t, std::int64_t>> points{
      {93, -1700}, {-1210, -193}, {-1878, 2900}, {-1115, -1503},
      {-996, 694}, {2594, 630},   {64, 1093},    {-243, -614}};
  for (std::int64_t x = 300; x < 400; x += 7) {
    for (std::int64_t z = 300; z < 400; z += 7) {
      points.emplace_back(x, z);
    }
  }
  for (const auto& [x, z] : points) {
    const glm::vec3 point{static_cast<float>(x), 0.0F, static_cast<float>(-z)};
    for (const float speed : {600.0F, 1500.0F}) {
      for (int side = 0; side < 16; ++side) {
        const float angle = static_cast<float>(side) * std::numbers::pi_v<float> / 8.0F;
        Floor floor;
        floor.speed = speed;
        floor.actors[PlayerScriptId] = {
            .slot = 0,
            .position = point + glm::vec3{std::cos(angle), 0.0F, std::sin(angle)} * 330.0F};
        ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
        motion.walks().walkTo(PlayerScriptId, x, z, speed > 1000.0F ? 1 : 0);
        const auto done = runMoveOf(motion, floor, PlayerScriptId, 60);
        CAPTURE(x);
        CAPTURE(z);
        CAPTURE(speed);
        CAPTURE(side);
        REQUIRE(done());
      }
    }
  }
}

TEST_CASE("a partner's walk that never gets there ends on its point after 600 frames") {
  using dwe::game::story::PartnerScriptId;
  Floor floor;
  floor.speed = 0.0F;
  floor.actors[PartnerScriptId] = {.slot = 1, .position = {0.0F, 0.0F, 0.0F}};
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.walks().walkTo(PartnerScriptId, 1000, -1000, 0);
  const auto done = motion.waits().waitFor(PartnerScriptId);
  int frame = 0;
  for (; frame < 700 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  REQUIRE(done());
  CHECK(frame == 601);
  CHECK(floor.actors[PartnerScriptId].position.x == doctest::Approx(1000.0F));
  CHECK(floor.actors[PartnerScriptId].position.z == doctest::Approx(1000.0F));
}

TEST_CASE("a partner whose model has no walk or run walks and runs at its field speed") {
  // tunn01's dirt dump (script 25, section 0x33) with a partner form made from a character model
  // with no moving clip: its walk and run are stand-ins that carry nobody, so the partner stood
  // still and the scene waited on both walks.
  using dwe::game::story::PartnerScriptId;
  Floor floor;
  floor.speed = 0.0F;
  floor.walkFieldSpeed = 452.0F;
  floor.runFieldSpeed = 870.0F;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {-150.0F, 0.0F, -1900.0F}};
  floor.actors[PartnerScriptId] = {.slot = 1, .position = {-1200.0F, 0.0F, -2100.0F}};
  ScriptMotion motion{floor, floor, MotionRules{.frameSeconds = FrameSeconds}};

  motion.walks().walkToCharacter(PartnerScriptId, 1, PlayerScriptId);
  const auto ran = motion.waits().waitFor(PartnerScriptId);
  motion.scriptFrame();
  CHECK(glm::length(floor.actors[PartnerScriptId].velocity) == doctest::Approx(870.0F));
  int frame = 1;
  for (; frame < 120 && !ran(); ++frame) {
    floor.step();
    motion.scriptFrame();
  }
  REQUIRE(ran());

  motion.walks().walkTo(PartnerScriptId, 1200, 1583, 0);
  const auto walked = motion.waits().waitFor(PartnerScriptId);
  motion.scriptFrame();
  CHECK(glm::length(floor.actors[PartnerScriptId].velocity) == doctest::Approx(452.0F));
  for (frame = 1; frame < 240 && !walked(); ++frame) {
    floor.step();
    motion.scriptFrame();
  }
  REQUIRE(walked());
  CHECK(glm::distance(floor.actors[PartnerScriptId].position, glm::vec3{1200.0F, 0.0F, -1583.0F}) <
        100.0F);
}
