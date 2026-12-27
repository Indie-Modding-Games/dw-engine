#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapInsects.hpp>

#include <map/MapLayeredPush.hpp>
#include <map/MapLayeredQuads.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace dwe::render {

// The insects of a map in layers, drawn without a picture (map_layers.slang, LayerInsect) between
// its pieces, far to near.
class MapLayeredInsects {
public:
  void load(std::span<const assets::MapInsects> insects, const MapCamera& camera);
  void release() { swarms_.clear(); }
  void update(double seconds) { seconds_ += seconds; }
  // Starts a frame, with what lights them; they are not there where nothing is `living`.
  void start(const LayeredPush& push, float shade, bool living);
  // Adds those that are farther than `depth` and were not added in this frame.
  void addBehind(MapLayeredQuads& quads, const MapCamera& camera, float depth);

private:
  struct Swarm {
    assets::MapInsects insects;
    float depth = 0.0F;
  };

  void add(MapLayeredQuads& quads, const MapCamera& camera, const Swarm& swarm) const;

  std::vector<Swarm> swarms_;
  std::size_t next_ = 0;
  double seconds_ = 0.0;
  assets::PerHour<float> hours_{};
  // The light of the hours that have a whole picture, and the shade.
  glm::vec3 light_{1.0F};
};

} // namespace dwe::render
