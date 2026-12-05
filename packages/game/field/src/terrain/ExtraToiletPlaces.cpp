#include <CoreLog.hpp>
#include <FieldTerrain.hpp>

#include <algorithm>
#include <utility>

namespace dwe::game::field {

void ExtraToiletPlaces::set(std::vector<ExtraToilet> toilets) {
  clear();
  toilets_ = std::move(toilets);
  place();
}

void ExtraToiletPlaces::setOn(bool on) {
  if (on == on_) {
    return;
  }
  on_ = on;
  if (on) {
    place();
  } else {
    clear();
  }
}

const ExtraToilet* ExtraToiletPlaces::at(assets::CollisionCell cell) const {
  const auto taken = std::ranges::find_if(
      cells_, [cell](const Cell& taken) { return taken.trigger && taken.cell == cell; });
  return taken == cells_.end() ? nullptr : &toilets_.at(taken->toilet);
}

std::vector<const ExtraToilet*> ExtraToiletPlaces::here() const {
  std::vector<const ExtraToilet*> here;
  if (on_) {
    for (const ExtraToilet& toilet : toilets_) {
      if (toilet.map == *mapId_) {
        here.push_back(&toilet);
      }
    }
  }
  return here;
}

void ExtraToiletPlaces::placeOnNew() {
  cells_.clear();
  place();
}

void ExtraToiletPlaces::place() {
  if (!on_ || !cells_.empty()) {
    return;
  }
  // Only free cells change: a wall, a warp or another trigger stays as the map has it.
  const auto take = [this](assets::CollisionCell cell, std::size_t index, bool trigger) {
    if (assets::MapCollision::contains(cell) &&
        collision_->kind(cell) == assets::CollisionKind::Free) {
      collision_->setValue(cell, trigger
                                     ? static_cast<std::uint8_t>(bodies_->rules.triggers.toilet)
                                     : assets::MapCollision::BlockedBit);
      cells_.push_back({.cell = cell, .toilet = index, .trigger = trigger});
    }
  };
  for (std::size_t index = 0; index < toilets_.size(); ++index) {
    if (toilets_[index].map != *mapId_) {
      continue;
    }
    for (const assets::CollisionCell cell : toilets_[index].footprint()) {
      take(cell, index, false);
    }
    for (const assets::CollisionCell cell : toilets_[index].frontCells()) {
      take(cell, index, true);
    }
    core::logDebug("field: extra toilet {} on {}", index, *mapId_);
  }
}

void ExtraToiletPlaces::clear() {
  for (const Cell& taken : cells_) {
    collision_->setValue(taken.cell, 0);
  }
  cells_.clear();
}

} // namespace dwe::game::field
