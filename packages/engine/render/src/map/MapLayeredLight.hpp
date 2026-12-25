#pragma once

#include <CoreMath.hpp>
#include <MapDayLight.hpp>
#include <MapLayeredTextures.hpp>
#include <MapLayers.hpp>
#include <MapSwitches.hpp>

#include <map/MapLayeredPush.hpp>

#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// The light of a map in layers: its ground's picture of each hour, the pictures that relight it,
// and its lamps.
class MapLayeredLight {
public:
  void load(const assets::MapLayers& layers, const MapLayeredTextures& textures);
  void release();
  // Lights its lamps up and puts them out as the story says.
  void update(double seconds, const MapSwitches& switches);

  // The ground's pictures, for LayeredVertex::pictures.
  [[nodiscard]] glm::uvec4 ground() const { return ground_; }
  // What `hours`, how much of each palette is shown, and the lamps after `seconds` say; at rest
  // without them.
  void apply(LayeredPush& push, std::span<const double> hours, std::optional<double> seconds) const;
  // The same at a moment of the day.
  void apply(LayeredPush& push, const MapDayLight& moment, std::optional<double> seconds) const;

private:
  // How lit it is, of its strength.
  [[nodiscard]] float levelOf(std::size_t lamp, std::optional<double> seconds) const;

  glm::uvec4 ground_{0};
  // Only its pictures, and the top of each light.
  LayeredPush pictures_;
  std::vector<assets::MapLampLight> lamps_;
  // How lit each is, 0 to 1; none before the first update.
  std::vector<float> lit_;
};

} // namespace dwe::render
