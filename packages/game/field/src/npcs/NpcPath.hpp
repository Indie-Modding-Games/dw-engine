#pragma once

#include <MapDocument.hpp>
#include <NpcRoster.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

namespace dwe::game::field {

// An NPC's waypoint path (overworld.c: NPCEntityTickWaypointAI): it waits, walks or runs part by
// part and starts over at the end.
class NpcPath {
public:
  NpcPath(scene::World& world, float turnSpeed, float frameSeconds)
      : world_{&world}, turnSpeed_{turnSpeed}, frameSeconds_{frameSeconds} {}

  void tick(NpcOnMap& npc, const assets::MapNpc& record, float seconds);

private:
  void wait(NpcOnMap& npc, const assets::MapNpc& record, float seconds) const;
  void walk(NpcOnMap& npc, const assets::MapNpc& record, scene::Motion motion, float seconds);

  scene::World* world_;
  float turnSpeed_;
  float frameSeconds_;
};

} // namespace dwe::game::field
