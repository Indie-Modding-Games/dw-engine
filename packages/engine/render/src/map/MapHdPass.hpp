#pragma once

#include <MapCamera.hpp>
#include <MapColors.hpp>
#include <MapHdScenery.hpp>

#include <map/MapContent.hpp>
#include <map/MapHdTarget.hpp>
#include <map/MapHdUpscale.hpp>
#include <map/MapResolvedColors.hpp>

namespace dwe::render {

// How the background and the depth layers read HD scenery this frame: smooth when the
// background's colours are resolved, from the HD target when its pass filled it for this frame.
struct MapHdSampling {
  bool smooth = false;
  bool screen = false;
  // The background's resolved colours.
  TextureId colors{};
  // The HD target when screen, else no texture, and where it has the window's top-left pixel.
  std::uint32_t screenTexture = rhi::TextureId::InvalidIndex;
  glm::uvec2 screenShift{0};
};

// HD scenery's state for the map shown: whether it draws, the background's colours it reads, the
// target its background pass fills and the upscaled background.
class MapHdPass {
public:
  MapHdPass(const MapContent& content, const MapColors& colors, MapHdTarget& target,
            MapResolvedColors& resolved, MapHdUpscale& upscale)
      : content_(&content), colors_(&colors), target_(&target), resolved_(&resolved),
        upscale_(&upscale) {}

  void setEnabled(bool on);
  [[nodiscard]] bool enabled() const { return enabled_; }
  // HD scenery draws the map: the option is on, or the background has the player's images.
  [[nodiscard]] bool active() const { return enabled_ || upscale_->hasReplacement(); }
  void setQuality(MapHdScenery::Quality quality);

  // A map was set from `images`, or its images changed; the map is gone.
  void load(const assets::MapImages& images);
  void imagesChanged();
  void release();
  // Before the frame's passes: the colours shown now, a finished upscale and the target for
  // targets of `extent`, scrolled as `camera`.
  void prepare(rhi::Extent extent, const MapCamera& camera);

  [[nodiscard]] MapHdSampling sampling(rhi::Extent extent) const;
  [[nodiscard]] const MapResolvedColors& resolved() const { return *resolved_; }

private:
  void resolve(bool atLoad);

  const MapContent* content_;
  const MapColors* colors_;
  MapHdTarget* target_;
  MapResolvedColors* resolved_;
  MapHdUpscale* upscale_;
  bool enabled_ = true;
};

} // namespace dwe::render
