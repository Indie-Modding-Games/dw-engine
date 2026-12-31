#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayerImages.hpp>
#include <MapLayeredTextures.hpp>

#include <map/MapLayeredPush.hpp>
#include <map/MapLayeredQuads.hpp>

#include <cstdint>
#include <optional>
#include <span>

namespace dwe::render {

// Whether the near planes of a map are already a mist that goes by.
[[nodiscard]] bool bringsMist(std::span<const assets::MapPlane> front);

// The haze of one frame, for the ground and for what stands on it.
struct HazeShown {
  // Its colour in the light of the hour, and how much there is.
  glm::vec4 colour{0.0F};
  // How far its banks have gone.
  glm::vec2 gone{0.0F};
  // The background pixels it is over, from its top to where it ends.
  float top = 0.0F;
  float end = 0.0F;

  // Where the banks of both sizes are in the noise for a background pixel.
  [[nodiscard]] glm::vec4 banks(glm::vec2 pixel) const;
  // How far the ground is there: 1 at the top of the window, 0 or less where there is no haze.
  [[nodiscard]] float far(float y) const { return (end - y) / (end - top); }
};

// The haze over the far ground of a map in layers, made from the noise of its water. Who stands on
// the ground stays clear.
class MapHaze {
public:
  void load(const assets::MapLayerImages& images, const MapLayeredTextures& textures);
  // Names its pictures.
  void name(LayeredPush& push) const;
  // The haze in the window, `strength` of it, 0 to 1, in the light of `hours`, after the map has
  // moved for `seconds`; nothing where none is seen.
  [[nodiscard]] std::optional<HazeShown> shown(const MapCamera& camera, const LayeredPush& hours,
                                               double seconds, float strength) const;
  // Adds it over the ground.
  void add(MapLayeredQuads& quads, const MapCamera& camera, const HazeShown& haze) const;

private:
  std::uint32_t noise_ = 0;
  std::uint32_t ground_ = 0;
  // Its colour at each hour.
  assets::PerHour<glm::vec3> colours_{};
  glm::vec2 mapSize_{1.0F};
  bool wanted_ = false;
};

} // namespace dwe::render
