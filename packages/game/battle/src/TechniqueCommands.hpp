#pragma once

#include <vector>

#include "BattleState.hpp"

namespace dwe::game::battle {

inline std::vector<Command> techniqueCommands(
    const std::array<std::optional<std::string>, EquippedSlots>& moves) {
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
