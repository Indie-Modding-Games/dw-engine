#pragma once

#include <NpcRoster.hpp>

#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>

namespace dwe::game::field {

// The slots a battle or a loaded save took off the map for the rest of its visit.
class NpcAbsences {
public:
  // The roster must outlive these.
  explicit NpcAbsences(NpcRoster& roster) : roster_{&roster} {}

  // A battle takes the slot's NPC off the map until the map loads again (btl.c:
  // handleBattleStart:277, battle_setup.c:316, battle_main.c:783-808: isOnMap 0): unloadAt, and
  // the slot is remembered (goneUntilReload) until a script puts it back or the map changes.
  bool takeOffUntilReload(std::size_t slot);
  // The slots a battle took off this visit of the map, ascending (the save keeps them).
  [[nodiscard]] std::span<const std::size_t> goneUntilReload() const { return gone_; }
  // A load of a game saved on this map (an engine rule: the original saves only where no battle
  // took anyone off): the slots the save kept stay off for the rest of the visit, as if the game
  // had never left it. Those on the map go now and nothing spawns them again until the map
  // changes, the map-head section's spawns included.
  void keepOffUntilReload(std::span<const std::size_t> slots);

  // Whether a loaded save keeps the slot off the map.
  [[nodiscard]] bool keepsOff(std::size_t slot) const {
    return std::ranges::contains(keptOff_, slot);
  }
  // A script put the slot's NPC back.
  void arrived(std::size_t slot) { std::erase(gone_, slot); }
  // A new map.
  void clear() {
    gone_.clear();
    keptOff_.clear();
  }

private:
  NpcRoster* roster_;
  std::vector<std::size_t> gone_;
  std::vector<std::size_t> keptOff_;
};

} // namespace dwe::game::field
