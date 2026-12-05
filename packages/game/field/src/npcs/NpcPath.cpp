#include "npcs/NpcPath.hpp"

#include <CoreLog.hpp>

#include <cstdint>

#include "npcs/NpcGeometry.hpp"

namespace dwe::game::field {

namespace {

using scene::Motion;
using scene::Transform;

// MapDigimonPath.aiSections: what each part of an NPC's path does (overworld.c:
// NPCEntityTickWaypointAI).
constexpr std::int32_t PathWait = 0;
constexpr std::int32_t PathWalk = 1;
constexpr std::int32_t PathRun = 2;
constexpr std::int32_t PathEnd = -1;

// A path part's waypoint. A map can give fewer waypoints than its path has parts (dgha02's script
// id 7): the original reads the table's later slots, which loadMap -> clearMapDigimon (overworld.c:
// 1155) zeroed, so such a part waits 0 frames or walks to the map's origin.
glm::ivec3 waypointOf(const assets::MapNpc& record, std::size_t part) {
  return part < record.waypoints.size() ? record.waypoints[part] : glm::ivec3{0};
}

} // namespace

void NpcPath::tick(NpcOnMap& npc, const assets::MapNpc& record, float seconds) {
  if (npc.activeSection >= record.aiSections.size()) {
    return;
  }
  switch (record.aiSections[npc.activeSection]) {
  case PathWait:
    wait(npc, record, seconds);
    break;
  case PathWalk:
    walk(npc, record, Motion::Walk, seconds);
    break;
  case PathRun:
    walk(npc, record, Motion::Run, seconds);
    break;
  default:
    break;
  }
  if (npc.activeSection >= record.aiSections.size() ||
      record.aiSections[npc.activeSection] == PathEnd) {
    npc.activeSection = 0;
  }
}

void NpcPath::wait(NpcOnMap& npc, const assets::MapNpc& record, float seconds) const {
  // overworld.c: tickWaypointWait: stand, then count the frames in the waypoint's x.
  if (!npc.hasTarget) {
    npc.motion = Motion::Idle;
    npc.waitSeconds = 0.0F;
    npc.hasTarget = true;
    return;
  }
  npc.waitSeconds += seconds;
  const std::int32_t frames = waypointOf(record, npc.activeSection).x;
  const float wait = static_cast<float>(frames) * frameSeconds_;
  // overworld.c: tickWaypointWait: the wait over, the next part of the way.
  if (npc.waitSeconds >= wait) {
    npc.hasTarget = false;
    npc.waitSeconds = 0.0F;
    ++npc.activeSection;
  }
}

void NpcPath::walk(NpcOnMap& npc, const assets::MapNpc& record, Motion motion, float seconds) {
  // overworld.c: NPCEntityTickWaypointWalk.
  if (!npc.hasTarget) {
    npc.target = assets::toWorldPosition(waypointOf(record, npc.activeSection));
    npc.motion = motion;
    npc.hasTarget = true;
    return;
  }
  auto& transform = world_->registry().get<Transform>(npc.entity);
  if (npc.blocker == NpcBlocker::None) {
    transform.yaw =
        turnNpcToward(transform.yaw, assets::yawOfDirection(npc.target - transform.position),
                      turnSpeed_ * seconds);
  }
  if (assets::collisionCellAt(transform.position) == assets::collisionCellAt(npc.target)) {
    core::logDebug("[port:npc] NPCEntityTickWaypointWalk (overworld.c:1780): script id {} reached "
                   "waypoint {}",
                   npc.scriptId, npc.activeSection);
    npc.hasTarget = false;
    ++npc.activeSection;
  }
}

} // namespace dwe::game::field
