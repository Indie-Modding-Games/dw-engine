#include "coop/roam/CoopNpcMirror.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <set>

#include "coop/world/CoopWorld.hpp"

namespace dwe::app {

namespace coop = game::coop;

std::size_t CoopNpcMirror::show(game::field::FieldNpcs& npcs, const View& view, net::Millis now) {
  if (view.world == nullptr || view.battling) {
    npcs.mirrors().releaseMirrors();
    missingSince_.clear();
    return 0;
  }
  if (serial_ != view.mapSerial) {
    serial_ = view.mapSerial;
    missingSince_.clear();
  }
  std::set<std::size_t> listed;
  for (const PresentedCoopEntity& entity : view.world->entities) {
    if (entity.role != coop::EntityRole::Npc || entity.owner != coop::HostPlayerId ||
        entity.networkId < coop::NpcNetworkBase) {
      continue;
    }
    const std::size_t slot = entity.networkId - coop::NpcNetworkBase;
    listed.insert(slot);
    if (view.watching) {
      continue;
    }
    (void)npcs.mirrors().mirror({.slot = slot,
                                 .position = entity.position,
                                 .yaw = entity.yaw,
                                 .motion = sceneMotionOf(entity.motion)});
  }
  // A snapshot that left NPCs out tells nothing of those missing; one listing them all, even none,
  // does (the last enemy a battle took off).
  const bool whole = view.world->npcsWhole;
  if (view.watching) {
    npcs.mirrors().releaseMirrors();
  }
  std::size_t removed = 0;
  std::set<std::size_t> missing;
  for (const game::field::NpcPose& pose : npcs.mirrors().poses()) {
    if (listed.contains(pose.slot)) {
      continue;
    }
    (void)npcs.mirrors().releaseMirror(pose.slot);
    if (!whole || !view.ready) {
      continue;
    }
    missing.insert(pose.slot);
    const auto [since, added] = missingSince_.try_emplace(pose.slot, now);
    if (now - since->second >= GoneAfter && npcs.roster().unloadAt(pose.slot)) {
      core::logInfo("coop: the host's map has no NPC in slot {} any more: taken off", pose.slot);
      missing.erase(pose.slot);
      ++removed;
    }
  }
  std::erase_if(missingSince_, [&](const auto& entry) { return !missing.contains(entry.first); });
  return removed;
}

} // namespace dwe::app
