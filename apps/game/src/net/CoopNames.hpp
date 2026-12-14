#pragma once

#include <SaveSlots.hpp>

#include <span>
#include <string>

namespace dwe::app {

// What names this player in a room (#499).
struct CoopNameSources {
  // The online profile: its name, and whether the player gave one (else it is the language's
  // default).
  std::string profile;
  bool profileNamed = false;
  // The tamer of the save this game plays or the guest picked; empty before one is chosen.
  std::string chosen;
  // The tamer of the save played last; empty with no save.
  std::string recent;
};

// The profile's name when it has one; else the chosen save's tamer, the last played save's, and
// the profile's default only when there is none.
[[nodiscard]] std::string coopPlayerName(const CoopNameSources& sources);

// The tamer of the save written last that a game can play; empty with none.
[[nodiscard]] std::string newestTamer(std::span<const game::save::SlotInfo> slots);

} // namespace dwe::app
