#include <Field.hpp>
#include <FieldGrid.hpp>
#include <MoveTarget.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

using assets::CollisionCell;

// How many cells around a clicked cell to look for one the player can get to.
constexpr int ClickSearchCells = 3;

// The cells `ring` cells away from `centre`, around it.
std::vector<CollisionCell> ringAround(CollisionCell centre, int ring) {
  std::vector<CollisionCell> cells;
  for (int dz = -ring; dz <= ring; ++dz) {
    for (int dx = -ring; dx <= ring; ++dx) {
      if (std::max(std::abs(dx), std::abs(dz)) == ring) {
        cells.push_back({.column = centre.column + dx, .row = centre.row + dz});
      }
    }
  }
  return cells;
}

} // namespace

void MoveTarget::plan(const Field& field, glm::vec3 position, glm::vec3 target,
                      bool allowTargetWarp) {
  clear();
  const assets::MapCollision& collision = field.terrain().collision();
  const float radius = field.rules().player.radius;
  const CollisionCell clicked = assets::collisionCellAt(target);
  // Paths do not cross warps other than the one clicked.
  const auto passable = [&field, &collision, clicked, allowTargetWarp](CollisionCell cell) {
    return (allowTargetWarp && cell == clicked) ||
           !field.triggers().keepsOff(collision.trigger(cell).value_or(0));
  };
  // The clicked cell, or the nearest ring of cells around it with one the player can get to.
  for (int ring = 0; ring <= ClickSearchCells; ++ring) {
    path_ = findPath(collision, position, ringAround(clicked, ring), radius, passable);
    if (path_.empty()) {
      continue;
    }
    // In the clicked cell, the last step goes from its centre to the clicked point if nothing is in
    // the way.
    const glm::vec3 point{target.x, path_.back().y, target.z};
    const glm::vec3 centre = path_.back();
    const GridMove last = moveOnGrid(collision, centre, ground(point) - ground(centre), radius);
    if (ring == 0 && !last.blockedX && !last.blockedZ) {
      path_.push_back(point);
    }
    target_ = path_.back();
    return;
  }
}

void MoveTarget::clear() {
  target_.reset();
  path_.clear();
  stallSeconds_ = 0.0F;
}

// Walks from waypoint to waypoint, carrying what is left of the tick's distance from one to the
// next, so the player stays on the lines the path was planned on.
glm::vec2 MoveTarget::follow(const Field& field, glm::vec3& position, float distance) {
  const FieldRules& rules = field.rules();
  glm::vec2 facing{0.0F};
  float left = distance;
  while (left > 0.0F && !path_.empty()) {
    const glm::vec3 aim = path_.front();
    const float away = groundDistance(aim, position);
    if (away <= WaypointReach) {
      path_.erase(path_.begin());
      continue;
    }
    facing = (ground(aim) - ground(position)) / away;
    const float length = std::min(left, away);
    const GridMove move =
        moveOnGrid(field.terrain().collision(), position, facing * length, rules.player.radius);
    const bool blocked = move.blockedX || move.blockedZ;
    left -= blocked ? groundDistance(move.position, position) : length;
    position = move.position;
    if (!blocked) {
      if (length == away) {
        position.x = aim.x;
        position.z = aim.z;
        path_.erase(path_.begin());
      }
      continue;
    }
    if (groundDistance(aim, position) <= WaypointReach) {
      path_.erase(path_.begin());
      continue;
    }
    // A wall: sliding is all this tick can do. Pressed against it close to the end is there.
    if (path_.size() == 1 && groundDistance(aim, position) <= rules.input.arriveDistance) {
      path_.clear();
    }
    break;
  }
  if (path_.empty()) {
    target_.reset();
  }
  return facing;
}

void MoveTarget::noteProgress(float moved, float distance, float frame) {
  stallSeconds_ = moved < distance * StuckFraction ? stallSeconds_ + frame : 0.0F;
  if (stallSeconds_ <= PathStallSeconds) {
    return;
  }
  stallSeconds_ = 0.0F;
  if (!path_.empty()) {
    path_.erase(path_.begin());
  }
  if (path_.empty()) {
    target_.reset();
  }
}

} // namespace dwe::game::field
