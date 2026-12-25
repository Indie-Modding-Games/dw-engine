#include <Field.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE_FIXTURE(PillarNpcField,
                  "an NPC playing a script's clip moves by the clip's root motion") {
  // Kunemon's eating clips in mayo02 (30, then 8) carry it 200 and 208 units forward off its bed,
  // through the bed's wall cells (anim.c: tickAnimation, applyRootMomentum; no collision test).
  const scene::Entity npc = *field.npcs().roster().entityOf(6);
  // Five frames of 40 units forward and one of 10 to its side; a walk clip that the script drives.
  constexpr std::int32_t Hop = 30;
  constexpr std::int32_t Walk = 1;
  assets::ClipMotions clips;
  clips[Hop].steps = {{},
                      {.forward = 40},
                      {.forward = 40},
                      {.forward = 40},
                      {.forward = 40},
                      {.forward = 40},
                      {.side = 10}};
  clips[Walk].steps = {{}, {.forward = 40}};
  clips[Walk].repeatFrom = 0;
  world.registry().emplace<CharacterClipMotions>(
      npc, std::make_shared<const assets::ClipMotions>(std::move(clips)));
  const float yaw = world.registry().get<scene::Transform>(npc).yaw;
  const glm::vec3 forward = assets::forwardOfYaw(yaw);
  const glm::vec3 side{forward.z, 0.0F, -forward.x};
  const glm::vec3 home = *field.npcs().roster().positionOf(6);
  field.stage().holds().holdForScript(true);
  field.stage().script().animate(npc, Hop);
  run(field, 1.0F);
  const glm::vec3 moved = *field.npcs().roster().positionOf(6) - home;
  const glm::vec3 expected = (forward * 200.0F) + (side * 10.0F);
  CHECK(groundDistance(moved, expected) < 0.01F);
  // The clip ended: it stays.
  run(field, 1.0F);
  CHECK(groundDistance(*field.npcs().roster().positionOf(6) - home, expected) < 0.01F);
  // A walk the script drives glides by its velocity alone.
  const glm::vec3 before = *field.npcs().roster().positionOf(6);
  field.stage().script().drive(npc, glm::vec3{0.0F});
  field.stage().script().animate(npc, Walk);
  field.stage().script().drive(npc, forward * 100.0F);
  run(field, 1.0F);
  CHECK(groundDistance(*field.npcs().roster().positionOf(6), before + (forward * 100.0F)) < 0.5F);
  field.stage().holds().holdForScript(false);
}

TEST_CASE("the player and the partner playing a script's clip move by the clip's root motion") {
  // script_interp.c: scriptStartAnimation starts the clip on the player (0xFD) or the partner
  // (0xFC); tamerTickOverworld and partnerTickOverworld run tickAnimation every frame, so the
  // clip's root steps carry them as they carry an NPC (the partner's 40 hops it back 380 units).
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t Back = 40;
  constexpr std::int32_t Hop = 17;
  assets::ClipMotions clips;
  clips[Back].steps = {{}, {.forward = -100}, {.forward = -100}, {.forward = -100}, {.side = 20}};
  clips[Hop].steps = {{}, {.forward = -50}, {.forward = -50}};
  assets::ClipMotions partnerClips = clips;
  field.actors().partner().setClips(std::move(partnerClips));
  world.registry().emplace<CharacterClipMotions>(
      field.actors().host().entity(), std::make_shared<const assets::ClipMotions>(clips));
  const auto& registry = world.registry();
  const scene::Entity partner = field.actors().partner().entity();
  const scene::Entity player = field.actors().host().entity();
  const auto positionOf = [&registry](scene::Entity entity) {
    return registry.get<scene::Transform>(entity).position;
  };
  const auto stepOf = [&registry](scene::Entity entity, float forwardUnits, float sideUnits) {
    const glm::vec3 forward = assets::forwardOfYaw(registry.get<scene::Transform>(entity).yaw);
    const glm::vec3 side{forward.z, 0.0F, -forward.x};
    return (forward * forwardUnits) + (side * sideUnits);
  };
  // How far an entity is from where a clip's steps would have taken it from a start.
  const auto missBy = [&](scene::Entity entity, glm::vec3 start, float forwardUnits,
                          float sideUnits) {
    return groundDistance(positionOf(entity) - start, stepOf(entity, forwardUnits, sideUnits));
  };
  field.stage().holds().holdForScript(true);
  const glm::vec3 playerHome = positionOf(player);
  const glm::vec3 partnerHome = positionOf(partner);
  field.stage().script().animate(partner, Back);
  field.stage().script().animate(player, Hop);
  run(field, 1.0F);
  CHECK(missBy(partner, partnerHome, -300.0F, 20.0F) < 0.01F);
  CHECK(missBy(player, playerHome, -100.0F, 0.0F) < 0.01F);
  // A clip started again starts from its first frame.
  const glm::vec3 playerBefore = positionOf(player);
  field.stage().script().animate(player, Hop);
  run(field, 1.0F);
  CHECK(missBy(player, playerBefore, -100.0F, 0.0F) < 0.01F);
  // A scripted move (tickEntityMoveTo, tickEntityMoveToAxis) adds to the clip's steps, as the
  // original's Etemon falls from its tree in mayo04a, carried 349 units by its clip on the way.
  const glm::vec3 partnerBefore = positionOf(partner);
  field.stage().script().animate(partner, Back);
  field.stage().script().drive(partner, glm::vec3{0.0F, -50.0F, 0.0F},
                               ScriptGlide::AddsToClipMotion);
  run(field, 1.0F);
  CHECK(missBy(partner, partnerBefore, -300.0F, 20.0F) < 0.01F);
  const glm::vec3 partnerMoved = positionOf(partner) - partnerBefore;
  CHECK(partnerMoved.y == doctest::Approx(-50.0F).epsilon(0.02));
  field.stage().script().drive(partner, glm::vec3{0.0F});
  // Let go, the clip no longer carries them.
  field.stage().script().animate(partner, Back);
  field.stage().holds().holdForScript(false);
  CHECK_FALSE(registry.all_of<ClipRootMotion>(partner));
  CHECK_FALSE(registry.all_of<ClipRootMotion>(player));
}

TEST_CASE("a script's clip ends with its map, and one started after the change plays on") {
  // The curling match leaves the player and the partner on their walk and the script warps them to
  // Penguinmon's shore still held: tamer.c: setupTamerOnWarp and partner_impl.c: setupPartnerOnWarp
  // start clip 0, or they would walk through the walls for as long as the talk is read.
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("rink"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t Walk = 2;
  assets::ClipMotions clips;
  clips[Walk].steps = {{}, {.forward = 14}};
  clips[Walk].repeatFrom = 0;
  field.actors().partner().setClips(assets::ClipMotions{clips});
  auto& registry = world.registry();
  const scene::Entity player = field.actors().host().entity();
  const scene::Entity partner = field.actors().partner().entity();
  registry.emplace<CharacterClipMotions>(player,
                                         std::make_shared<const assets::ClipMotions>(clips));
  const auto positionOf = [&registry](scene::Entity entity) {
    return registry.get<scene::Transform>(entity).position;
  };
  field.stage().holds().holdForScript(true);
  field.stage().script().animate(player, Walk);
  field.stage().script().animate(partner, Walk);
  field.enterMapAt(roomMap("shore"), at(0.0F, 0.0F, 0.0F));

  const glm::vec3 playerHome = positionOf(player);
  const glm::vec3 partnerHome = positionOf(partner);
  run(field, 10.0F);
  CHECK(field.stage().holds().heldByScript());
  CHECK(groundDistance(positionOf(player), playerHome) < 0.01F);
  CHECK(groundDistance(positionOf(partner), partnerHome) < 0.01F);
  CHECK_FALSE(field.stage().script().clipOf(player).has_value());
  CHECK_FALSE(field.stage().script().clipOf(partner).has_value());

  // What the new map's script starts is its own.
  field.stage().script().animate(player, Walk);
  run(field, 1.0F);
  CHECK(groundDistance(positionOf(player), playerHome) > 100.0F);
  CHECK(field.stage().script().clipOf(player).has_value());
  field.stage().holds().holdForScript(false);
}

TEST_CASE("a clip held in place plays on without carrying its character (animFlag 2)") {
  // anim.c: applyRootMomentum skips the root step while animFlag 2 is set; the gym's courses set
  // it so the partner pushes, punches and runs where it stands. startAnimation resets it.
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t Push = 27;
  assets::ClipMotions clips;
  clips[Push].steps = {{}, {.forward = 10}, {.forward = 10}, {.forward = 10}, {.forward = 10}};
  clips[Push].repeatFrom = 1;
  field.actors().partner().setClips(std::move(clips));
  const auto& registry = world.registry();
  const scene::Entity partner = field.actors().partner().entity();
  const auto positionOf = [&registry, partner] {
    return registry.get<scene::Transform>(partner).position;
  };
  const glm::vec3 forward = assets::forwardOfYaw(registry.get<scene::Transform>(partner).yaw);
  const float frame = originalRules().transition.frameSeconds;
  field.stage().holds().holdForScript(true);
  field.stage().script().animate(partner, Push);
  field.stage().script().holdClipInPlace(partner, true);
  const glm::vec3 home = positionOf();
  run(field, 1.0F);
  CHECK(groundDistance(positionOf(), home) < 0.01F);
  // The clip's frames went on meanwhile.
  CHECK(registry.get<ClipRootMotion>(partner).frame > 1);
  // Let go for one frame: one step.
  field.stage().script().holdClipInPlace(partner, false);
  field.tick(frame);
  field.stage().script().holdClipInPlace(partner, true);
  run(field, 1.0F);
  CHECK(groundDistance(positionOf(), home + (forward * 10.0F)) < 0.01F);
  // A new clip carries it again.
  field.stage().script().animate(partner, Push);
  CHECK_FALSE(registry.get<ClipRootMotion>(partner).held);
  field.stage().holds().holdForScript(false);
}

TEST_CASE("a care scene's moving clip carries the partner until it stops") {
  // The sleep scene's lie-down (partner.c: partnerTickSleep) moves by the same root steps as a
  // script's clip (Field::moveByClip).
  scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t LieDown = 8;
  assets::ClipMotions clips;
  clips[LieDown].steps = {{}, {.forward = 30}, {.forward = 30}};
  field.actors().partner().setClips(std::move(clips));
  field.stage().holds().holdForCare(true);
  const auto& registry = world.registry();
  const glm::vec3 home = registry.get<scene::Transform>(field.actors().partner().entity()).position;
  const glm::vec3 forward =
      assets::forwardOfYaw(registry.get<scene::Transform>(field.actors().partner().entity()).yaw);
  field.stage().script().moveByClip(field.actors().partner().entity(), LieDown);
  run(field, 1.0F);
  const glm::vec3 moved =
      registry.get<scene::Transform>(field.actors().partner().entity()).position;
  CHECK(groundDistance(moved - home, forward * 60.0F) < 0.01F);
  field.stage().script().moveByClip(field.actors().partner().entity(), LieDown);
  field.stage().script().moveByClip(field.actors().partner().entity(), std::nullopt);
  run(field, 1.0F);
  CHECK(groundDistance(registry.get<scene::Transform>(field.actors().partner().entity()).position,
                       moved) < 0.01F);
  field.stage().holds().holdForCare(false);
}

TEST_CASE("a script let go takes its glide and its finished clips off the NPCs") {
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t walker = addNpc(map, 600.0F, 0.0F, 3);
  const std::size_t posed = addNpc(map, -600.0F, 0.0F, 5);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, walker));
  REQUIRE(spawnNpc(field, posed));
  const scene::Entity walking = *field.npcs().roster().entityOf(3);
  const scene::Entity posing = *field.npcs().roster().entityOf(5);
  field.stage().holds().holdForScript(true);
  field.stage().script().drive(walking, {100.0F, 0.0F, 0.0F});
  field.stage().script().animate(walking, 2);
  REQUIRE(field.npcs().scripts().setScriptedAnimation(5, 7));
  field.stage().script().animate(posing, 7);
  field.stage().script().drive(posing, {0.0F, 0.0F, 50.0F});
  field.tick(Tick);
  field.stage().holds().holdForScript(false);
  auto& registry = world.registry();
  CHECK_FALSE(registry.all_of<ScriptedActor>(walking));
  REQUIRE(registry.all_of<ScriptedActor>(posing));
  CHECK(registry.get<ScriptedActor>(posing).clip == 7U);
  CHECK(registry.get<ScriptedActor>(posing).velocity == glm::vec3{0.0F});
  // The next hold does not glide them with an old velocity.
  const glm::vec3 before = *field.npcs().roster().positionOf(5);
  field.stage().holds().holdForScript(true);
  run(field, 0.5F);
  CHECK(*field.npcs().roster().positionOf(5) == before);
}

} // namespace dwe::game::field::testing
