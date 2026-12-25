#include <CoreLog.hpp>
#include <RenderHdSceneryWrap.hpp>

#include <map/MapHdTarget.hpp>

#include <utility>

namespace dwe::render {

void MapHdTarget::keep(rhi::Extent extent) {
  if (texture_.valid() && extent_ == extent) {
    return;
  }
  // A frame that names the old target skips its pass and filters on the fly.
  release();
  auto target = renderer_->sceneTextures().create(extent);
  if (!target) {
    core::logWarning("map: cannot make the HD scenery's {}x{} target ({}); filtering on the fly",
                     extent.width, extent.height, target.error().message);
    return;
  }
  texture_ = *target;
  extent_ = extent;
}

void MapHdTarget::release() {
  if (texture_.valid()) {
    renderer_->destroyTexture(std::exchange(texture_, TextureId{}));
  }
  extent_ = {};
  filled_ = false;
}

void MapHdTarget::look(glm::ivec2 shift, float scale) {
  shift_ = shift;
  if (scale != scale_) {
    scale_ = scale;
    invalidate();
  }
}

std::vector<glm::ivec4> MapHdTarget::takeRegions(bool colorsPending) {
  const glm::ivec2 size{static_cast<int>(extent_.width), static_cast<int>(extent_.height)};
  std::vector<glm::ivec4> regions = hdUncoveredRegions(size, shift_ - filledShift_, filled_);
  filled_ = !colorsPending;
  filledShift_ = shift_;
  return regions;
}

glm::uvec2 MapHdTarget::screenShift() const {
  const glm::ivec2 size{static_cast<int>(extent_.width), static_cast<int>(extent_.height)};
  if (size.x <= 0 || size.y <= 0) {
    return glm::uvec2{0};
  }
  return glm::uvec2{((shift_ % size) + size) % size};
}

} // namespace dwe::render
