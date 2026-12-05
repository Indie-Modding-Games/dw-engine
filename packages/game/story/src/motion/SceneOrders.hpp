#pragma once

#include <cstdint>

#include "motion/MotionSlots.hpp"

namespace dwe::game::story::motion {

// The orders that move the camera and the map's objects (script_interp.c: scriptInstruction46to58
// and scriptInstruction64to7E).
class SceneOrders {
public:
  // The slots and the port must outlive the orders.
  SceneOrders(MotionSlots& slots, ScriptCharactersPort& characters)
      : slots_{&slots}, characters_{&characters} {}

  // rotate_3d_object: turns or slides a 3D object of the map in the first object slot
  // (SCRIPT_MOVEMENT[11]); `direction` is the original's signed byte.
  void turnMapObject(std::int64_t object, std::int64_t direction);
  // move_object_to: moves the map's sprite object to (x, y) in background pixels in `steps`
  // frames, in the object slot `slot` (SCRIPT_MOVEMENT[12 + slot]).
  void moveMapSprite(std::int64_t slot, std::int64_t object, std::int64_t steps, std::int64_t x,
                     std::int64_t y);
  // move_camera_to and move_camera_to_entity: pans the camera in `frames` frames.
  void cameraTo(std::int64_t frames, std::int64_t x, std::int64_t z);
  void cameraToCharacter(std::int64_t character, std::int64_t frames);

private:
  MotionSlots* slots_;
  ScriptCharactersPort* characters_;
};

} // namespace dwe::game::story::motion
