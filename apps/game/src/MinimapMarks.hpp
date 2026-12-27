#pragma once

#include <CoreMath.hpp>
#include <MapDocument.hpp>
#include <UiMinimap.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "minimap_enemies.hpp"

namespace dwe::app {

// The minimap's marks of the ways out of the map and of who there is to talk to (an engine
// improvement; the original has no minimap). They tell no secret: a way out is marked where the
// field would take it now, waits on the rim and has a name only when the player has been where it
// leads, and somebody is marked once the player has come near with them in the window.

// The setting with the text key of the place the nearest way out leads to; empty with none near.
inline constexpr std::string_view MinimapExitSetting = "hud.minimap_exit";
// How near the player is to a way out, in world units, when it says where it leads.
inline constexpr float MinimapExitNear = 350.0F;
// How near the player comes to somebody before they are marked.
inline constexpr float MinimapPeopleNear = 1200.0F;

struct MinimapDoor {
  // Its cells, from corner to corner, and the middle of the one nearest their centre.
  glm::vec2 from{0.0F};
  glm::vec2 to{0.0F};
  glm::vec2 at{0.0F};
  std::string target;
  bool visited = false;
};

// Where the cells with a trigger lead now, or nothing when they do not change the map or are shut.
using DoorTarget = std::function<std::optional<std::string>(std::int32_t trigger)>;
using MapVisited = std::function<bool(std::string_view map)>;

// The ways out of a map: each group of cells that touch and have one trigger.
[[nodiscard]] std::vector<MinimapDoor> minimapDoors(const assets::MapCollision& collision,
                                                    const DoorTarget& targetOf,
                                                    const MapVisited& visited);

// The visited door nearest to a place, no farther from it than MinimapExitNear.
[[nodiscard]] const MinimapDoor* doorNear(std::span<const MinimapDoor> doors, glm::vec2 place);

// Somebody on the map, by the slot of their record.
struct MinimapPerson {
  std::size_t slot = 0;
  std::int32_t scriptId = 0;
  glm::vec2 at{0.0F};
  bool inWindow = false;
};

// Who the player has met on the map they are on.
class MinimapPeople {
public:
  void enterMap() { met_.clear(); }
  // Notices who is in the window and near the player.
  void meet(std::span<const MinimapPerson> people, glm::vec2 player);
  // The marks of those met who talk or sell and do not fight.
  [[nodiscard]] std::vector<ui::MinimapMark> marks(std::span<const MinimapPerson> people,
                                                   const MapSections& sections) const;

private:
  std::set<std::size_t> met_;
};

[[nodiscard]] std::vector<ui::MinimapMark> doorMarks(std::span<const MinimapDoor> doors);

} // namespace dwe::app
