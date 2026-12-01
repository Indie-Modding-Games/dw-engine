#include <dwe/assets/map_document.hpp>
#include <dwe/game/story/script_motion.hpp>

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

namespace {

using dwe::game::story::Glide;
using dwe::game::story::MotionRules;
using dwe::game::story::PlayerScriptId;
using dwe::game::story::ScriptActorsPort;
using dwe::game::story::ScriptMotion;

constexpr std::int64_t Vegiemon = 6;
constexpr float FrameSeconds = 1.0F / 30.0F;

// The player and one NPC on an open floor; drive moves a character by its velocity each frame.
class Floor final : public ScriptActorsPort {
public:
  struct Actor {
    std::int64_t slot = 0;
    glm::vec3 position{0.0F};
    float yaw = 0.0F;
    glm::vec3 velocity{0.0F};
    std::int64_t animation = -1;
  };
  std::map<std::int64_t, Actor> actors;
  // What wouldTouchCharacter answers for everyone.
  bool touching = false;
  // Units per second of every walk clip.
  float speed = 900.0F;
  // Units per second the field walks and runs everyone.
  float walkFieldSpeed = 0.0F;
  float runFieldSpeed = 0.0F;
  // The camera's pans asked for (focus, seconds), and whether one is still under way.
  std::vector<std::pair<glm::vec3, float>> pans;
  bool panning = false;

  void step() {
    for (auto& [id, actor] : actors) {
      actor.position += actor.velocity * FrameSeconds;
    }
  }

  [[nodiscard]] std::optional<std::int64_t> slotOf(std::int64_t character) const override {
    const auto found = actors.find(character);
    return found == actors.end() ? std::nullopt : std::optional{found->second.slot};
  }
  [[nodiscard]] glm::vec3 position(std::int64_t character) const override {
    return actors.at(character).position;
  }
  [[nodiscard]] float yaw(std::int64_t character) const override {
    return actors.at(character).yaw;
  }
  void turn(std::int64_t character, float yaw) override { actors.at(character).yaw = yaw; }
  void place(std::int64_t character, glm::vec3 position) override {
    actors.at(character).position = position;
  }
  void drive(std::int64_t character, glm::vec3 velocity, Glide /*glide*/) override {
    actors.at(character).velocity = velocity;
  }
  void animate(std::int64_t character, std::int64_t animation) override {
    actors.at(character).animation = animation;
  }
  [[nodiscard]] float groundSpeed(std::int64_t /*character*/,
                                  std::int64_t /*animation*/) const override {
    return speed;
  }
  [[nodiscard]] float fieldSpeed(std::int64_t /*character*/, bool running) const override {
    return running ? runFieldSpeed : walkFieldSpeed;
  }
  [[nodiscard]] bool wouldTouchCharacter(std::int64_t /*character*/) const override {
    return touching;
  }
  void panCamera(glm::vec3 focus, float seconds) override { pans.emplace_back(focus, seconds); }
  [[nodiscard]] bool cameraPanning() const override { return panning; }
  void shiftCamera(glm::vec3 /*by*/) override {}
  void resetOrigin(std::int64_t /*character*/) override {}
  [[nodiscard]] bool turnMapObject(std::int64_t /*object*/, std::int64_t /*direction*/) override {
    return true;
  }
  [[nodiscard]] std::optional<glm::ivec2>
  mapSpritePosition(std::int64_t /*object*/) const override {
    return std::nullopt;
  }
  void placeMapSprite(std::int64_t /*object*/, glm::ivec2 /*position*/) override {}
};

} // namespace

TEST_CASE("a turn that takes a walking character's slot stops the walk when it ends") {
  // trop03's Vegiemon (script 15, section 0x33): the player walks off toward (-1024, -1820) and,
  // ten frames later, entity_look_at_entity takes slot 0 to face Vegiemon. tickScriptedMovement
  // starts the player's resting animation when the turn is done, which carries nobody: the
  // player stops there instead of running on into the jungle.
  Floor floor;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {-708.0F, 0.0F, 2323.0F}};
  floor.actors[Vegiemon] = {.slot = 3, .position = {911.0F, 0.0F, 2266.0F}};
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds,
                                         .lookTurnPerFrame = std::numbers::pi_v<float> / 8.0F}};
  motion.walkToWithCamera(PlayerScriptId, -1024, -1820, 1);
  for (int frame = 0; frame < 10; ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  CHECK(glm::length(floor.actors[PlayerScriptId].velocity) > 0.0F);
  motion.lookAt(PlayerScriptId, Vegiemon);
  const auto done = motion.waitFor(PlayerScriptId);
  for (int frame = 0; frame < 30 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  REQUIRE(done());
  CHECK(floor.actors[PlayerScriptId].velocity == glm::vec3{0.0F});
  CHECK(floor.actors[PlayerScriptId].animation == 0);
  const glm::vec3 stopped = floor.actors[PlayerScriptId].position;
  for (int frame = 0; frame < 30; ++frame) {
    motion.scriptFrame();
    floor.step();
  }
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds,
                                         .lookTurnPerFrame = std::numbers::pi_v<float> / 8.0F}};
  motion.walkToCharacter(PlayerScriptId, 1, Prey);
  const auto done = motion.waitFor(PlayerScriptId);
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds,
                                         .lookTurnPerFrame = std::numbers::pi_v<float> / 8.0F}};
  motion.walkToCharacter(PlayerScriptId, 1, Prey);
  CHECK(floor.actors[PlayerScriptId].yaw ==
        doctest::Approx(dwe::assets::yawOfDirection({0.0F, 0.0F, -1.0F})));
  motion.walkTo(PlayerScriptId, 2000, 0, 1);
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.walkTo(Walker, -100, 800, 0);
  const auto done = motion.waitFor(Walker);
  for (int frame = 0; frame < 120 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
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
      ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
      motion.walkTo(PlayerScriptId, 1507, -2574, speed > 1000.0F ? 1 : 0);
      const auto done = motion.waitFor(PlayerScriptId);
      for (int frame = 0; frame < 120 && !done(); ++frame) {
        motion.scriptFrame();
        floor.step();
      }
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.walkTo(Walker, 340, 150, 0);
  const auto done = motion.waitFor(Walker);
  for (int frame = 0; frame < 120 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  REQUIRE(done());
  CHECK(floor.actors[Walker].position.x == doctest::Approx(300.0F));
}

TEST_CASE("a move to a point ordered while another runs goes on with that one's step") {
  // mgen06's boss (script 194, section 0x35): play_animation(10, 28), entity_move_to(10, -4562,
  // 41, 20), delay(20), and again. Measured in the original: the second order comes while the
  // first slide is still on its way, and the slide goes on with the first step (-107, -12 there)
  // until it is past the point (tamer.c: tickEntityMoveTo keeps one step, MOVE_TO_DELTA_X/Z, while
  // PREVIOUS_CAMERA_POS_INITIALIZED is set). Taking a new step from where it stands would make a
  // short one that the clip's own steps beat, and wait_for_entity(10) would never end.
  constexpr std::int64_t Boss = 10;
  Floor floor;
  floor.actors[Boss] = {.slot = 7, .position = {-4000.0F, 0.0F, 600.0F}};
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.moveTo(Boss, -4562, 41, 20);
  for (int frame = 0; frame < 11; ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  // Whole units, divided toward zero: (-562 / 20, -641 / 20).
  CHECK(floor.actors[Boss].velocity.x * FrameSeconds == doctest::Approx(-28.0F));
  CHECK(floor.actors[Boss].velocity.z * FrameSeconds == doctest::Approx(-32.0F));
  motion.moveTo(Boss, -4562, 41, 20);
  const auto done = motion.waitFor(Boss);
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
  constexpr std::int64_t Boss = 10;
  Floor floor;
  floor.actors[Boss] = {.slot = 7, .position = {-4000.0F, 0.0F, 600.0F}};
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.moveTo(Boss, -4562, 41, 20);
  const auto first = motion.waitFor(Boss);
  for (int frame = 0; frame < 40 && !first(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  REQUIRE(first());
  floor.actors[Boss].position = {-5487.0F, 0.0F, 47.0F};
  motion.moveTo(Boss, -4562, 41, 20);
  motion.scriptFrame();
  // Measured in the original (third order of section 0x35): (925 / 20, 88 / 20) = (46, 4).
  CHECK(floor.actors[Boss].velocity.x * FrameSeconds == doctest::Approx(46.0F));
  CHECK(floor.actors[Boss].velocity.z * FrameSeconds == doctest::Approx(-4.0F));
}

TEST_CASE("a move to a point closer than its count ends at once where it stands") {
  // tickEntityMoveTo's step is 0 on an axis shorter than the count, and a 0 step is there once
  // at or past the point the way up. It sets the axis on the point, but the animation puts it
  // back where it stands on its next tick (anim.c: applyRootMomentum).
  constexpr std::int64_t Boss = 10;
  Floor floor;
  floor.actors[Boss] = {.slot = 7, .position = {-4552.0F, 0.0F, -41.0F}};
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.moveTo(Boss, -4562, 41, 20);
  const auto done = motion.waitFor(Boss);
  motion.scriptFrame();
  CHECK_FALSE(done());
  motion.scriptFrame();
  REQUIRE(done());
  CHECK(floor.actors[Boss].position.x == -4552.0F);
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.moveTo(Keeper, -1232, 2903, 10);
  const auto done = motion.waitFor(Keeper);
  int frame = 0;
  for (; frame < 40 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.moveToAxis(Keeper, -1232, 0, 10);
  const auto done = motion.waitFor(Keeper);
  for (int frame = 0; frame < 40 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  REQUIRE(done());
  CHECK(floor.actors[Keeper].position.x == doctest::Approx(225.0F - (11.0F * 145.0F)));
}

TEST_CASE("a move to a point still ends on its own count when nothing holds it back") {
  constexpr std::int64_t Boss = 10;
  Floor floor;
  floor.actors[Boss] = {.slot = 7, .position = {-4000.0F, 0.0F, 600.0F}};
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.moveTo(Boss, -4562, 41, 20);
  const auto done = motion.waitFor(Boss);
  int frame = 0;
  for (; frame < 200 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  REQUIRE(done());
  CHECK(frame <= 23);
}

TEST_CASE("the camera's pan to the player starts where the player stands and holds its slot") {
  // start_battle after a victory (script_interp.c:1949): SCRIPT_MOVEMENT[10] pans to entity 0xFD
  // in 10 frames; checkCameraMovement starts it on the first frame and frees the slot on the frame
  // after the pan is over.
  Floor floor;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {126.0F, 0.0F, -949.0F}};
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.cameraToCharacter(PlayerScriptId, 10);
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.moveTo(Walker, -4562, 41, 20);
  const auto done = motion.waitFor(Walker);
  for (int frame = 0; frame < 10 && !done(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  REQUIRE(done());
  CHECK(floor.actors[Walker].velocity == glm::vec3{0.0F});

  floor.actors[Walker].position = {-4570.0F, 0.0F, 0.0F};
  motion.moveToAxis(Walker, -4562, 0, 20);
  const auto alongAxis = motion.waitFor(Walker);
  for (int frame = 0; frame < 10 && !alongAxis(); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  REQUIRE(alongAxis());
}

TEST_CASE("a turn to a character exactly behind picks a way and ends") {
  Floor floor;
  floor.actors[PlayerScriptId] = {.slot = 0, .position = {0.0F, 0.0F, 0.0F}};
  floor.actors[Vegiemon] = {.slot = 3, .position = {0.0F, 0.0F, 500.0F}};
  const float facingAway =
      std::remainder(dwe::assets::yawOfDirection({0.0F, 0.0F, 500.0F}) + std::numbers::pi_v<float>,
                     2.0F * std::numbers::pi_v<float>);
  floor.actors[PlayerScriptId].yaw = facingAway;
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds,
                                         .lookTurnPerFrame = std::numbers::pi_v<float> / 8.0F}};
  motion.lookAt(PlayerScriptId, Vegiemon);
  const auto done = motion.waitFor(PlayerScriptId);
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
        ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
        motion.walkTo(PlayerScriptId, x, z, speed > 1000.0F ? 1 : 0);
        const auto done = motion.waitFor(PlayerScriptId);
        for (int frame = 0; frame < 60 && !done(); ++frame) {
          motion.scriptFrame();
          floor.step();
        }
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};
  motion.walkTo(PartnerScriptId, 1000, -1000, 0);
  const auto done = motion.waitFor(PartnerScriptId);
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
  ScriptMotion motion{floor, MotionRules{.frameSeconds = FrameSeconds}};

  motion.walkToCharacter(PartnerScriptId, 1, PlayerScriptId);
  const auto ran = motion.waitFor(PartnerScriptId);
  motion.scriptFrame();
  CHECK(glm::length(floor.actors[PartnerScriptId].velocity) == doctest::Approx(870.0F));
  int frame = 1;
  for (; frame < 120 && !ran(); ++frame) {
    floor.step();
    motion.scriptFrame();
  }
  REQUIRE(ran());

  motion.walkTo(PartnerScriptId, 1200, 1583, 0);
  const auto walked = motion.waitFor(PartnerScriptId);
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
