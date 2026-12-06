#include <CoreLog.hpp>

#include <map/MapHdUpscale.hpp>

namespace dwe::render {

bool MapHdUpscale::setQuality(MapHdScenery::Quality quality) {
  if (quality == quality_) {
    return false;
  }
  quality_ = quality;
  return true;
}

void MapHdUpscale::load(const std::optional<assets::MapBackgroundReplacement>& replacement) {
  if (replacement) {
    replacement_ = sceneryFromReplacement(*replacement);
  }
}

void MapHdUpscale::start(const MapContent& content, const MapColors& colors, bool enabled) {
  upscaler_.cancel();
  if (content.loaded() && replacement_) {
    core::logInfo("map: drawing the player's background, {}x{} in {} variants", replacement_->width,
                  replacement_->height, replacement_->variants.size());
    textures_.upload(*replacement_);
    return;
  }
  if (!content.loaded() || !enabled || quality_ != MapHdScenery::Quality::Upscaled ||
      colors.variants().empty() || content.background().indices.empty()) {
    return;
  }
  upscaler_.start(content.background(), colors.variants(), cache_);
}

void MapHdUpscale::restart(const MapContent& content, const MapColors& colors, bool enabled) {
  textures_.release();
  start(content, colors, enabled);
}

void MapHdUpscale::stop() {
  upscaler_.cancel();
  textures_.release();
}

void MapHdUpscale::release() {
  stop();
  replacement_.reset();
}

void MapHdUpscale::poll() {
  if (auto scenery = upscaler_.poll()) {
    textures_.upload(*scenery);
  }
  textures_.poll();
}

} // namespace dwe::render
