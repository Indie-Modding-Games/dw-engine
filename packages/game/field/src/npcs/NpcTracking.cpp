#include "npcs/NpcTracking.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

#include "npcs/NpcGeometry.hpp"

namespace dwe::game::field {

namespace {

using scene::Motion;
using scene::Transform;

// NPCEntityIsInTrackingRadius: trackingRange * radiusTenths / 10.
constexpr std::int32_t Tenths = 10;
// lookAtTamerState: the steps of a reaction.
constexpr std::uint8_t TrackStep1 = 1;
constexpr std::uint8_t TrackStep2 = 2;
constexpr std::uint8_t TrackStep3 = 3;
constexpr std::uint8_t TrackStep4 = 4;

const NpcTrackingMode* modeOf(const NpcTrackingRules& tracking, const assets::MapNpc& record) {
  const auto mode = std::ranges::find_if(tracking.modes, [&](const NpcTrackingMode& candidate) {
    return std::ranges::find(candidate.followModes, record.followMode) !=
           candidate.followModes.end();
  });
  return mode != tracking.modes.end() ? &*mode : nullptr;
}

void setTrackState(NpcOnMap& npc, std::uint8_t state) {
  core::logDebug("[port:encounter] NPCEntityTickOverworld (overworld.c:1247): script id {} "
                 "reaction step {} -> {}",
                 npc.scriptId, npc.trackState, state);
  npc.trackState = state;
}

} // namespace

void NpcTracking::react(NpcOnMap& npc, const assets::MapNpc& record,
                        const NpcSurroundings& surroundings, float seconds) {
  const NpcTrackingMode* mode = modeOf(*tracking_, record);
  if (mode == nullptr) {
    return;
  }
  // overworld.c:1247: a reaction starts when the NPC sees the player and runs until it ends.
  if (const auto player = quarry(npc, record, *mode, surroundings)) {
    track(npc, record, *mode, *player, seconds);
  }
}

bool NpcTracking::sees(const NpcOnMap& npc, const assets::MapNpc& record, NpcSpot spot,
                       glm::vec2 player) const {
  if (spot == NpcSpot::Rect) {
    // NPCEntityIsInTrackingRect (overworld.c:1389): around the NPC's home, not where it stands.
    const glm::vec2 home = ground(assets::toWorldPosition(record.position));
    const auto range = static_cast<float>(record.trackingRange);
    return std::abs(player.x - home.x) < range && std::abs(player.y - home.y) < range;
  }
  // NPCEntityIsInTrackingRadius (overworld.c:1446) in the original's axes (its z is the world's
  // -z): it adds the signed dx and dz, not their squares, so a player on one side is always seen.
  const glm::vec2 at = ground(world_->registry().get<Transform>(npc.entity).position);
  const float dx = at.x - player.x;
  const float dz = player.y - at.y;
  const std::int32_t radius = record.trackingRange * tracking_->radiusTenths / Tenths;
  return dx + dz < static_cast<float>(radius * radius);
}

std::optional<glm::vec2> NpcTracking::quarry(const NpcOnMap& npc, const assets::MapNpc& record,
                                             const NpcTrackingMode& mode,
                                             const NpcSurroundings& surroundings) const {
  const glm::vec2 at = ground(world_->registry().get<Transform>(npc.entity).position);
  const bool reacting = npc.trackState != NpcTrackUnseen;
  const bool enemy = npc.autotalk && mode.reaction != NpcReaction::Look;
  std::optional<glm::vec2> best;
  const auto consider = [&](glm::vec2 player, bool arriving) {
    if ((enemy && arriving) || (!reacting && !sees(npc, record, mode.spot, player))) {
      return;
    }
    if (!best || glm::distance(at, player) < glm::distance(at, *best)) {
      best = player;
    }
  };
  consider(surroundings.player.centre, arriving_);
  for (const OtherPlayerSpot& other : surroundings.otherPlayers) {
    consider(other.square.centre, other.arriving);
  }
  // What it started it ends, even with only newcomers left on the map.
  return best || !reacting ? best : std::optional{surroundings.player.centre};
}

void NpcTracking::track(NpcOnMap& npc, const assets::MapNpc& record, const NpcTrackingMode& mode,
                        glm::vec2 player, float seconds) {
  switch (mode.reaction) {
  case NpcReaction::Look:
    look(npc, record, player, seconds);
    break;
  case NpcReaction::Chase:
    chase(npc, record, player, seconds);
    break;
  case NpcReaction::Follow:
    follow(npc, record, mode.gait, player, seconds);
    break;
  }
}

void NpcTracking::look(NpcOnMap& npc, const assets::MapNpc& record, glm::vec2 player,
                       float seconds) {
  // NPCEntityTickLookingAtTamer (overworld.c:1400): stand, then turn to the player while it stays
  // in the rectangle.
  if (npc.trackState == NpcTrackUnseen) {
    npc.motion = Motion::Idle;
    setTrackState(npc, TrackStep1);
    return;
  }
  const float height = world_->registry().get<Transform>(npc.entity).position.y;
  turnTo(npc, {player.x, height, player.y}, seconds);
  if (!sees(npc, record, NpcSpot::Rect, player)) {
    setTrackState(npc, NpcTrackUnseen);
    npc.hasTarget = false;
  }
}

void NpcTracking::chase(NpcOnMap& npc, const assets::MapNpc& record, glm::vec2 player,
                        float seconds) {
  // NPCEntityTickTrackingTamer (overworld.c:1424) and NPCEntityTickTrackingTamer3 (:1548).
  switch (npc.trackState) {
  case NpcTrackUnseen: {
    // Where the player was when seen, walking (animation 2).
    const float height = world_->registry().get<Transform>(npc.entity).position.y;
    npc.target = {player.x, height, player.y};
    npc.motion = Motion::Walk;
    setTrackState(npc, TrackStep1);
    break;
  }
  case TrackStep1:
    npc.motion = Motion::Run;
    setTrackState(npc, TrackStep2);
    break;
  case TrackStep2:
    // It stops on the cell where it saw the player, or when it runs into the player.
    turnTo(npc, npc.target, seconds);
    if (reachedTarget(npc) || npc.blocker == NpcBlocker::Player) {
      npc.motion = Motion::Idle;
      npc.waitSeconds = 0.0F;
      setTrackState(npc, TrackStep3);
    }
    break;
  case TrackStep3:
    if (waited(npc, tracking_->chaseWaitFrames, seconds)) {
      npc.motion = Motion::Walk;
      npc.target = assets::toWorldPosition(record.position);
      npc.waitSeconds = 0.0F;
      setTrackState(npc, TrackStep4);
    }
    break;
  case TrackStep4:
    turnTo(npc, npc.target, seconds);
    if (reachedTarget(npc)) {
      npc.motion = Motion::Idle;
      npc.waitSeconds = 0.0F;
      npc.hasTarget = false;
      setTrackState(npc, NpcTrackUnseen);
    }
    break;
  default:
    break;
  }
}

void NpcTracking::follow(NpcOnMap& npc, const assets::MapNpc& record, NpcGait gait,
                         glm::vec2 player, float seconds) {
  // NPCEntityTickTrackingTamer2 (overworld.c:1465) and NPCEntityTickTrackingTamer4 (:1626): after
  // the first step it keeps going while the radius test sees the player, whatever saw it first.
  switch (npc.trackState) {
  case NpcTrackUnseen:
    npc.motion = gait == NpcGait::Run ? Motion::Run : Motion::Walk;
    setTrackState(npc, TrackStep1);
    break;
  case TrackStep1:
    if (sees(npc, record, NpcSpot::Radius, player)) {
      const float height = world_->registry().get<Transform>(npc.entity).position.y;
      turnTo(npc, {player.x, height, player.y}, seconds);
    } else {
      npc.target = assets::toWorldPosition(record.position);
      setTrackState(npc, TrackStep2);
    }
    break;
  case TrackStep2:
    turnTo(npc, npc.target, seconds);
    if (reachedTarget(npc)) {
      npc.motion = Motion::Idle;
      npc.waitSeconds = 0.0F;
      setTrackState(npc, TrackStep3);
    }
    break;
  case TrackStep3:
    if (waited(npc, tracking_->followWaitFrames, seconds)) {
      npc.waitSeconds = 0.0F;
      npc.hasTarget = false;
      setTrackState(npc, NpcTrackUnseen);
    }
    break;
  default:
    break;
  }
}

void NpcTracking::turnTo(NpcOnMap& npc, glm::vec3 target, float seconds) {
  // The chases turn only while nothing blocks the NPC (NPC_COLLISION_STATE -1).
  if (npc.blocker != NpcBlocker::None) {
    return;
  }
  auto& transform = world_->registry().get<Transform>(npc.entity);
  transform.yaw = turnNpcToward(transform.yaw, assets::yawOfDirection(target - transform.position),
                                turnSpeed_ * seconds);
}

bool NpcTracking::reachedTarget(const NpcOnMap& npc) const {
  const glm::vec3 position = world_->registry().get<Transform>(npc.entity).position;
  return assets::collisionCellAt(position) == assets::collisionCellAt(npc.target);
}

bool NpcTracking::waited(NpcOnMap& npc, std::int32_t frames, float seconds) const {
  npc.waitSeconds += seconds;
  return npc.waitSeconds >= static_cast<float>(frames) * frameSeconds_;
}

} // namespace dwe::game::field
