#pragma once

#include <CoreMath.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

#include "motion/MotionSlots.hpp"
#include "motion/MoveTicker.hpp"

namespace dwe::game::story::motion {

// The orders that walk a character on its walk clip (script_interp.c: scriptInstruction46to58).
class WalkOrders {
public:
  // The slots, the ticker and the port must outlive the orders.
  WalkOrders(MotionSlots& slots, MoveTicker& ticker, ScriptCharactersPort& characters)
      : slots_{&slots}, ticker_{&ticker}, characters_{&characters} {}

  // entity_walk_to: walks with the walk animation `animation` to the cell of the point (x, z).
  void walkTo(std::int64_t character, std::int64_t x, std::int64_t z, std::int64_t animation);
  // entity_walk_to_entity: walks to the cell of `target`, or until it touches a character.
  void walkToCharacter(std::int64_t character, std::int64_t animation, std::int64_t target);
  // entity_walk_to_with_camera and entity_walk_to_entity_with_camera: the same, and the camera
  // follows the walker (tamer.c: tickEntityWalkTo with useCamera).
  void walkToWithCamera(std::int64_t character, std::int64_t x, std::int64_t z,
                        std::int64_t animation);
  void walkToCharacterWithCamera(std::int64_t character, std::int64_t animation,
                                 std::int64_t target);

private:
  void walk(std::string_view order, std::int64_t character, std::optional<std::int64_t> target,
            glm::vec3 point, std::int64_t animation, bool withCamera);

  MotionSlots* slots_;
  MoveTicker* ticker_;
  ScriptCharactersPort* characters_;
};

} // namespace dwe::game::story::motion
