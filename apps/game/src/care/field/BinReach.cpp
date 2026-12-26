#include "care/field/BinReach.hpp"

#include <MapDocument.hpp>
#include <PlayerWalk.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::app {

float distanceToBin(const game::carer::TrashBin& bin, glm::vec3 at) {
  const glm::vec3 cell =
      assets::collisionCellMin(assets::collisionCellAt(assets::toWorldPosition({bin.x, 0, bin.z})));
  const float x = std::clamp(at.x, cell.x, cell.x + assets::CollisionCellSize);
  const float z = std::clamp(at.z, cell.z, cell.z + assets::CollisionCellSize);
  return std::hypot(at.x - x, at.z - z);
}

float contactReach(const game::field::FieldRules& rules) {
  const float radius = rules.player.radius;
  const float step =
      rules.player.runSpeed * game::field::SprintSpeedFactor * rules.transition.frameSeconds;
  return std::hypot(radius, radius / 2.0F) + step;
}

} // namespace dwe::app
