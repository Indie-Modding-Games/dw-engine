#include "MinimapMarks.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace dwe::app {
namespace {

constexpr int Size = assets::MapCollision::Size;

std::size_t indexOf(assets::CollisionCell cell) {
  return (static_cast<std::size_t>(cell.row) * Size) + static_cast<std::size_t>(cell.column);
}

glm::vec2 centreOf(assets::CollisionCell cell) {
  const glm::vec3 centre = assets::collisionCellCenter(cell);
  return {centre.x, centre.z};
}

// The cells that touch another one, also by a corner, and itself.
std::vector<assets::CollisionCell> cellsBy(assets::CollisionCell at) {
  std::vector<assets::CollisionCell> cells;
  for (int row = std::max(at.row - 1, 0); row <= std::min(at.row + 1, Size - 1); ++row) {
    for (int column = std::max(at.column - 1, 0); column <= std::min(at.column + 1, Size - 1);
         ++column) {
      cells.push_back({.column = column, .row = row});
    }
  }
  return cells;
}

// The joined cells with `start`'s trigger.
std::vector<assets::CollisionCell> groupOf(const assets::MapCollision& collision,
                                           assets::CollisionCell start, std::vector<bool>& seen) {
  const std::optional<std::uint8_t> trigger = collision.trigger(start);
  std::vector<assets::CollisionCell> cells{start};
  seen[indexOf(start)] = true;
  for (std::size_t next = 0; next < cells.size(); ++next) {
    for (const assets::CollisionCell cell : cellsBy(cells[next])) {
      if (!seen[indexOf(cell)] && collision.trigger(cell) == trigger) {
        seen[indexOf(cell)] = true;
        cells.push_back(cell);
      }
    }
  }
  return cells;
}

MinimapDoor doorOf(std::span<const assets::CollisionCell> cells) {
  MinimapDoor door{.from = glm::vec2{std::numeric_limits<float>::max()},
                   .to = glm::vec2{std::numeric_limits<float>::lowest()},
                   .at = {},
                   .target = {}};
  for (const assets::CollisionCell cell : cells) {
    const glm::vec2 centre = centreOf(cell);
    door.from = glm::min(door.from, centre - (assets::CollisionCellSize / 2.0F));
    door.to = glm::max(door.to, centre + (assets::CollisionCellSize / 2.0F));
  }
  const glm::vec2 middle = (door.from + door.to) / 2.0F;
  door.at = centreOf(*std::ranges::min_element(cells, {}, [&](assets::CollisionCell cell) {
    return glm::distance(centreOf(cell), middle);
  }));
  return door;
}

} // namespace

std::vector<MinimapDoor> minimapDoors(const assets::MapCollision& collision,
                                      const DoorTarget& targetOf, const MapVisited& visited) {
  std::vector<MinimapDoor> doors;
  std::vector<bool> seen(static_cast<std::size_t>(Size) * Size, false);
  for (int row = 0; row < Size; ++row) {
    for (int column = 0; column < Size; ++column) {
      const assets::CollisionCell cell{.column = column, .row = row};
      const std::optional<std::uint8_t> trigger = collision.trigger(cell);
      if (seen[indexOf(cell)] || !trigger || *trigger == 0) {
        continue;
      }
      const std::vector<assets::CollisionCell> cells = groupOf(collision, cell, seen);
      if (std::optional<std::string> target = targetOf(*trigger)) {
        MinimapDoor door = doorOf(cells);
        door.visited = visited(*target);
        door.target = std::move(*target);
        doors.push_back(std::move(door));
      }
    }
  }
  return doors;
}

const MinimapDoor* doorNear(std::span<const MinimapDoor> doors, glm::vec2 place) {
  const MinimapDoor* nearest = nullptr;
  float reach = MinimapExitNear;
  for (const MinimapDoor& door : doors) {
    const float distance = glm::distance(place, glm::clamp(place, door.from, door.to));
    if (door.visited && distance <= reach) {
      nearest = &door;
      reach = distance;
    }
  }
  return nearest;
}

void MinimapPeople::meet(std::span<const MinimapPerson> people, glm::vec2 player) {
  for (const MinimapPerson& person : people) {
    if (person.inWindow && glm::distance(person.at, player) <= MinimapPeopleNear) {
      met_.insert(person.slot);
    }
  }
}

std::vector<ui::MinimapMark> MinimapPeople::marks(std::span<const MinimapPerson> people,
                                                  const MapSections& sections) const {
  std::vector<ui::MinimapMark> marks;
  for (const MinimapPerson& person : people) {
    const bool sells = sections.selling.contains(person.scriptId);
    if (met_.contains(person.slot) && !sections.fighting.contains(person.scriptId) &&
        (sells || sections.talking.contains(person.scriptId))) {
      marks.push_back({.x = person.at.x,
                       .z = person.at.y,
                       .kind = sells ? ui::MinimapMarkKind::Shop : ui::MinimapMarkKind::Talker});
    }
  }
  return marks;
}

std::vector<ui::MinimapMark> doorMarks(std::span<const MinimapDoor> doors) {
  std::vector<ui::MinimapMark> marks;
  marks.reserve(doors.size());
  for (const MinimapDoor& door : doors) {
    marks.push_back({.x = door.at.x,
                     .z = door.at.y,
                     .kind = ui::MinimapMarkKind::Door,
                     .pinned = door.visited});
  }
  return marks;
}

} // namespace dwe::app
