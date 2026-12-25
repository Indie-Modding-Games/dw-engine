#pragma once

#include <CoreMath.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

// A 3D object of the map, a door model (map_object.c: loadDoors, Map3DObject), in the original's
// units.
struct MapObject3D {
  // The door model, DOOR\DOORnn.TMD.
  std::int32_t model = 0;
  glm::ivec3 place{};
  // Round the upright axis, and round the X axis (a lid's): 4096 a full turn.
  std::int32_t rotation = 0;
  std::int32_t tilt = 0;
  // Its rotation as placed.
  std::int32_t rest = 0;

  // In world space.
  [[nodiscard]] glm::mat4 transform() const;
};

// What moves an object on a script's turn.
struct MapObjectTurn;

// The map's 3D objects, by the slots the scripts name them by.
class MapObjects {
public:
  struct Place {
    // The map's door set, or none.
    const assets::MapDoorSet* doors = nullptr;
    // The turns a pack gives some of them.
    std::span<const assets::MapDoorTurn> turns;
    // The original's index of the map, when it is one of its maps.
    std::optional<std::int32_t> originalMap;
  };

  // Places the map's 3D objects from its door set (map.c: loadMap calls loadDoors), each as the set
  // has it. The slots keep the set's order, empty where it has no model, as scripts name them by
  // slot.
  void place(const Place& at);
  [[nodiscard]] std::span<const std::optional<MapObject3D>> slots() const { return objects_; }
  // The other leaf of an object that is drawn twice (map_object.c: renderDoors), or nothing.
  [[nodiscard]] static std::optional<MapObject3D> otherLeaf(const MapObject3D& object);
  // Ticks one frame of a script's turn of the map object in `slot` toward `direction`; true when
  // it is done (map_object.c: tickRotateDoor).
  [[nodiscard]] bool turnByScript(std::int64_t slot, std::int64_t direction);

private:
  [[nodiscard]] std::optional<MapObjectTurn> turnOf(std::size_t slot) const;

  std::vector<std::optional<MapObject3D>> objects_;
  std::vector<assets::MapDoorTurn> turns_;
  std::optional<std::int32_t> originalMap_;
  // The frames of the turn under way; one count for all the objects, as the original's
  // (MAP_OBJ_ROTATE_TIMER).
  std::int32_t turned_ = 0;
};

} // namespace dwe::game::field
