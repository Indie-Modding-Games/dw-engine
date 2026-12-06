#include <PartnerTrail.hpp>
#include <PlayerTrail.hpp>

#include <algorithm>
#include <cstdlib>

#include "partner/PartnerUnits.hpp"

namespace dwe::game::field {

namespace {

using assets::CollisionCell;

// map.c: isFiveTileWidePathBlocked tests the line and two parallel ones to each side.
constexpr std::int32_t SightSpread = 2;

// map.c: isFiveTileWidePathBlocked: the line between two cells, or one of the lines beside it.
bool sightBlocked(const assets::MapCollision& map, CollisionCell from, CollisionCell to) {
  const bool alongX = std::abs(to.column - from.column) >= std::abs(to.row - from.row);
  for (std::int32_t offset = -SightSpread; offset <= SightSpread; ++offset) {
    const CollisionCell shift = alongX ? CollisionCell{.column = 0, .row = offset}
                                       : CollisionCell{.column = offset, .row = 0};
    if (isCellLineBlocked(map, {.column = from.column + shift.column, .row = from.row + shift.row},
                          {.column = to.column + shift.column, .row = to.row + shift.row})) {
      return true;
    }
  }
  return false;
}

} // namespace

CollisionCell PartnerTrail::cellOf(OriginalPoint point) {
  CollisionCell cell{.column = originalCellIndex(point.x) + OriginalGridOrigin,
                     .row = OriginalGridOrigin - originalCellIndex(point.z)};
  if (point.x < 0) {
    --cell.column;
  }
  if (point.z > 0) {
    --cell.row;
  }
  return cell;
}

OriginalPoint PartnerTrail::centreOf(CollisionCell cell) {
  return {.x = ((cell.column - OriginalGridOrigin) * OriginalCellSize) + (OriginalCellSize / 2),
          .z = ((OriginalGridOrigin - cell.row) * OriginalCellSize) - (OriginalCellSize / 2)};
}

CollisionCell& PartnerTrail::at(std::int32_t index) {
  return cells_.at(static_cast<std::size_t>(index % Capacity));
}

const CollisionCell& PartnerTrail::at(std::int32_t index) const {
  return cells_.at(static_cast<std::size_t>(index % Capacity));
}

void PartnerTrail::forget(OriginalPoint player) {
  current_ = 0;
  count_ = 0;
  cells_.fill({});
  playerCell_ = cellOf(player);
}

void PartnerTrail::tick(const assets::MapCollision* map, OriginalPoint player,
                        OriginalPoint partner) {
  const CollisionCell cell = cellOf(player);
  const bool moved = cell != playerCell_ && map != nullptr;
  const bool hidden = moved && sightBlocked(*map, cell, cellOf(partner));
  if (moved && !hidden) {
    forget(player);
  } else if (hidden && count_ == 0) {
    // initializePartnerWaypoint takes the player's cell as the last one seen first.
    forget(player);
    at(current_) = playerCell_;
    ++count_;
  } else if (hidden && sightBlocked(*map, cell, at(current_ + count_ - 1))) {
    at(current_ + count_) = playerCell_;
    ++count_;
  }
  if (count_ >= 2 && map != nullptr) {
    dropSeen(*map, cell);
  }
  playerCell_ = cell;
}

void PartnerTrail::dropSeen(const assets::MapCollision& map, CollisionCell player) {
  // The first of the second, third and fourth newest cells in the player's sight makes the newer
  // ones unnecessary.
  for (std::int32_t back = 0; back < 3; ++back) {
    const std::int32_t index = (current_ + count_ - 2 - back) % Capacity;
    if (!sightBlocked(map, player, at(index))) {
      count_ -= back + 1;
      return;
    }
    if (index == current_) {
      return;
    }
  }
}

void PartnerTrail::tickBattle(const assets::MapCollision& map, OriginalPoint player,
                              OriginalPoint partner) {
  const CollisionCell cell = cellOf(partner);
  if (cell != battleCell_) {
    if (!sightBlocked(map, cellOf(player), cell)) {
      forget(player);
    } else if (count_ == 0) {
      forget(player);
      at(current_) = battleCell_;
      ++count_;
    } else if (sightBlocked(map, cell, at(current_))) {
      // The trail moves back one place and the left cell becomes its head; a full trail drops its
      // newest cell (the original's ring of 30 wraps onto it).
      for (std::int32_t n = std::min(count_, Capacity - 1); n > 0; --n) {
        at(current_ + n) = at(current_ + n - 1);
      }
      at(current_) = battleCell_;
      count_ = std::min(count_ + 1, Capacity);
    }
  }
  battleCell_ = cell;
}

std::optional<CollisionCell> PartnerTrail::head() const {
  if (count_ == 0) {
    return std::nullopt;
  }
  return at(current_);
}

void PartnerTrail::pop() {
  --count_;
  current_ = (current_ + 1) % Capacity;
}

std::vector<CollisionCell> PartnerTrail::cells() const {
  std::vector<CollisionCell> cells;
  for (std::int32_t i = 0; i < count_; ++i) {
    cells.push_back(at(current_ + i));
  }
  return cells;
}

} // namespace dwe::game::field
