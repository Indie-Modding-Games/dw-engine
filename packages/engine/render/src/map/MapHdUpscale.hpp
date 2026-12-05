#pragma once

#include <MapColors.hpp>
#include <MapHdScenery.hpp>
#include <RenderSceneryUpscale.hpp>
#include <UpscaleCache.hpp>

#include <map/MapContent.hpp>
#include <map/MapUpscaledTextures.hpp>
#include <map/MapUpscaler.hpp>

#include <chrono>
#include <memory>
#include <optional>

namespace dwe::render {

// HD scenery's upscaled background (MapHdScenery::Quality::Upscaled): the background doubled
// once per map, or the player's images of it (assets::MapBackgroundReplacement), drawn as the
// upscaled background whatever the HD scenery options: they are the player's choice.
class MapHdUpscale {
public:
  MapHdUpscale(Renderer& renderer, MapHdTarget& target) : textures_(renderer, target) {}

  [[nodiscard]] MapHdScenery::Quality quality() const { return quality_; }
  // Whether the quality changed.
  bool setQuality(MapHdScenery::Quality quality);
  void setCache(std::shared_ptr<const UpscaleCache> cache) { cache_ = std::move(cache); }

  // Keeps the player's images of the map's background, when it has them.
  void load(const std::optional<assets::MapBackgroundReplacement>& replacement);
  [[nodiscard]] bool hasReplacement() const { return replacement_.has_value(); }
  // Starts making the upscaled background for the map shown (cancelling one under way), or
  // uploads the player's images.
  void start(const MapContent& content, const MapColors& colors, bool enabled);
  // Drops the upscaled background and starts again, as start().
  void restart(const MapContent& content, const MapColors& colors, bool enabled);
  // Cancels the upscale under way and drops the upscaled background.
  void stop();
  // stop(), and forgets the player's images.
  void release();
  // Takes a finished upscale in and uploads it.
  void poll();

  [[nodiscard]] bool ready() const { return textures_.ready(); }
  [[nodiscard]] const MapUpscaledTextures& textures() const { return textures_; }
  bool wait(std::chrono::milliseconds timeout) const { return upscaler_.wait(timeout); }

private:
  MapHdScenery::Quality quality_ = MapHdScenery::Quality::Upscaled;
  std::shared_ptr<const UpscaleCache> cache_;
  std::optional<UpscaledScenery> replacement_;
  MapUpscaler upscaler_;
  MapUpscaledTextures textures_;
};

} // namespace dwe::render
