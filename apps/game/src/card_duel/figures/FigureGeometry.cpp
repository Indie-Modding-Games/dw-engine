#include "card_duel/figures/FigureGeometry.hpp"

#include <RenderCamera.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace dwe::app {

namespace {

constexpr glm::vec2 RegionSize{480.0F, 640.0F};
constexpr float RoomBelow = 80.0F;
constexpr float EdgeRoom = 6.0F;
// A light lower than this would throw a shadow across the whole table.
constexpr float LowestLight = 0.8F;

glm::mat4 tableProjection(float fieldOfViewDegrees) {
  return render::perspective(glm::radians(fieldOfViewDegrees), TablePicture.x / TablePicture.y,
                             10.0F, 200.0F);
}

} // namespace

glm::vec4 figureRegion(const glm::vec4& box) {
  const glm::vec2 most = TablePicture - RegionSize;
  const float left = std::clamp(((box.x + box.z) - RegionSize.x) / 2.0F, 0.0F, most.x);
  const float top = std::clamp(box.w + RoomBelow - RegionSize.y, 0.0F, most.y);
  return {left, top, left + RegionSize.x, top + RegionSize.y};
}

glm::mat4 regionProjection(float fieldOfViewDegrees, const glm::vec4& region) {
  const glm::vec2 size{region.z - region.x, region.w - region.y};
  const glm::vec2 middle{(region.x + region.z) / 2.0F, (region.y + region.w) / 2.0F};
  const glm::vec2 scale = TablePicture / size;
  glm::mat4 crop{1.0F};
  crop[0][0] = scale.x;
  crop[1][1] = scale.y;
  crop[3][0] = (1.0F - (2.0F * middle.x / TablePicture.x)) * scale.x;
  crop[3][1] = (1.0F - (2.0F * middle.y / TablePicture.y)) * scale.y;
  return crop * tableProjection(fieldOfViewDegrees);
}

glm::mat4 shadowOnGround(const glm::vec3& light, float ground) {
  const float down = std::min(light.y, -LowestLight);
  const glm::vec2 slant{light.x / down, light.z / down};
  glm::mat4 flat{1.0F};
  flat[1] = {-slant.x, 0.0F, -slant.y, 0.0F};
  flat[3] = {slant.x * ground, ground, slant.y * ground, 1.0F};
  return flat;
}

FigureReach reachOf(std::span<const glm::vec3> points, const glm::mat4& world,
                    const game::card_duel::FigureTable& table) {
  const glm::mat4 toClip = tableProjection(table.fieldOfViewDegrees) * table.view;
  FigureReach reach{.left = std::numeric_limits<float>::max(),
                    .right = std::numeric_limits<float>::lowest(),
                    .low = std::numeric_limits<float>::max()};
  for (const glm::vec3 point : points) {
    const glm::vec4 at = world * glm::vec4{point, 1.0F};
    const glm::vec4 clip = toClip * at;
    const float x = ((clip.x / clip.w) + 1.0F) * TablePicture.x / 2.0F;
    reach.left = std::min(reach.left, x);
    reach.right = std::max(reach.right, x);
    reach.low = std::min(reach.low, at.y);
  }
  return reach;
}

glm::vec3 pushInside(const FigureReach& now, const FigureReach& rest, const glm::vec4& region,
                     const game::card_duel::FigureTable& table, float depth) {
  const float least = std::min(region.x + EdgeRoom, rest.left);
  const float most = std::max(region.z - EdgeRoom, rest.right);
  const float over = std::max(least - now.left, 0.0F) - std::max(now.right - most, 0.0F);
  const float pixel =
      2.0F * depth * std::tan(glm::radians(table.fieldOfViewDegrees) / 2.0F) / TablePicture.y;
  return {over * pixel, std::max(rest.low - now.low, 0.0F), 0.0F};
}

} // namespace dwe::app
