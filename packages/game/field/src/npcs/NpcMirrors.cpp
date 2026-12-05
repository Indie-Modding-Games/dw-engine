#include <NpcMirrors.hpp>
#include <SceneComponents.hpp>

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Transform;

} // namespace

std::vector<NpcPose> NpcMirrors::poses() const {
  const entt::registry& registry = world_->registry();
  std::vector<NpcPose> poses;
  poses.reserve(roster_->all().size());
  for (const NpcOnMap& npc : roster_->all()) {
    const auto& transform = registry.get<Transform>(npc.entity);
    poses.push_back({.slot = npc.slot,
                     .position = transform.position,
                     .yaw = transform.yaw,
                     .motion = npc.motion});
  }
  return poses;
}

bool NpcMirrors::mirror(const NpcPose& pose) {
  auto* found = roster_->findSlot(pose.slot);
  if (found == nullptr) {
    return false;
  }
  NpcOnMap& npc = *found;
  npc.mirrored = true;
  if (npc.held || npc.scriptedAnimation != 0) {
    return true;
  }
  entt::registry& registry = world_->registry();
  auto& transform = registry.get<Transform>(npc.entity);
  transform.position = pose.position;
  transform.yaw = pose.yaw;
  transform.previousPosition = pose.position;
  transform.previousYaw = pose.yaw;
  npc.motion = pose.motion;
  npc.blocker = NpcBlocker::None;
  registry.get<AnimationIntent>(npc.entity) = {.motion = pose.motion, .speedScale = 1.0F};
  return true;
}

bool NpcMirrors::releaseMirror(std::size_t slot) {
  auto* found = roster_->findSlot(slot);
  if (found == nullptr || !found->mirrored) {
    return false;
  }
  found->mirrored = false;
  found->restart();
  return true;
}

void NpcMirrors::releaseMirrors() {
  for (const NpcOnMap& npc : roster_->all()) {
    if (npc.mirrored) {
      releaseMirror(npc.slot);
    }
  }
}

bool NpcMirrors::mirrored(std::size_t slot) const {
  const auto* npc = roster_->findSlot(slot);
  return npc != nullptr && npc->mirrored;
}

} // namespace dwe::game::field
