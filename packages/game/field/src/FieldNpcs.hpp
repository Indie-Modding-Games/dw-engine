#pragma once

#include <FieldRules.hpp>
#include <MapDocument.hpp>
#include <NpcAbsences.hpp>
#include <NpcMirrors.hpp>
#include <NpcRoster.hpp>
#include <NpcScripts.hpp>
#include <NpcTalk.hpp>
#include <NpcValues.hpp>
#include <NpcWalk.hpp>
#include <SceneWorld.hpp>

#include <span>

// The map's NPCs on the field (overworld.c: loadMapDigimon, scriptSetDigimon,
// NPCEntityTickOverworld; map.c: entityCheckCollision, collisionGrace): the story puts them on the
// map from the map's NPC records, they walk their waypoint paths, block and are blocked by the
// other characters, and report the touches and talks that run their script section.
namespace dwe::game::field {

class FieldNpcs {
public:
  // The world must outlive the NPCs.
  FieldNpcs(scene::World& world, NpcRules rules, float frameSeconds);
  FieldNpcs(const FieldNpcs&) = delete;
  FieldNpcs& operator=(const FieldNpcs&) = delete;
  FieldNpcs(FieldNpcs&&) = delete;
  FieldNpcs& operator=(FieldNpcs&&) = delete;
  ~FieldNpcs() = default;

  // A new map: the NPCs of the last one go (overworld.c: removeMapEntities) and the map's records
  // are the ones the story can put on the map.
  void enterMap(std::span<const assets::MapNpc> records);
  // Puts the record's NPC on the map at its place, replacing the one in that slot. False, and
  // nothing changes, when the record is of another species, there is no such record or a loaded
  // save keeps the slot off the map.
  bool spawn(const NpcSpawn& spawn);

  [[nodiscard]] auto& roster(this auto& self) { return self.roster_; }
  [[nodiscard]] auto& scripts(this auto& self) { return self.scripts_; }
  [[nodiscard]] auto& mirrors(this auto& self) { return self.mirrors_; }
  [[nodiscard]] auto& talk(this auto& self) { return self.talk_; }
  [[nodiscard]] auto& walk(this auto& self) { return self.walk_; }
  [[nodiscard]] auto& absences(this auto& self) { return self.absences_; }

private:
  NpcRoster roster_;
  NpcScripts scripts_;
  NpcMirrors mirrors_;
  NpcTalk talk_;
  NpcWalk walk_;
  NpcAbsences absences_;
};

} // namespace dwe::game::field
