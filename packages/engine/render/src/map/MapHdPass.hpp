#pragma once

#include <MapCamera.hpp>
#include <MapColors.hpp>
#include <MapHdScenery.hpp>

#include <map/MapContent.hpp>
#include <map/MapHdSampling.hpp>
#include <map/MapHdTarget.hpp>
#include <map/MapHdUpscale.hpp>
#include <map/MapLayeredPicture.hpp>
#include <map/MapResolvedColors.hpp>

namespace dwe::render {

// HD scenery's state for the map shown: whether it draws, the background's colours it reads, the
// target its background pass fills and the upscaled background.
class MapHdPass {
public:
  MapHdPass(const MapContent& content, const MapColors& colors, MapHdTarget& target,
            MapResolvedColors& resolved, MapHdUpscale& upscale, MapLayeredPicture& layered)
      : content_(&content), colors_(&colors), target_(&target), resolved_(&resolved),
        upscale_(&upscale), layered_(&layered) {}

  void setEnabled(bool on);
  [[nodiscard]] bool enabled() const { return enabled_; }
  // HD scenery draws the map: the option is on, or the map has a picture of its own.
  [[nodiscard]] bool active() const { return enabled_ || ownPicture(); }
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
  // The map is drawn from the player's images or from its layers, whatever the options say.
  [[nodiscard]] bool ownPicture() const { return upscale_->hasReplacement() || layered_->loaded(); }
  void resolve(bool atLoad);

  const MapContent* content_;
  const MapColors* colors_;
  MapHdTarget* target_;
  MapResolvedColors* resolved_;
  MapHdUpscale* upscale_;
  MapLayeredPicture* layered_;
  bool enabled_ = true;
};

} // namespace dwe::render
