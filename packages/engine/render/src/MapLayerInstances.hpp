#pragma once

#include <CoreMath.hpp>
#include <MapDocument.hpp>
#include <MapLayerPart.hpp>
#include <MapSwitches.hpp>
#include <MapTie.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::render {

// One sprite instance of a map's depth layers: its animation, its place and its ordering-table
// entry.
struct MapLayerInstance {
  std::vector<assets::MapSpriteFrame> frames;
  glm::vec2 position{0.0F};
  // Where the map places it.
  glm::vec2 rest{0.0F};
  glm::vec2 offset{0.0F};
  std::int32_t orderValue = 0;
  bool hidden = false;
  bool stoodIn = false;
  bool screenSpace = false;
  std::size_t frame = 0;
  std::int32_t timer = 0;
  // What the story broke it into; none while it is whole.
  std::vector<MapLayerPart> parts{};
  bool lying = false;
};

// The sprite instances of a map's depth layers, by index in assets::MapObjects::instances: where
// each one is and whether it is drawn. Indices past the last are ignored.
class MapLayerInstances {
public:
  [[nodiscard]] std::size_t instanceCount() const { return instances_.size(); }

  // Hides or shows instances, as scripts and the day/night objects do
  // (MapObjectInstance::HiddenFlag).
  void setHidden(std::size_t instance, bool hidden);
  // Whether an instance is hidden; true past the last.
  [[nodiscard]] bool hidden(std::size_t instance) const;
  // Whether its animation shows a picture now and it is not hidden.
  [[nodiscard]] bool shown(std::size_t instance) const;
  // Whether what is tied to sprites shows.
  [[nodiscard]] bool shown(const assets::MapTie& tie, const MapSwitches& switches) const;
  // Leaves an instance out of the drawing while something else is drawn in its place (a sprite
  // character drawn as its model), keeping the hidden flag the scripts set.
  void setStoodIn(std::size_t instance, bool stoodIn);

  // An instance's place in background pixels, nothing past the last; and moving it, as scripts do
  // (overworld.c: tickMoveObjectTo).
  [[nodiscard]] std::optional<glm::vec2> position(std::size_t instance) const;
  void setPosition(std::size_t instance, glm::vec2 position);
  // Moves an instance away from where the map places it, in background pixels, as the training
  // courses move the gym's weights (overworld.c: moveMapObjectsWithLimit); a zero offset puts it
  // back (loadMapObjectPosition).
  void setOffset(std::size_t instance, glm::vec2 offset);
  [[nodiscard]] glm::vec2 offset(std::size_t instance) const;
  // How far from where the map places it an instance is drawn.
  [[nodiscard]] glm::vec2 moved(std::size_t instance) const;

  // Breaks an instance up: from now on its first picture is drawn, only these parts of it, each
  // where it has gone. No parts mends it.
  void breakUp(std::size_t instance, std::vector<MapLayerPart> parts);
  // Where a part has gone: background pixels, and radians clockwise about its middle.
  void movePart(std::size_t instance, std::int32_t number, glm::vec2 offset, float turn);
  // A part of a broken instance, by its number from 1; nothing past the last.
  [[nodiscard]] const MapLayerPart* part(std::size_t instance, std::int32_t number) const;
  // Makes an instance as deep, pixel by pixel, as the floor it is a picture of: it covers who has
  // fallen under that floor and nobody who stands on it.
  void setLying(std::size_t instance, bool lying);
  [[nodiscard]] bool lying(std::size_t instance) const;

protected:
  [[nodiscard]] std::vector<MapLayerInstance>& instances() { return instances_; }
  [[nodiscard]] const std::vector<MapLayerInstance>& instances() const { return instances_; }

private:
  std::vector<MapLayerInstance> instances_;
};

} // namespace dwe::render
