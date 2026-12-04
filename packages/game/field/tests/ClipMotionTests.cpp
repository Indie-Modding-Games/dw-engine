#include <dwe/game/field/field.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

TEST_CASE("an NPC playing a script's clip moves by the clip's root motion") {
  // Kunemon's eating clips in mayo02 (30, then 8) carry it 200 and 208 units forward off its bed,
  // through the bed's wall cells (anim.c: tickAnimation, applyRootMomentum; no collision test).
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  fill(map, {.column = 59, .row = 59}, {.column = 61, .row = 61}, Blocked);
  const std::size_t slot = addNpc(map, 1050.0F, 1050.0F, 6);
  field.enterMapAt(map, at(-1000.0F, -1000.0F, 0.0F));
  REQUIRE(spawnNpc(field, slot));
  const dwe::scene::Entity npc = *field.npcs().entityOf(6);
  // Five frames of 40 units forward and one of 10 to its side; a walk clip that the script drives.
  constexpr std::int32_t Hop = 30;
  constexpr std::int32_t Walk = 1;
  dwe::assets::ClipMotions clips;
  clips[Hop].steps = {{},
                      {.forward = 40},
                      {.forward = 40},
                      {.forward = 40},
                      {.forward = 40},
                      {.forward = 40},
                      {.side = 10}};
  clips[Walk].steps = {{}, {.forward = 40}};
  clips[Walk].repeatFrom = 0;
  world.registry().emplace<dwe::game::field::CharacterClipMotions>(
      npc, std::make_shared<const dwe::assets::ClipMotions>(std::move(clips)));
  const float yaw = world.registry().get<dwe::scene::Transform>(npc).yaw;
  const glm::vec3 forward = dwe::assets::forwardOfYaw(yaw);
  const glm::vec3 side{forward.z, 0.0F, -forward.x};
  const glm::vec3 home = *field.npcs().positionOf(6);
  field.holdForScript(true);
  field.animateByScript(npc, Hop);
  run(field, 1.0F);
  const glm::vec3 moved = *field.npcs().positionOf(6) - home;
  const glm::vec3 expected = (forward * 200.0F) + (side * 10.0F);
  CHECK(groundDistance(moved, expected) < 0.01F);
  // The clip ended: it stays.
  run(field, 1.0F);
  CHECK(groundDistance(*field.npcs().positionOf(6) - home, expected) < 0.01F);
  // A walk the script drives glides by its velocity alone.
  const glm::vec3 before = *field.npcs().positionOf(6);
  field.driveByScript(npc, glm::vec3{0.0F});
  field.animateByScript(npc, Walk);
  field.driveByScript(npc, forward * 100.0F);
  run(field, 1.0F);
  CHECK(groundDistance(*field.npcs().positionOf(6), before + (forward * 100.0F)) < 0.5F);
  field.holdForScript(false);
}

TEST_CASE("the player and the partner playing a script's clip move by the clip's root motion") {
  // script_interp.c: scriptStartAnimation starts the clip on the player (0xFD) or the partner
  // (0xFC); tamerTickOverworld and partnerTickOverworld run tickAnimation every frame, so the
  // clip's root steps carry them as they carry an NPC (the partner's 40 hops it back 380 units).
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t Back = 40;
  constexpr std::int32_t Hop = 17;
  dwe::assets::ClipMotions clips;
  clips[Back].steps = {{}, {.forward = -100}, {.forward = -100}, {.forward = -100}, {.side = 20}};
  clips[Hop].steps = {{}, {.forward = -50}, {.forward = -50}};
  dwe::assets::ClipMotions partnerClips = clips;
  field.setPartnerClips(std::move(partnerClips));
  world.registry().emplace<dwe::game::field::CharacterClipMotions>(
      field.playerEntity(), std::make_shared<const dwe::assets::ClipMotions>(clips));
  const auto& registry = world.registry();
  const auto positionOf = [&registry](dwe::scene::Entity entity) {
    return registry.get<dwe::scene::Transform>(entity).position;
  };
  const auto stepOf = [&registry](dwe::scene::Entity entity, float forwardUnits, float sideUnits) {
    const glm::vec3 forward =
        dwe::assets::forwardOfYaw(registry.get<dwe::scene::Transform>(entity).yaw);
    const glm::vec3 side{forward.z, 0.0F, -forward.x};
    return (forward * forwardUnits) + (side * sideUnits);
  };
  field.holdForScript(true);
  const glm::vec3 playerHome = positionOf(field.playerEntity());
  const glm::vec3 partnerHome = positionOf(field.partnerEntity());
  field.animateByScript(field.partnerEntity(), Back);
  field.animateByScript(field.playerEntity(), Hop);
  run(field, 1.0F);
  CHECK(groundDistance(positionOf(field.partnerEntity()) - partnerHome,
                       stepOf(field.partnerEntity(), -300.0F, 20.0F)) < 0.01F);
  CHECK(groundDistance(positionOf(field.playerEntity()) - playerHome,
                       stepOf(field.playerEntity(), -100.0F, 0.0F)) < 0.01F);
  // A clip started again starts from its first frame.
  const glm::vec3 playerBefore = positionOf(field.playerEntity());
  field.animateByScript(field.playerEntity(), Hop);
  run(field, 1.0F);
  CHECK(groundDistance(positionOf(field.playerEntity()) - playerBefore,
                       stepOf(field.playerEntity(), -100.0F, 0.0F)) < 0.01F);
  // A scripted move (tickEntityMoveTo, tickEntityMoveToAxis) adds to the clip's steps, as the
  // original's Etemon falls from its tree in mayo04a, carried 349 units by its clip on the way.
  const glm::vec3 partnerBefore = positionOf(field.partnerEntity());
  field.animateByScript(field.partnerEntity(), Back);
  field.driveByScript(field.partnerEntity(), glm::vec3{0.0F, -50.0F, 0.0F},
                      dwe::game::field::ScriptGlide::AddsToClipMotion);
  run(field, 1.0F);
  const glm::vec3 partnerMoved = positionOf(field.partnerEntity()) - partnerBefore;
  CHECK(groundDistance(partnerMoved, stepOf(field.partnerEntity(), -300.0F, 20.0F)) < 0.01F);
  CHECK(partnerMoved.y == doctest::Approx(-50.0F).epsilon(0.02));
  field.driveByScript(field.partnerEntity(), glm::vec3{0.0F});
  // Let go, the clip no longer carries them.
  field.animateByScript(field.partnerEntity(), Back);
  field.holdForScript(false);
  CHECK_FALSE(registry.all_of<dwe::game::field::ClipRootMotion>(field.partnerEntity()));
  CHECK_FALSE(registry.all_of<dwe::game::field::ClipRootMotion>(field.playerEntity()));
}

TEST_CASE("a clip held in place plays on without carrying its character (animFlag 2)") {
  // anim.c: applyRootMomentum skips the root step while animFlag 2 is set; the gym's courses set
  // it so the partner pushes, punches and runs where it stands. startAnimation resets it.
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t Push = 27;
  dwe::assets::ClipMotions clips;
  clips[Push].steps = {{}, {.forward = 10}, {.forward = 10}, {.forward = 10}, {.forward = 10}};
  clips[Push].repeatFrom = 1;
  field.setPartnerClips(std::move(clips));
  const auto& registry = world.registry();
  const dwe::scene::Entity partner = field.partnerEntity();
  const auto positionOf = [&registry, partner] {
    return registry.get<dwe::scene::Transform>(partner).position;
  };
  const glm::vec3 forward =
      dwe::assets::forwardOfYaw(registry.get<dwe::scene::Transform>(partner).yaw);
  const float frame = originalRules().transition.frameSeconds;
  field.holdForScript(true);
  field.animateByScript(partner, Push);
  field.holdClipInPlace(partner, true);
  const glm::vec3 home = positionOf();
  run(field, 1.0F);
  CHECK(groundDistance(positionOf(), home) < 0.01F);
  // The clip's frames went on meanwhile.
  CHECK(registry.get<dwe::game::field::ClipRootMotion>(partner).frame > 1);
  // Let go for one frame: one step.
  field.holdClipInPlace(partner, false);
  field.tick(frame);
  field.holdClipInPlace(partner, true);
  run(field, 1.0F);
  CHECK(groundDistance(positionOf(), home + (forward * 10.0F)) < 0.01F);
  // A new clip carries it again.
  field.animateByScript(partner, Push);
  CHECK_FALSE(registry.get<dwe::game::field::ClipRootMotion>(partner).held);
  field.holdForScript(false);
}

TEST_CASE("a care scene's moving clip carries the partner until it stops") {
  // The sleep scene's lie-down (partner.c: partnerTickSleep) moves by the same root steps as a
  // script's clip (Field::moveByClip).
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("room"), at(0.0F, 0.0F, 0.0F));
  constexpr std::int32_t LieDown = 8;
  dwe::assets::ClipMotions clips;
  clips[LieDown].steps = {{}, {.forward = 30}, {.forward = 30}};
  field.setPartnerClips(std::move(clips));
  field.holdForCare(true);
  const auto& registry = world.registry();
  const glm::vec3 home = registry.get<dwe::scene::Transform>(field.partnerEntity()).position;
  const glm::vec3 forward =
      dwe::assets::forwardOfYaw(registry.get<dwe::scene::Transform>(field.partnerEntity()).yaw);
  field.moveByClip(field.partnerEntity(), LieDown);
  run(field, 1.0F);
  const glm::vec3 moved = registry.get<dwe::scene::Transform>(field.partnerEntity()).position;
  CHECK(groundDistance(moved - home, forward * 60.0F) < 0.01F);
  field.moveByClip(field.partnerEntity(), LieDown);
  field.moveByClip(field.partnerEntity(), std::nullopt);
  run(field, 1.0F);
  CHECK(groundDistance(registry.get<dwe::scene::Transform>(field.partnerEntity()).position, moved) <
        0.01F);
  field.holdForCare(false);
}

TEST_CASE("a script let go takes its glide and its finished clips off the NPCs") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  MapDocument map = roomMap("room");
  const std::size_t walker = addNpc(map, 600.0F, 0.0F, 3);
  const std::size_t posed = addNpc(map, -600.0F, 0.0F, 5);
  field.enterMapAt(map, at(0.0F, 0.0F, 0.0F));
  REQUIRE(spawnNpc(field, walker));
  REQUIRE(spawnNpc(field, posed));
  const dwe::scene::Entity walking = *field.npcs().entityOf(3);
  const dwe::scene::Entity posing = *field.npcs().entityOf(5);
  field.holdForScript(true);
  field.driveByScript(walking, {100.0F, 0.0F, 0.0F});
  field.animateByScript(walking, 2);
  REQUIRE(field.npcs().setScriptedAnimation(5, 7));
  field.animateByScript(posing, 7);
  field.driveByScript(posing, {0.0F, 0.0F, 50.0F});
  field.tick(Tick);
  field.holdForScript(false);
  auto& registry = world.registry();
  CHECK_FALSE(registry.all_of<dwe::game::field::ScriptedActor>(walking));
  REQUIRE(registry.all_of<dwe::game::field::ScriptedActor>(posing));
  CHECK(registry.get<dwe::game::field::ScriptedActor>(posing).clip == 7U);
  CHECK(registry.get<dwe::game::field::ScriptedActor>(posing).velocity == glm::vec3{0.0F});
  // The next hold does not glide them with an old velocity.
  const glm::vec3 before = *field.npcs().positionOf(5);
  field.holdForScript(true);
  run(field, 0.5F);
  CHECK(*field.npcs().positionOf(5) == before);
}

} // namespace dwe::game::field::testing
