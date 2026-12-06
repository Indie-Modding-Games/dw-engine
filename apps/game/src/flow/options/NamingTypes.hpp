#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "new_game_scene_rules.hpp"

namespace dwe::app {

inline constexpr std::string_view NamingBoxDocument = "naming_box";

// The longest name with the "Long names" option (an engine improvement,
// apps/docs/modules/apps/game.md): twelve letters, as many as the original's name box holds at its
// 12-pixel spacing (149 pixels wide); without the option the ruleset's length, six letters in the
// original.
inline constexpr std::size_t LongNameLength = 12;

// The letters a name may have under `rules`, with or without the "Long names" option.
[[nodiscard]] inline std::size_t nameLength(const NamingRules& rules, bool longNames) {
  return longNames && rules.length < LongNameLength ? LongNameLength : rules.length;
}

// Whose name the box asks for (script_menu.c: NAMING_BOX_FLAG bit 0).
enum class NameTarget : std::uint8_t { Tamer, Partner };

// The box's buttons beside the letters.
enum class NamingButton : std::uint8_t { Back, Ok };

// A place of the cursor: a button, or a cell by side, row and column.
struct NamingSpot {
  std::optional<NamingButton> button;
  std::size_t side = 0;
  std::size_t row = 0;
  std::size_t column = 0;
};

} // namespace dwe::app
