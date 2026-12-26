#pragma once

#include <NpcRoster.hpp>
#include <NpcScripts.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

// Why an NPC is off the map: it only stood by a battle, it was one of the beaten, no one saw it as
// the battle started, or a loaded save keeps it off.
enum class NpcAbsence : std::uint8_t { Bystander, Beaten, Unseen, Saved };

// The slots a battle or a loaded save took off the map for the rest of its visit.
class NpcAbsences {
public:
  // The roster and the scripts must outlive these.
  NpcAbsences(NpcRoster& roster, NpcScripts& scripts) : roster_{&roster}, scripts_{&scripts} {}

  // A battle takes the slot's NPC off the map until the map loads again (btl.c:
  // handleBattleStart:277, battle_setup.c:316, battle_main.c:783-808: isOnMap 0): unloadAt, and
  // the slot is remembered (goneUntilReload) until a script puts it back or the map changes.
  bool takeOffUntilReload(std::size_t slot, NpcAbsence why = NpcAbsence::Bystander);
  // The battle is over (battle_main.c:820 and :833: isOnMap 1): the unseen ones stand where they
  // stood, but for the ones the story took off meanwhile. How many came back.
  std::size_t returnUnseen();
  // The slots a battle took off this visit of the map, ascending (the save keeps them).
  [[nodiscard]] std::span<const std::size_t> goneUntilReload() const { return gone_; }
  // A load of a game saved on this map (an engine rule: the original saves only where no battle
  // took anyone off): the slots the save kept stay off for the rest of the visit, as if the game
  // had never left it. Those on the map go now and nothing spawns them again until the map
  // changes, the map-head section's spawns included.
  void keepOffUntilReload(std::span<const std::size_t> slots);

  // Whether a loaded save keeps the slot off the map.
  [[nodiscard]] bool keepsOff(std::size_t slot) const {
    const auto why = why_.find(slot);
    return why != why_.end() && why->second == NpcAbsence::Saved;
  }
  // The story puts the slot's NPC on the map, or tries to while a loaded save keeps it off: what it
  // comes back with.
  void remember(const NpcSpawn& spawn) { spawns_.insert_or_assign(spawn.slot, spawn); }
  // A script put the slot's NPC back.
  void arrived(std::size_t slot);
  // The story takes the NPC with that script id off the map (overworld.c: scriptUnloadEntity), also
  // when a battle already had: nothing brings it back. False when none was on the map.
  bool unload(std::int32_t scriptId);
  // The story names an NPC a battle sent off the map while it only stood by: it is back at its
  // record's place. A beaten one stays off, and one on the map stays as it is. The original keeps
  // it off (isOnMap 0) and plays its scene with nobody there. True when it came back.
  bool bringBack(std::int32_t scriptId);
  // The same for an NPC the story picks as a fighter, which fights even if a battle took it off
  // beaten (btl.c: handleBattleStart puts the predefined enemies in the fight, on the map or not).
  bool bringBackToFight(std::int32_t scriptId);
  // A new map.
  void clear() {
    gone_.clear();
    why_.clear();
    unseen_.clear();
    spawns_.clear();
  }

private:
  // How the first gone NPC with that script id, the beaten ones too or not, comes back; nothing
  // when none is gone.
  [[nodiscard]] std::optional<NpcSpawn> returning(std::int32_t scriptId, bool beatenToo) const;
  bool returnToMap(std::int32_t scriptId, bool beatenToo);

  NpcRoster* roster_;
  NpcScripts* scripts_;
  std::vector<std::size_t> gone_;
  std::map<std::size_t, NpcAbsence> why_;
  std::vector<NpcSnapshot> unseen_;
  std::map<std::size_t, NpcSpawn> spawns_;
};

} // namespace dwe::game::field
