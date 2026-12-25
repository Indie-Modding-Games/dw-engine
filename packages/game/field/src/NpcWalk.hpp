#pragma once

#include <CoreMath.hpp>
#include <FieldRules.hpp>
#include <MapDocument.hpp>
#include <NpcRoster.hpp>
#include <NpcTalk.hpp>
#include <NpcValues.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

namespace dwe::game::field {

// The NPCs' own moves on the map (overworld.c: NPCEntityTickOverworld): their paths, their
// reactions to the player and their collisions with the map and the other characters.
class NpcWalk {
public:
  // The world, the roster and the talk must outlive these.
  NpcWalk(scene::World& world, NpcRoster& roster, NpcTalk& talk, NpcRules rules,
          float frameSeconds);

  // The player enters a map: its enemies do not notice him until he moved freely there for the
  // rules' arrivalGraceSeconds, counted once the map has faded in.
  void enterMap() { freeSeconds_ = 0.0F; }
  // Starts a tick of every NPC's transform, so it is drawn between this tick's start and end.
  void beginTick();
  // One tick of every NPC: its waypoint path, its move with the collision of the map and the other
  // characters, and its touch of the player.
  void tick(float seconds, const assets::MapCollision& collision,
            const NpcSurroundings& surroundings);

  // Whether a character moving from `from` to `to` walks into an NPC (map.c:
  // entityCheckEntityCollision): its square at `to` overlaps an NPC's it was not getting away from.
  [[nodiscard]] bool blocks(glm::vec3 from, glm::vec3 to, float half) const;
  // Whether a character's square at `at` overlaps a solid NPC's.
  [[nodiscard]] bool overlaps(glm::vec3 at, float half) const;

private:
  [[nodiscard]] NpcBlocker probe(const NpcOnMap& npc, glm::vec2 step,
                                 const assets::MapCollision& collision,
                                 const NpcSurroundings& surroundings) const;
  void move(NpcOnMap& npc, float seconds, const assets::MapCollision& collision,
            const NpcSurroundings& surroundings);
  // map.c: collisionGrace for a blocked NPC.
  void turnFromBlock(NpcOnMap& npc, float seconds, const assets::MapCollision& collision,
                     const NpcSurroundings& surroundings);
  [[nodiscard]] float speedOf(scene::Motion motion) const;

  scene::World* world_;
  NpcRoster* roster_;
  NpcTalk* talk_;
  NpcRules rules_;
  float frameSeconds_;
  float freeSeconds_ = 0.0F;
};

} // namespace dwe::game::field
