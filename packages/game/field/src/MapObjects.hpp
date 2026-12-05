#pragma once

#include <CoreMath.hpp>
#include <MapTable.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

// A 3D object of the map, a door model (map_object.c: loadDoors, Map3DObject), in world space.
struct MapObject3D {
  // The door model, DOOR\DOORnn.TMD.
  std::int32_t model = 0;
  glm::vec3 position{};
  float yaw = 0.0F;
};

// The map's 3D objects, by the slots the scripts name them by.
class MapObjects {
public:
  // Places the map's 3D objects from its door set, or none (map.c: loadMap calls loadDoors). The
  // slots keep the set's order, empty where it has no model, as scripts name them by slot.
  void place(const assets::MapDoorSet* doors);
  [[nodiscard]] std::span<const std::optional<MapObject3D>> slots() const { return objects_; }
  // Ticks one frame of a script's turn of the map object in `slot` toward `direction`; true when
  // it is done (map_object.c: tickRotateDoor).
  [[nodiscard]] bool turnByScript(std::int64_t slot, std::int64_t direction);

private:
  std::vector<std::optional<MapObject3D>> objects_;
};

} // namespace dwe::game::field
