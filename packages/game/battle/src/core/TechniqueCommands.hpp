#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "BattleState.hpp"

namespace dwe::game::battle {

// The technique commands a menu offers for the fighter's equipped moves, from the fourth slot down
// (the classic menu of battle_setup.c and the Folder strip share this order). The battle's menu
// building only: the package does not export it.
inline std::vector<Command> techniqueCommands(
    const std::array<std::optional<MoveRef>, EquippedSlots>& moves) {
  std::vector<Command> commands;
  for (const Command technique :
       {Command::Technique4, Command::Technique3, Command::Technique2, Command::Technique1}) {
    const auto slot =
        static_cast<std::size_t>(technique) - static_cast<std::size_t>(Command::Technique1);
    if (moves.at(slot)) {
      commands.push_back(technique);
    }
  }
  return commands;
}

} // namespace dwe::game::battle
