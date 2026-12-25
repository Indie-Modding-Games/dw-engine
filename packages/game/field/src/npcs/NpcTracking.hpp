#pragma once

#include <CoreMath.hpp>
#include <FieldRules.hpp>
#include <MapDocument.hpp>
#include <NpcRoster.hpp>
#include <NpcValues.hpp>
#include <SceneWorld.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::field {

// An NPC's reaction to the player it sees (overworld.c: NPCEntityTickOverworld:1247): look at it,
// chase it or follow it, then go back home.
class NpcTracking {
public:
  // `arriving`: the player is still in his arrival's grace, and no enemy notices him.
  NpcTracking(scene::World& world, const NpcTrackingRules& tracking, float turnSpeed,
              float frameSeconds, bool arriving)
      : world_{&world}, tracking_{&tracking}, turnSpeed_{turnSpeed}, frameSeconds_{frameSeconds},
        arriving_{arriving} {}

  // One tick of the reaction of an NPC whose record has one.
  void react(NpcOnMap& npc, const assets::MapNpc& record, const NpcSurroundings& surroundings,
             float seconds);

private:
  [[nodiscard]] bool sees(const NpcOnMap& npc, const assets::MapNpc& record, NpcSpot spot,
                          glm::vec2 player) const;
  // The player the NPC goes after: of those on the map, the nearest it sees, or once it reacts the
  // nearest of all. An enemy does not notice one who just arrived. None when it sees nobody.
  [[nodiscard]] std::optional<glm::vec2> quarry(const NpcOnMap& npc, const assets::MapNpc& record,
                                                const NpcTrackingMode& mode,
                                                const NpcSurroundings& surroundings) const;
  void track(NpcOnMap& npc, const assets::MapNpc& record, const NpcTrackingMode& mode,
             glm::vec2 player, float seconds);
  void look(NpcOnMap& npc, const assets::MapNpc& record, glm::vec2 player, float seconds);
  void chase(NpcOnMap& npc, const assets::MapNpc& record, glm::vec2 player, float seconds);
  void follow(NpcOnMap& npc, const assets::MapNpc& record, NpcGait gait, glm::vec2 player,
              float seconds);
  // getRotationDifference and rotateEntity at the NPC's turn speed, unless it is blocked.
  void turnTo(NpcOnMap& npc, glm::vec3 target, float seconds);
  // Whether the NPC stands on its target's collision cell (getModelTile).
  [[nodiscard]] bool reachedTarget(const NpcOnMap& npc) const;
  // Whether it waited this many of the original's frames, counting this tick.
  [[nodiscard]] bool waited(NpcOnMap& npc, std::int32_t frames, float seconds) const;

  scene::World* world_;
  const NpcTrackingRules* tracking_;
  float turnSpeed_;
  float frameSeconds_;
  bool arriving_;
};

} // namespace dwe::game::field
