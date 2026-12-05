#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <IndexedImage.hpp>
#include <MapPaletteFade.hpp>
#include <RenderMapLayers.hpp>
#include <Renderer.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace dwe::render {

// A colour grade of the scenery (the background, the depth layers and the billboards; never the
// models or the bars): greens turned toward another hue, then the saturation, a gain per channel
// and a lift. An engine improvement (the seasons, game::weather); the neutral grade draws the
// colours exactly as they are.
struct MapGrade {
  // Hue in degrees the greens turn toward, and how far, 0 to 1.
  float foliageHue = 0.0F;
  float foliage = 0.0F;
  // 1 as it is, 0 grey.
  float saturation = 1.0F;
  glm::vec3 gain{1.0F};
  // Added to every channel.
  float lift = 0.0F;

  [[nodiscard]] bool neutral() const {
    return foliage <= 0.0F && saturation == 1.0F && gain == glm::vec3{1.0F} && lift == 0.0F;
  }
};

// How long the original fades the background palette when the time of day changes: 25 frames of its
// 20 per second (map.c: tickDaytimeTransition).
inline constexpr double TimeOfDayFadeSeconds = 25.0 / MapDepthLayers::FramesPerSecond;

// The colours of a field map's scenery: its background palettes (a texture with a row of 256
// colours per variant and the snapshot row, MapPaletteFade), the fade between them, a shade and a
// grade.
class MapColors {
public:
  explicit MapColors(Renderer& renderer) : renderer_(&renderer) {}

  // Uploads a map's palettes, showing the variant `variant`.
  core::Result<void> load(std::span<const std::vector<assets::PaletteColor>> palettes,
                          std::size_t variant);
  void release();

  // Switches to another palette variant, fading over fadeSeconds (0 switches at once). A switch
  // during a fade continues from the colours shown at that moment.
  void setVariant(std::size_t variant, double fadeSeconds = TimeOfDayFadeSeconds);
  void advance(double fadeSeconds) { fade_.advance(fadeSeconds); }
  // Multiplies the background's and the depth layers' colours, from 1 (as they are) to 0 (black):
  // a scene fading the map's palettes to black.
  void setShade(float shade) { shade_ = shade; }
  [[nodiscard]] float shade() const { return shade_; }
  // Grades the scenery's colours (MapGrade), until changed; neutral by default.
  void setGrade(const MapGrade& grade) { grade_ = grade; }
  [[nodiscard]] const MapGrade& grade() const { return grade_; }

  [[nodiscard]] TextureId texture() const { return texture_; }
  [[nodiscard]] const MapPaletteFade& fade() const { return fade_; }
  // The palette shown now: the two rows mixed by the fade (exact at either end).
  [[nodiscard]] std::vector<assets::PaletteColor> shownPalette() const;
  // The variants' rows, without the snapshot row.
  [[nodiscard]] std::span<const std::vector<assets::PaletteColor>> variants() const;

private:
  bool writeSnapshot();

  Renderer* renderer_;
  TextureId texture_{};
  std::vector<std::vector<assets::PaletteColor>> rows_;
  MapPaletteFade fade_;
  float shade_ = 1.0F;
  MapGrade grade_;
};

} // namespace dwe::render
