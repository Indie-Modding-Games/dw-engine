#include <map/MapHdPass.hpp>

namespace dwe::render {

void MapHdPass::setEnabled(bool on) {
  const bool was = enabled_;
  enabled_ = on;
  if (ownPicture()) {
    return;
  }
  if (!on) {
    target_->release();
    upscale_->stop();
  } else if (!was) {
    upscale_->start(*content_, *colors_, enabled_);
  }
}

void MapHdPass::setQuality(MapHdScenery::Quality quality) {
  if (!upscale_->setQuality(quality) || ownPicture()) {
    return;
  }
  upscale_->restart(*content_, *colors_, enabled_);
}

void MapHdPass::load(const assets::MapImages& images) {
  upscale_->load(images.replacement);
  if (active()) {
    resolve(true);
    upscale_->start(*content_, *colors_, enabled_ && !layered_->loaded());
  }
}

void MapHdPass::imagesChanged() {
  resolved_->forget();
  // Smooth draws until the new pixels are upscaled (from the cache, when they were before). The
  // player's images stay: they were drawn with whatever signs the player chose.
  if (upscale_->hasReplacement()) {
    return;
  }
  if (enabled_) {
    upscale_->restart(*content_, *colors_, enabled_);
  } else {
    upscale_->stop();
  }
}

void MapHdPass::release() {
  upscale_->release();
  resolved_->release();
  target_->invalidate();
}

void MapHdPass::prepare(rhi::Extent extent, const MapCamera& camera) {
  resolve(false);
  upscale_->poll();
  target_->keep(extent);
  target_->look(glm::ivec2{glm::round(camera.scroll() * camera.scale())}, camera.scale());
  if (layered_->loaded() && layered_->look(colors_->fade().shownWeights(), camera)) {
    target_->invalidate();
  }
}

MapHdSampling MapHdPass::sampling(rhi::Extent extent) const {
  const TextureId colors = resolved_->background();
  const bool smooth = active() && colors.valid();
  const bool screen = smooth && target_->ready(extent);
  return {.smooth = smooth,
          .screen = screen,
          .colors = colors,
          .screenTexture = screen ? target_->texture().index : rhi::TextureId::InvalidIndex,
          .screenShift = target_->screenShift()};
}

void MapHdPass::resolve(bool atLoad) {
  switch (resolved_->resolve(*content_, colors_->shownPalette(), atLoad)) {
  case MapResolvedColors::Outcome::Changed:
    target_->invalidate();
    break;
  case MapResolvedColors::Outcome::Failed:
    if (!resolved_->background().valid()) {
      enabled_ = false;
    }
    break;
  case MapResolvedColors::Outcome::Kept:
    break;
  }
}

} // namespace dwe::render
