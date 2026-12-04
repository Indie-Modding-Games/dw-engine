#pragma once

#include <dwe/game/battle/combatant.hpp>

#include <glm/vec3.hpp>

#include <cmath>
#include <cstdint>

namespace dwe::app {

// The battle's positions are the field's, in world axes, on the ground.
[[nodiscard]] inline game::battle::Point battlePointOf(glm::vec3 world) {
  return {.x = static_cast<std::int32_t>(std::lround(world.x)),
          .z = static_cast<std::int32_t>(std::lround(world.z))};
}

} // namespace dwe::app
