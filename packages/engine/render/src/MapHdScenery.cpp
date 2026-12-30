#include <MapHdScenery.hpp>

#include <map/MapHdDrawer.hpp>
#include <map/MapHdPass.hpp>
#include <map/MapHdUpscale.hpp>

namespace dwe::render {

void MapHdScenery::setEnabled(bool on) {
  pass_->setEnabled(on);
}

bool MapHdScenery::enabled() const {
  return pass_->enabled();
}

bool MapHdScenery::hasReplacement() const {
  return upscale_->hasReplacement();
}

void MapHdScenery::setQuality(Quality quality) {
  pass_->setQuality(quality);
}

MapHdScenery::Quality MapHdScenery::quality() const {
  return upscale_->quality();
}

void MapHdScenery::setUpscaleCache(std::shared_ptr<const UpscaleCache> cache) {
  upscale_->setCache(std::move(cache));
}

bool MapHdScenery::upscaled() const {
  return upscale_->ready();
}

bool MapHdScenery::waitForUpscale(std::chrono::milliseconds timeout) const {
  return upscale_->wait(timeout);
}

std::optional<TextureScene> MapHdScenery::scene() const {
  return drawer_->scene();
}

std::optional<glm::vec3> MapHdScenery::groundLight(glm::vec3 feet) const {
  return drawer_->groundLight(feet);
}

glm::vec2 MapHdScenery::lampSide(glm::vec3 feet) const {
  return drawer_->lampSide(feet);
}

} // namespace dwe::render
