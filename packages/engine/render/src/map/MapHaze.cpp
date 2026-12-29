#include <MapWaterShore.hpp>

#include <map/MapHaze.hpp>
#include <map/MapQuads.hpp>
#include <map/WaterNoise.hpp>

#include <algorithm>

namespace dwe::render {

namespace {

// Birds and gusts go by faster than a mist does, in background pixels a second.
constexpr float FastestMist = 20.0F;
constexpr glm::dvec2 HazeDrift{6.0, 1.0};
// HazeTexels of the noise a background pixel: its banks are wide, and flat on the ground.
constexpr glm::dvec2 HazeTexels{0.35, 0.8};
// How far down the window it reaches.
constexpr float HazeReach = 0.45F;

} // namespace

bool bringsMist(std::span<const assets::MapPlane> front) {
  return std::ranges::any_of(front, [](const assets::MapPlane& plane) {
    return plane.repeat && glm::length(plane.drift) < FastestMist;
  });
}

void MapHaze::load(const assets::MapLayerImages& images, const MapLayeredTextures& textures) {
  mapSize_ = images.mapSize;
  wanted_ = !bringsMist(images.layers.front);
  pictures_ = {textures.find(MapWaterShore::Noise).id.index, textures.ground(images.layers).x, 0,
               std::uint32_t{LayerHaze}};
}

void MapHaze::add(MapLayeredQuads& quads, const MapCamera& camera, double seconds,
                  float strength) const {
  const glm::vec2 seen = camera.scroll();
  const glm::vec2 first = glm::max(seen, glm::vec2{0.0F});
  const glm::vec2 last =
      glm::min(seen + (camera.visibleSize() * glm::vec2{1.0F, HazeReach}), mapSize_);
  if (!wanted_ || strength <= 0.0F || glm::any(glm::greaterThanEqual(first, last))) {
    return;
  }
  const glm::dvec2 gone =
      glm::mod(-HazeDrift * HazeTexels * seconds, glm::dvec2{2.0 * render::WaterNoiseSize});
  const auto corners = backgroundCorners(camera, first, last, MapFarClip);
  const auto vertex = [&](std::size_t corner, glm::vec2 pixel) {
    const float away = 1.0F - ((pixel.y - seen.y) / (camera.visibleSize().y * HazeReach));
    return LayeredVertex{.position = corners[corner],
                         .uv = pixel * glm::vec2{HazeTexels},
                         .place = pixel / mapSize_,
                         .pictures = pictures_,
                         .tint = {away, strength},
                         .row = glm::vec2{gone}};
  };
  quads.add({vertex(0, first), vertex(1, {last.x, first.y}), vertex(2, {first.x, last.y}),
             vertex(3, last)});
}

} // namespace dwe::render
