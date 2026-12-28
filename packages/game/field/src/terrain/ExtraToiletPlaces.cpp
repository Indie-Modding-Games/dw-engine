#include <CoreLog.hpp>
#include <FieldTerrain.hpp>

#include <algorithm>
#include <iterator>
#include <utility>

namespace dwe::game::field {

void ExtraToiletPlaces::set(std::vector<ExtraToilet> toilets) {
  clear();
  toilets_ = std::move(toilets);
  fitAll();
  place();
}

void ExtraToiletPlaces::fitAll() {
  fitted_.clear();
  std::ranges::transform(toilets_, std::back_inserter(fitted_),
                         [this](const ExtraToilet& toilet) { return toilet.fitted(partner_); });
}

bool ExtraToiletPlaces::fit(const PartnerRoom& partner, std::span<const glm::vec3> standing) {
  partner_ = partner;
  bool changed = false;
  for (std::size_t index = 0; index < toilets_.size(); ++index) {
    ExtraToilet next = toilets_[index].fitted(partner);
    ExtraToilet& now = fitted_[index];
    if (next.map != *mapId_ || next.booth.side == now.booth.side) {
      now.standing = next.standing;
      continue;
    }
    if (on_ && std::ranges::any_of(standing, [&next](const glm::vec3& point) {
          return next.covers(point, assets::CollisionCellSize);
        })) {
      continue;
    }
    now = std::move(next);
    changed = true;
  }
  if (changed) {
    clear();
    place();
  }
  return changed;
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
  return taken == cells_.end() ? nullptr : &fitted_.at(taken->toilet);
}

std::vector<const ExtraToilet*> ExtraToiletPlaces::here() const {
  std::vector<const ExtraToilet*> here;
  if (on_) {
    for (const ExtraToilet& toilet : fitted_) {
      if (toilet.map == *mapId_) {
        here.push_back(&toilet);
      }
    }
  }
  return here;
}

void ExtraToiletPlaces::placeOnNew() {
  cells_.clear();
  fitAll();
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
      collision_->setValue(cell, trigger ? static_cast<std::uint8_t>(bodies_->rules.triggers.toilet)
                                         : assets::MapCollision::BlockedBit);
      cells_.push_back({.cell = cell, .toilet = index, .trigger = trigger});
    }
  };
  for (std::size_t index = 0; index < fitted_.size(); ++index) {
    if (fitted_[index].map != *mapId_) {
      continue;
    }
    for (const assets::CollisionCell cell : fitted_[index].footprint()) {
      take(cell, index, false);
    }
    for (const assets::CollisionCell cell : fitted_[index].frontCells()) {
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
