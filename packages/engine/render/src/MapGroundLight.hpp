#pragma once

#include <CoreMath.hpp>
#include <MapHours.hpp>
#include <MapLayers.hpp>

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace dwe::assets {
struct Image;
struct MapImages;
struct MapLayerImages;
} // namespace dwe::assets

namespace dwe::render {

struct LayeredPush;

// How lit the ground of a renewed map is from place to place, of how lit it is by day
// (docs/formats/map-layers.md, «The light on the characters»): an improvement, as the original
// lights its models the same wherever they stand. It is read from the pictures of the map, in cells
// wide enough to keep the light and lose the drawing.
class MapGroundLight {
public:
  // None for a map of one light. `layers` are drawn in place of the background where there are.
  static MapGroundLight of(const assets::MapImages& images,
                           const std::optional<assets::MapLayerImages>& layers, glm::vec2 mapSize);

  [[nodiscard]] bool empty() const { return columns_ == 0; }
  // The light at a background pixel as the ground is shown, per channel and linear: 1 by day.
  [[nodiscard]] glm::vec3 at(glm::vec2 pixel, const LayeredPush& shown) const;
  // Which way it grows from there, to the right and up: about 1 long next to a lamp, 0 where the
  // ground is lit the same all round.
  [[nodiscard]] glm::vec2 lampSide(glm::vec2 pixel, const LayeredPush& shown) const;

private:
  // The stored colour of a picture at a place of the map, 0 to 1.
  using Picture = std::function<glm::vec3(glm::vec2)>;
  using Cells = std::vector<glm::vec3>;

  [[nodiscard]] Cells cellsOf(const Picture& picture) const;
  [[nodiscard]] glm::vec3 read(const Cells& cells, glm::vec2 pixel) const;
  void takeHours(const assets::MapLayerImages& layers);
  void takeHours(const assets::MapImages& images);
  void takeLamps(const assets::MapLayerImages& layers);

  // What stands in front of the ground, only while the pictures are read: whoever walks behind it
  // has the light of the ground beside it, not that of what hides them.
  const assets::Image* cover_ = nullptr;
  std::size_t columns_ = 0;
  std::size_t rows_ = 0;
  // How bright most of the ground is by day.
  float dayLevel_ = 0.0F;
  // Linear, but the moments, which are no colours; empty hours show the day.
  assets::PerHour<Cells> hours_;
  std::array<Cells, assets::MaxLampLights> lamps_;
  std::array<Cells, assets::MaxLampLights> moments_;
};

// What a model is multiplied by where the ground has this light: softer than it, never so dark that
// a face is lost, and only by a lamp a little more than by day. `fighting`, 0 to 1, keeps it
// brighter in the dark.
[[nodiscard]] glm::vec3 modelLight(glm::vec3 ground, float fighting = 0.0F);

// How much of its hue a model loses in that light, 0 by day (ModelInstance::pale): a pure yellow
// has no blue to give back, and would stay as bright and warm at night as by day.
[[nodiscard]] float modelPaleness(glm::vec3 modelLight);

// That light on a character, `night` 0 to 1: darker and of the blue of the night, the less the
// nearer a lamp is. `fighting`, 0 to 1, leaves only the blue.
[[nodiscard]] glm::vec3 nightLight(glm::vec3 modelLight, float night, float fighting = 0.0F);

// The side of the window, to the right and up, whose edges the moon lights: its own, or that of the
// lamp near by (MapGroundLight::lampSide).
[[nodiscard]] glm::vec2 rimSide(glm::vec2 lampSide);

} // namespace dwe::render
