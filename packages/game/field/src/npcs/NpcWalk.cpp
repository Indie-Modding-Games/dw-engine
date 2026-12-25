#include <CoreLog.hpp>
#include <FieldGrid.hpp>
#include <NpcWalk.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "npcs/NpcGeometry.hpp"
#include "npcs/NpcPath.hpp"
#include "npcs/NpcTracking.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

} // namespace

NpcWalk::NpcWalk(scene::World& world, NpcRoster& roster, NpcTalk& talk, NpcRules rules,
                 float frameSeconds)
    : world_{&world}, roster_{&roster}, talk_{&talk}, rules_{std::move(rules)},
      frameSeconds_{frameSeconds} {}

void NpcWalk::beginTick() {
  entt::registry& registry = world_->registry();
  for (const NpcOnMap& npc : roster_->all()) {
    scene::beginTick(registry.get<Transform>(npc.entity));
  }
}

void NpcWalk::tick(float seconds, const assets::MapCollision& collision,
                   const NpcSurroundings& surroundings) {
  // overworld.c: NPCEntityTick: on the field (GAME_STATE 0) each NPC on the map runs
  // NPCEntityTickOverworld; in a battle or a tournament the field does not tick and those screens
  // move the fighters themselves.
  entt::registry& registry = world_->registry();
  beginTick();
  if (surroundings.playerFree && !surroundings.fadingIn) {
    freeSeconds_ += seconds;
  }
  const bool arriving = rules_.tracking && freeSeconds_ < rules_.tracking->arrivalGraceSeconds;
  for (NpcOnMap& npc : roster_->all()) {
    // overworld.c:1237: a script's animation leaves the NPC to the script.
    if (npc.scriptedAnimation != 0) {
      continue;
    }
    // overworld.c:1344: held, it stands (animation 0).
    if (npc.held) {
      npc.motion = Motion::Idle;
      npc.blocker = NpcBlocker::None;
      registry.get<AnimationIntent>(npc.entity) = {.motion = Motion::Idle, .speedScale = 1.0F};
      continue;
    }
    if (npc.mirrored) {
      continue;
    }
    // overworld.c:1239: the path runs while the NPC has not seen the player.
    if (npc.trackState == NpcTrackUnseen) {
      NpcPath{*world_, rules_.turnSpeed, frameSeconds_}.tick(npc, *roster_->record(npc.slot),
                                                             seconds);
    }
    if (rules_.tracking.has_value()) {
      NpcTracking{*world_, *rules_.tracking, rules_.turnSpeed, frameSeconds_, arriving}.react(
          npc, *roster_->record(npc.slot), surroundings, seconds);
    }
    move(npc, seconds, collision, surroundings);
  }
}

bool NpcWalk::blocks(glm::vec3 from, glm::vec3 to, float half) const {
  const GroundSquare moved{.centre = ground(to), .half = half};
  return std::ranges::any_of(roster_->all(), [&](const NpcOnMap& npc) {
    if (!npc.collides()) {
      return false;
    }
    const GroundSquare other = squareOf(*world_, npc);
    return squaresOverlap(moved, other) &&
           glm::length(ground(to) - other.centre) < glm::length(ground(from) - other.centre);
  });
}

bool NpcWalk::overlaps(glm::vec3 at, float half) const {
  const GroundSquare square{.centre = ground(at), .half = half};
  return std::ranges::any_of(roster_->all(), [&](const NpcOnMap& npc) {
    return npc.collides() && squaresOverlap(square, squareOf(*world_, npc));
  });
}

NpcBlocker NpcWalk::probe(const NpcOnMap& npc, glm::vec2 step,
                          const assets::MapCollision& collision,
                          const NpcSurroundings& surroundings) const {
  // map.c: entityCheckCollision: the map first, then the player, the partner and the NPCs in their
  // slots' order.
  const glm::vec3 position = world_->registry().get<Transform>(npc.entity).position;
  const GridMove onGrid = moveOnGrid(collision, position, step, npc.half);
  if (onGrid.blockedX || onGrid.blockedZ) {
    return NpcBlocker::Wall;
  }
  const GroundSquare self = squareOf(*world_, npc);
  if (leadingEdgeInside(self, step, surroundings.player)) {
    return NpcBlocker::Player;
  }
  if (leadingEdgeInside(self, step, surroundings.partner)) {
    return NpcBlocker::Partner;
  }
  if (std::ranges::any_of(surroundings.otherPlayers, [&](const OtherPlayerSpot& player) {
        return leadingEdgeInside(self, step, player.square);
      })) {
    return NpcBlocker::Player;
  }
  const bool npcInTheWay = std::ranges::any_of(roster_->all(), [&](const NpcOnMap& other) {
    return &other != &npc && other.collides() &&
           leadingEdgeInside(self, step, squareOf(*world_, other));
  });
  return npcInTheWay ? NpcBlocker::Npc : NpcBlocker::None;
}

void NpcWalk::move(NpcOnMap& npc, float seconds, const assets::MapCollision& collision,
                   const NpcSurroundings& surroundings) {
  entt::registry& registry = world_->registry();
  auto& transform = registry.get<Transform>(npc.entity);
  registry.get<AnimationIntent>(npc.entity) = {.motion = npc.motion, .speedScale = 1.0F};
  if (npc.motion == Motion::Idle) {
    npc.blocker = NpcBlocker::None;
    return;
  }
  const glm::vec2 facing = ground(assets::forwardOfYaw(transform.yaw));
  // The original tests one frame of its animation's motion ahead.
  const float speed = speedOf(npc.motion);
  const glm::vec2 probeStep = facing * (speed * frameSeconds_);
  const NpcBlocker blocker = probe(npc, probeStep, collision, surroundings);
  if (blocker != npc.blocker) {
    core::logDebug("[port:npc] entityCheckCollision (map.c:3400): script id {} blocked {} -> {}",
                   npc.scriptId, static_cast<int>(npc.blocker), static_cast<int>(blocker));
  }
  npc.blocker = blocker;
  // overworld.c:1328 (US): an NPC with autotalk that walks into the free player runs its section.
  // Another player of a co-op game only blocks it: their own game runs that touch.
  if (blocker == NpcBlocker::Player && surroundings.playerFree && npc.autotalk &&
      leadingEdgeInside(squareOf(*world_, npc), probeStep, surroundings.player)) {
    core::logDebug("[port:npc] NPCEntityTickOverworld (overworld.c:1328): script id {} touches "
                   "the player",
                   npc.scriptId);
    talk_->note({.scriptId = npc.scriptId, .entity = npc.entity, .cause = NpcContactCause::Touch});
  }
  const glm::vec2 step = facing * (speed * seconds);
  if (blocker == NpcBlocker::None) {
    transform.position += glm::vec3{step.x, 0.0F, step.y};
    return;
  }
  if (blocker == NpcBlocker::Wall) {
    transform.position = moveOnGrid(collision, transform.position, step, npc.half).position;
  }
  turnFromBlock(npc, seconds, collision, surroundings);
}

void NpcWalk::turnFromBlock(NpcOnMap& npc, float seconds, const assets::MapCollision& collision,
                            const NpcSurroundings& surroundings) {
  // map.c: collisionGrace: turn the short way toward the first free cardinal facing, a little a
  // frame; with none free, keep turning.
  auto& transform = world_->registry().get<Transform>(npc.entity);
  const float probeLength = speedOf(npc.motion) * frameSeconds_;
  for (const float facing : graceFacings(transform.yaw)) {
    const glm::vec2 step = ground(assets::forwardOfYaw(facing)) * probeLength;
    if (probe(npc, step, collision, surroundings) == NpcBlocker::None) {
      transform.yaw = turnNpcToward(transform.yaw, facing, rules_.graceTurnSpeed * seconds);
      return;
    }
  }
  transform.yaw = std::remainder(transform.yaw - (rules_.stuckTurnSpeed * seconds), Turn);
}

float NpcWalk::speedOf(Motion motion) const {
  switch (motion) {
  case Motion::Walk:
    return rules_.walkSpeed;
  case Motion::Run:
    return rules_.runSpeed;
  case Motion::Idle:
    break;
  }
  return 0.0F;
}

} // namespace dwe::game::field
