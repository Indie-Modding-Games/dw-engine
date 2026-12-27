#pragma once

#include <UiMinimap.hpp>

#include <cstddef>

namespace dwe::ui {

inline std::size_t indexOf(const MinimapGrid& grid, int column, int row) {
  return (static_cast<std::size_t>(row) * static_cast<std::size_t>(grid.columns)) +
         static_cast<std::size_t>(column);
}

} // namespace dwe::ui
