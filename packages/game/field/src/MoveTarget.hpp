#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

class Field;

// A click-to-move target and the path the player walks toward it (searched around the clicked cell
// when the cell itself is taken).
class MoveTarget {
public:
  // A new path from the position toward the target; the target's own warp cell counts as free only
  // with allowTargetWarp.
  void plan(const Field& field, glm::vec3 position, glm::vec3 target,
            bool allowTargetWarp = false);
  void clear();
  [[nodiscard]] bool active() const { return target_.has_value(); }
  [[nodiscard]] bool empty() const { return !target_ && path_.empty(); }
  [[nodiscard]] std::span<const glm::vec3> path() const { return path_; }
  // Walks the distance along the path and returns the heading of the last stretch.
  glm::vec2 follow(const Field& field, glm::vec3& position, float distance);
  // A step that moved under the stuck fraction for too long skips the waypoint it walks toward.
  void noteProgress(float moved, float distance, float frame);

private:
  std::optional<glm::vec3> target_;
  std::vector<glm::vec3> path_;
  float stallSeconds_ = 0.0F;
};

} // namespace dwe::game::field
