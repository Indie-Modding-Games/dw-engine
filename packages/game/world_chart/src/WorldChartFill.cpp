#include <WorldChartFill.hpp>

#include <algorithm>
#include <array>
#include <cstddef>

namespace dwe::game::world_chart {

namespace {

// Twice the area of a triangle, positive when it turns as the axes do.
float turn(glm::vec2 a, glm::vec2 b, glm::vec2 c) {
  return ((b.x - a.x) * (c.y - a.y)) - ((b.y - a.y) * (c.x - a.x));
}

float turnOf(const Outline& outline) {
  float total = 0.0F;
  for (std::size_t index = 0; index < outline.size(); ++index) {
    const glm::vec2 from = outline[index];
    const glm::vec2 to = outline[(index + 1) % outline.size()];
    total += (from.x * to.y) - (from.y * to.x);
  }
  return total;
}

bool inside(const std::array<glm::vec2, 3>& corner, glm::vec2 point) {
  return turn(corner[0], corner[1], point) >= 0.0F && turn(corner[1], corner[2], point) >= 0.0F &&
         turn(corner[2], corner[0], point) >= 0.0F;
}

// The corner at an index, with the points before and after it.
std::array<glm::vec2, 3> cornerAt(const Outline& left, std::size_t index) {
  const std::size_t count = left.size();
  return {left[(index + count - 1) % count], left[index], left[(index + 1) % count]};
}

// Whether the corner can be cut off: it points outwards and no other point lies in it.
bool isEar(const Outline& left, std::size_t index) {
  const std::array<glm::vec2, 3> corner = cornerAt(left, index);
  if (turn(corner[0], corner[1], corner[2]) <= 0.0F) {
    return false;
  }
  return std::ranges::none_of(left, [&](glm::vec2 point) {
    return std::ranges::find(corner, point) == corner.end() && inside(corner, point);
  });
}

} // namespace

std::vector<glm::vec2> trianglesOf(const Outline& outline) {
  Outline left = outline;
  if (turnOf(left) < 0.0F) {
    std::ranges::reverse(left);
  }
  std::vector<glm::vec2> triangles;
  while (left.size() >= 3) {
    std::size_t ear = 0;
    while (ear < left.size() && !isEar(left, ear)) {
      ++ear;
    }
    if (ear == left.size()) {
      break;
    }
    const std::array<glm::vec2, 3> corner = cornerAt(left, ear);
    triangles.insert(triangles.end(), corner.begin(), corner.end());
    left.erase(left.begin() + static_cast<std::ptrdiff_t>(ear));
  }
  return triangles;
}

} // namespace dwe::game::world_chart
