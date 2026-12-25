#include "figures/FigureCells.hpp"

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

glm::vec3 worldAt(const FigureOnMap& figure, glm::ivec2 point) {
  return worldPointOf({.x = point.x, .z = point.y}, figure.position.y);
}

} // namespace dwe::game::field
