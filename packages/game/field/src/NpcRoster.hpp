#pragma once

#include <MapDocument.hpp>
#include <NpcValues.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

// What stopped an NPC's last move (NPC_COLLISION_STATE: -1, 0, 1, 2-9, 10).
enum class NpcBlocker : std::uint8_t { None, Player, Partner, Npc, Wall };

// lookAtTamerState 0: the NPC has not seen the player.
inline constexpr std::uint8_t NpcTrackUnseen = 0;

// One NPC on the map: its slot's record, its entity and where its path and reaction are.
struct NpcOnMap {
  std::size_t slot = 0;
  std::int32_t scriptId = 0;
  scene::Entity entity{};
  float half = 0.0F;
  bool autotalk = false;
  // map.c: entityCheckCollision skips NPCs with no HP left.
  bool solid = true;
  // entity.isOnScreen: off screen, utils2.c: isInvisible takes it out of the collision too.
  bool onScreen = true;
  // The waypoint path (MapDigimonEntity.path, hasWaypointTarget, waypointWaitTimer).
  std::size_t activeSection = 0;
  bool hasTarget = false;
  float waitSeconds = 0.0F;
  glm::vec3 target{};
  scene::Motion motion = scene::Motion::Idle;
  NpcBlocker blocker = NpcBlocker::None;
  // Held by a script (MapDigimonEntity.stopAnim) and the script's animation (NPC_ACTIVE_ANIM).
  bool held = false;
  std::int32_t scriptedAnimation = 0;
  // How far it is in its reaction to the player (MapDigimonEntity.lookAtTamerState): 0 while it
  // has not seen the player, and its path runs only then.
  std::uint8_t trackState = NpcTrackUnseen;
  bool mirrored = false;

  // overworld.c: clearMapAITable: the path and the reaction to the player start over.
  void restart() {
    activeSection = 0;
    hasTarget = false;
    trackState = NpcTrackUnseen;
  }
  // map.c: entityCheckCollision: only a solid NPC on screen collides.
  [[nodiscard]] bool collides() const { return solid && onScreen; }
};

// An NPC as it stood: where, and how far along its path and its reaction to the player.
struct NpcSnapshot {
  NpcOnMap npc;
  scene::Transform stood;
};

// The map's NPC records and the NPCs the story put on the map from them, by slot.
class NpcRoster {
public:
  // The world must outlive the NPCs.
  explicit NpcRoster(scene::World& world) : world_{&world} {}

  // A new map: the NPCs of the last one go (overworld.c: removeMapEntities) and the map's records
  // are the ones the story can put on the map.
  void enterMap(std::span<const assets::MapNpc> records);
  // The map's NPC record in a slot, or nothing.
  [[nodiscard]] const assets::MapNpc* record(std::size_t slot) const;

  // Puts the record's NPC on the map at its place, replacing the one in that slot. False, and
  // nothing changes, when the record is of another species or there is no such record. With a
  // snapshot it stands as it did then.
  bool spawn(const NpcSpawn& spawn, const NpcSnapshot* as = nullptr);
  // Takes an NPC off the map (scriptUnloadEntity). False when no NPC has that script id.
  bool unload(std::int32_t scriptId);
  // Takes the slot's NPC off the map and tells how it stood; false when it is not on it.
  bool unloadAt(std::size_t slot, NpcSnapshot* stood = nullptr);

  // The entity of an NPC on the map, by script id (script_value.c: scriptIdToEntityId).
  [[nodiscard]] std::optional<scene::Entity> entityOf(std::int32_t scriptId) const;
  // Where an NPC on the map stands now, in world axes, by script id.
  [[nodiscard]] std::optional<glm::vec3> positionOf(std::int32_t scriptId) const;
  // The record of the NPC on the map with that script id, or nothing: a map can hold several
  // records with one script id (a shop's keepers), and only the spawned one is the character
  // (script_value.c: getSpeakerName reads ENTITY_TABLE[scriptIdToEntityId(id)]->type).
  [[nodiscard]] const assets::MapNpc* recordOf(std::int32_t scriptId) const;
  // Its entity instance, FirstNpcInstance + its record's slot (the scripts' move slot).
  [[nodiscard]] std::optional<std::size_t> instanceOf(std::int32_t scriptId) const;
  // The same by the NPC's slot (its map record), for what tells apart NPCs that share a script id
  // (a map's wild NPCs of one species): the battle's fighters, which are entities (btl.c:
  // handleBattleStart fills COMBAT_DATA.player.entityIds). Nothing when that slot's NPC is not on
  // the map.
  [[nodiscard]] std::optional<scene::Entity> entityAt(std::size_t slot) const;
  [[nodiscard]] std::optional<glm::vec3> positionAt(std::size_t slot) const;
  // The slot of the NPC on an entity, or nothing.
  [[nodiscard]] std::optional<std::size_t> slotOf(scene::Entity entity) const;
  // The NPCs with HP left (map.c: entityCheckCollision skips the others), by slot, on screen or
  // not: the state trace lists them all.
  [[nodiscard]] std::vector<NpcBody> bodies() const;

  // The NPC on the map with that script id, or in that slot, or nothing.
  [[nodiscard]] auto* find(this auto& self, std::int32_t scriptId) {
    const auto found = std::ranges::find(self.npcs_, scriptId, &NpcOnMap::scriptId);
    return found != self.npcs_.end() ? &*found : nullptr;
  }
  [[nodiscard]] auto* findSlot(this auto& self, std::size_t slot) {
    const auto found = std::ranges::find(self.npcs_, slot, &NpcOnMap::slot);
    return found != self.npcs_.end() ? &*found : nullptr;
  }
  // Every NPC on the map, by slot.
  [[nodiscard]] auto& all(this auto& self) { return self.npcs_; }

private:
  scene::World* world_;
  std::vector<assets::MapNpc> records_;
  std::vector<NpcOnMap> npcs_;
};

} // namespace dwe::game::field
