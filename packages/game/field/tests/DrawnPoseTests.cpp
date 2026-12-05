#include <Field.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <vector>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

namespace {

// A field on the room with NPC 3 standing at world (600, 0).
struct NpcField {
  NpcField() {
    MapDocument map = roomMap("room");
    const std::size_t slot = addNpc(map, 600.0F, 0.0F, 3);
    field.enterMapAt(map, at(0.0F, 0.0F));
    REQUIRE(spawnNpc(field, slot));
  }

  scene::World world;
  Field field{world, originalRules()};
};

} // namespace

TEST_CASE_FIXTURE(RoomField, "the player and the partner are drawn gliding over a frame's ticks") {
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 4.0F * Tick); // the press's frame and the first step's
  const scene::Entity player = field.actors().host().entity();
  REQUIRE(field.actors().host().state().position.x == doctest::Approx(50.0F));
  // The step's tick draws from where the last frame left it to a third of the way.
  CHECK(field.actors().timing().drawnPose(player, 0.0F).position.x == doctest::Approx(0.0F));
  CHECK(field.actors().timing().drawnPose(player, 1.0F).position.x ==
        doctest::Approx(50.0F / 3.0F));
  field.tick(Tick);
  CHECK(field.actors().timing().drawnPose(player, 0.5F).position.x == doctest::Approx(25.0F));
  field.tick(Tick);
  CHECK(field.actors().timing().drawnPose(player, 1.0F).position.x == doctest::Approx(50.0F));
  // Settling (a tick the field does not run) draws it where it stands.
  field.actors().timing().settle();
  CHECK(field.actors().timing().drawnPose(player, 0.0F).position.x == doctest::Approx(50.0F));
  // Anything else that moves it is drawn as the scene draws a tick.
  field.tick(Tick);
  field.actors().spacing().placeAt(player, {300.0F, 0.0F, 0.0F}, 0.0F);
  CHECK(field.actors().timing().drawnPose(player, 0.5F).position.x == doctest::Approx(300.0F));
}

TEST_CASE_FIXTURE(RoomField,
                  "the game's ticks, each starting with settle, keep the frame's glide going") {
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  // As PlaySession::tick: settle, then the field's tick.
  const auto gameTick = [&] {
    field.actors().timing().settle();
    field.tick(Tick);
  };
  for (int i = 0; i < 4; ++i) {
    gameTick(); // the press's frame and the first step's
  }
  const scene::Entity player = field.actors().host().entity();
  const scene::Entity partner = field.actors().partner().entity();
  REQUIRE(field.actors().host().state().position.x == doctest::Approx(50.0F));
  // Drawn at 120 Hz over three frames of steps: the same advance every draw, 50 a frame of 1/20 s.
  std::vector<float> drawn;
  for (int i = 0; i < 9; ++i) {
    drawn.push_back(field.actors().timing().drawnPose(player, 0.0F).position.x);
    drawn.push_back(field.actors().timing().drawnPose(player, 0.5F).position.x);
    gameTick();
  }
  for (std::size_t i = 1; i < drawn.size(); ++i) {
    CHECK(drawn[i] - drawn[i - 1] == doctest::Approx(50.0F / 6.0F));
  }
  // The partner follows and glides the same way: no draw stands still between two of its steps.
  std::vector<glm::vec3> partnerDrawn;
  std::vector<glm::vec3> partnerAt;
  for (int i = 0; i < 90; ++i) {
    gameTick();
    partnerDrawn.push_back(field.actors().timing().drawnPose(partner, 0.0F).position);
    partnerAt.push_back(world.registry().get<scene::Transform>(partner).position);
  }
  int walking = 0;
  for (std::size_t i = 0; i + 3 < partnerAt.size(); ++i) {
    if (partnerAt[i + 3] != partnerAt[i] && partnerAt[i] != partnerAt[0]) {
      ++walking;
      CHECK(glm::distance(partnerDrawn[i + 1], partnerDrawn[i]) > 1.0F);
    }
  }
  CHECK(walking > 30);
  // A tick without the field's (a menu) draws everybody where they stand and ends the glides.
  field.actors().timing().settle();
  CHECK(field.actors().timing().drawnPose(player, 0.5F).position.x ==
        doctest::Approx(field.actors().host().state().position.x));
  field.actors().timing().settle();
  field.tick(Tick);
  CHECK(field.actors().timing().drawnPose(player, 0.0F).position.x ==
        doctest::Approx(field.actors().host().state().position.x));
}

TEST_CASE("with smooth motion off the characters are drawn where their tick left them") {
  scene::World world;
  Field field{world, originalRules()};
  CHECK(field.actors().timing().smoothMotion());
  field.actors().timing().smoothMotion() = false;
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
  field.actors().host().setInput({.stick = {1.0F, 0.0F}, .run = true});
  run(field, 4.0F * Tick);
  const scene::Entity player = field.actors().host().entity();
  // The step's tick: the whole step at once, whatever the alpha, as the original's frame.
  CHECK(field.actors().timing().drawnPose(player, 0.0F).position.x == doctest::Approx(50.0F));
  CHECK(field.actors().timing().drawnPose(player, 0.5F).position.x == doctest::Approx(50.0F));
  field.tick(Tick);
  CHECK(field.actors().timing().drawnPose(player, 0.5F).position.x == doctest::Approx(50.0F));
  // The logic is the same either way.
  run(field, 2.0F * Tick);
  CHECK(field.actors().host().state().position.x == doctest::Approx(100.0F));
}

TEST_CASE_FIXTURE(NpcField, "a script's jump is drawn at once, its small moves over the tick") {
  field.stage().holds().holdForScript(true);
  field.tick(Tick);
  const scene::Entity npc = *field.npcs().roster().entityOf(3);
  const auto& transform = world.registry().get<scene::Transform>(npc);
  field.stage().script().place(npc, {610.0F, 0.0F, 0.0F});
  CHECK(transform.previousPosition.x == doctest::Approx(600.0F));
  field.tick(Tick);
  field.stage().script().place(npc, {-600.0F, 0.0F, 0.0F});
  CHECK(transform.previousPosition == transform.position);
  field.stage().script().turn(npc, 0.01F);
  CHECK(transform.previousYaw != transform.yaw);
  field.tick(Tick);
  field.stage().script().turn(npc, Pi);
  CHECK(transform.previousYaw == transform.yaw);
  // The player turns to the partner at once.
  field.actors().playerFacePartner();
  const auto& player = world.registry().get<scene::Transform>(field.actors().host().entity());
  CHECK(player.previousYaw == player.yaw);
}

TEST_CASE_FIXTURE(
    NpcField, "settling, or a tick the field holds still, draws every character where it stands") {
  auto& npc = world.registry().get<scene::Transform>(*field.npcs().roster().entityOf(3));
  auto& partner = world.registry().get<scene::Transform>(field.actors().partner().entity());
  // Something outside the field moved them during an earlier tick.
  npc.position.x += 30.0F;
  partner.position.x += 30.0F;
  field.actors().timing().settle();
  CHECK(npc.previousPosition == npc.position);
  CHECK(partner.previousPosition == partner.position);
  // While a map change waits for its map, the NPCs' ticks begin too.
  field.transition().startScriptedMapChange({.map = "other", .exit = 0, .trigger = 0}, false);
  run(field, 1.0F);
  npc.position.x += 30.0F;
  field.tick(Tick);
  CHECK(field.transition().mapChangePending());
  CHECK(npc.previousPosition == npc.position);
}

} // namespace dwe::game::field::testing
