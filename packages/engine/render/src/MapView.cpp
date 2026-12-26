#include <MapView.hpp>

namespace dwe::render {

void MapView::prepare(glm::vec2 viewport) {
  camera_.setViewport(viewport, whole_);
  if (focusPixel_) {
    camera_.followBackgroundPixel(*focusPixel_);
  } else {
    camera_.follow(focus_);
  }
  if (stageCamera_) {
    stageCamera_->setViewport(viewport);
    stageCamera_->followBackgroundPixel(stageCamera_->desc().backgroundSize * 0.5F);
  }
}

void MapView::setStageCamera(const std::optional<MapCameraDesc>& desc) {
  if (!desc) {
    stageCamera_.reset();
    return;
  }
  const glm::vec2 viewport = (stageCamera_ ? *stageCamera_ : camera_).viewportSize();
  stageCamera_.emplace(*desc);
  stageCamera_->setViewport(viewport);
  stageCamera_->followBackgroundPixel(desc->backgroundSize * 0.5F);
}

} // namespace dwe::render
