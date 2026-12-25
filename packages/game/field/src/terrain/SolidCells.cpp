#include <FieldTerrain.hpp>

#include <algorithm>
#include <ranges>
#include <utility>

namespace dwe::game::field {

void SolidCells::set(std::vector<assets::CollisionCell> cells) {
  lift();
  cells_.clear();
  std::ranges::sort(cells, {},
                    [](assets::CollisionCell cell) { return std::pair{cell.row, cell.column}; });
  const auto repeated = std::ranges::unique(cells);
  cells.erase(repeated.begin(), repeated.end());
  for (const assets::CollisionCell cell : cells) {
    if (assets::MapCollision::contains(cell)) {
      cells_.push_back({.cell = cell});
    }
  }
  block();
}

std::uint8_t SolidCells::valueAt(assets::CollisionCell cell) const {
  const auto held = std::ranges::find(cells_, cell, &Cell::cell);
  return held != cells_.end() ? held->beneath : collision_->value(cell);
}

void SolidCells::lift() {
  for (const Cell& cell : cells_) {
    collision_->setValue(cell.cell, cell.beneath);
  }
}

void SolidCells::block() {
  for (Cell& cell : cells_) {
    cell.beneath = collision_->value(cell.cell);
    collision_->setValue(cell.cell, assets::MapCollision::BlockedBit);
  }
}

} // namespace dwe::game::field
