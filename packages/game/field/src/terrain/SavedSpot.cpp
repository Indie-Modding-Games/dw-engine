#include <FieldGrid.hpp>
#include <SavedSpot.hpp>

#include <cmath>
#include <limits>

namespace dwe::game::field {

glm::vec3 savedPlayerSpot(const assets::MapCollision& collision, glm::vec3 at, float radius) {
  if (!collision.isBlocked(assets::collisionCellAt(at))) {
    return at;
  }
  glm::vec3 nearest = at;
  float distance = std::numeric_limits<float>::max();
  for (const assets::CollisionCell cell : assets::MapCollision::cells()) {
    glm::vec3 centre = assets::collisionCellCenter(cell);
    centre.y = at.y;
    const float away = std::hypot(centre.x - at.x, centre.z - at.z);
    if (away < distance && !collision.trigger(cell) && fitsOnGrid(collision, centre, radius)) {
      nearest = centre;
      distance = away;
    }
  }
  return nearest;
}

} // namespace dwe::game::field
