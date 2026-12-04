#include "FishingCameraView.hpp"

#include <cmath>
#include <cstdint>

namespace dwe::app {

std::optional<glm::vec2> FishingCameraView::toScreen(glm::vec3 world) const {
  const std::optional<render::BackgroundPoint> point = camera_->projectToBackground(world);
  if (!point) {
    return std::nullopt;
  }
  return point->pixel - centre_;
}

std::optional<glm::vec3> FishingCameraView::toGround(glm::vec2 screen) const {
  return camera_->pickGround(camera_->backgroundToWindow(screen + centre_));
}

game::fishing::ViewRange FishingCameraView::viewRange() const {
  const glm::vec2 half = camera_->visibleSize() * 0.5F;
  const glm::vec2 background = camera_->desc().backgroundSize;
  game::fishing::ViewRange range;
  for (int axis = 0; axis < 2; ++axis) {
    if (background[axis] <= 2.0F * half[axis]) {
      continue;
    }
    range.min[axis] = static_cast<std::int32_t>(std::ceil(half[axis] - centre_[axis]));
    range.max[axis] =
        static_cast<std::int32_t>(std::floor(background[axis] - half[axis] - centre_[axis]));
  }
  return range;
}

glm::ivec2 FishingCameraView::viewCentre() const {
  const glm::vec2 centre = camera_->scroll() + (camera_->visibleSize() * 0.5F) - centre_;
  return {static_cast<std::int32_t>(std::lround(centre.x)),
          static_cast<std::int32_t>(std::lround(centre.y))};
}

} // namespace dwe::app
