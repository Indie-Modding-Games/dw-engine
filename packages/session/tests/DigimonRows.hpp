#pragma once

#include <DigimonTable.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Made-up rows of data/digimon for the session tests, as a table row or as the pack's YAML.
namespace dwe::session::testing {

// A made-up rookie with `moves` in its move slots, an empty name leaving the slot free.
inline assets::DigimonRow madeUpRow(std::string id, std::int32_t index,
                                    std::vector<std::string> moves) {
  assets::DigimonRow row;
  row.id = std::move(id);
  row.index = index;
  row.name = row.id;
  row.radius = 100;
  row.type = 2;
  row.level = 3;
  row.special = {1, std::nullopt, std::nullopt};
  for (std::size_t slot = 0; slot < moves.size(); ++slot) {
    if (!moves[slot].empty()) {
      row.moves.at(slot) = moves[slot];
    }
  }
  return row;
}

// A made-up entry of data/digimon.yaml named after its id: no drop and no move.
inline std::string digimonYamlRow(std::string_view id, std::int32_t index, std::int32_t level,
                                  std::string_view fileName = "null") {
  constexpr int MoveSlots = 16;
  std::string moves = "null";
  for (int slot = 1; slot < MoveSlots; ++slot) {
    moves += ", null";
  }
  return std::format("- id: \"{0}\"\n"
                     "  index: {1}\n"
                     "  name: \"{0}\"\n"
                     "  file_name: {2}\n"
                     "  bone_count: 1\n"
                     "  radius: 100\n"
                     "  height: 200\n"
                     "  type: 1\n"
                     "  level: {3}\n"
                     "  special: [0, null, null]\n"
                     "  drop_item: null\n"
                     "  drop_chance: 0\n"
                     "  moves: [{4}]\n",
                     id, index, fileName, level, moves);
}

} // namespace dwe::session::testing
