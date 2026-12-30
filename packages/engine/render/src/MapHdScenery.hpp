#pragma once

#include <CoreMath.hpp>
#include <Renderer.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>

namespace dwe::render {

class MapHdDrawer;
class MapHdPass;
class MapHdUpscale;
class UpscaleCache;

// HD scenery (an engine improvement, on by default): a field map's background and depth layers
// drawn through map.slang's smooth filter at the window's resolution, cut-outs of the background
// (MapCutouts) taking their colours from it. Only the look changes: the camera, every position,
// which pixels are drawn and what covers what stay the original's. Off draws the original's
// pixels, sharp.
class MapHdScenery {
public:
  // How HD scenery draws the background (with the option on). Smooth filters the original's texels
  // at the window's resolution (map.slang's sampleSmooth). Upscaled, the best and the default,
  // doubles the background once per map with the engine's edge-directed upscaler
  // (RenderSceneryUpscale.hpp: dithering melted, a light adaptive sharpen), on a thread of its own
  // and kept in the upscale cache, then resamples that to the window; until it is ready, and when
  // it cannot be made, Smooth draws. The depth layers and the cut-outs read what the background
  // pass drew, so they match it either way.
  enum class Quality : std::uint8_t { Smooth, Upscaled };

  MapHdScenery(MapHdPass& pass, MapHdUpscale& upscale, const MapHdDrawer& drawer)
      : pass_(&pass), upscale_(&upscale), drawer_(&drawer) {}

  void setEnabled(bool on);
  [[nodiscard]] bool enabled() const;
  // Whether the map shown has the player's images of its background (drawn with HD scenery's
  // background pass even with the option off).
  [[nodiscard]] bool hasReplacement() const;

  void setQuality(Quality quality);
  [[nodiscard]] Quality quality() const;
  // Where the upscaled backgrounds are kept between runs; without one each is made again.
  void setUpscaleCache(std::shared_ptr<const UpscaleCache> cache);
  // Whether the background shown is the upscaled one (the upscale is done and uploaded).
  [[nodiscard]] bool upscaled() const;
  // Waits, at most `timeout`, for the background's upscale to finish (tests, autotest captures);
  // the next frame then uploads it. Returns whether it finished.
  bool waitForUpscale(std::chrono::milliseconds timeout) const;

  // HD scenery's background pass for FrameDesc::textureScenes, while the map's background is shown
  // with HD scenery: it keeps the background filtered in a target the window's size, which the
  // background and the cut-outs then read with one load per pixel instead of filtering. The target
  // wraps around as the camera scrolls (a pixel of the background scaled to the window stays at
  // the same place in it), so a frame filters only the strip the scroll uncovered, and all of it
  // when the colours, the window's size or the map change. Without the pass (the first frame, a
  // frame after the window changed size) both filter on the fly, with the same result.
  [[nodiscard]] std::optional<TextureScene> scene() const;

  // How lit the ground is under a point of the world, as it was last shown (MapGroundLight::at);
  // nothing on a map of one light, or behind the camera.
  [[nodiscard]] std::optional<glm::vec3> groundLight(glm::vec3 feet) const;
  // MapGroundLight::lampSide there; none where groundLight() has none.
  [[nodiscard]] glm::vec2 lampSide(glm::vec3 feet) const;

private:
  MapHdPass* pass_;
  MapHdUpscale* upscale_;
  const MapHdDrawer* drawer_;
};

} // namespace dwe::render
