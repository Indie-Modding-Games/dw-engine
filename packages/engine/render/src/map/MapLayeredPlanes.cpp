#include <map/MapLayeredMotion.hpp>
#include <map/MapLayeredPlanes.hpp>

#include <algorithm>
#include <iterator>

namespace dwe::render {

void MapLayeredPlanes::load(std::span<const assets::MapPlane> planes,
                            const MapLayeredTextures& textures,
                            const assets::MapLayerImages& images) {
  mapSize_ = images.mapSize;
  std::ranges::transform(planes, std::back_inserter(planes_), [&](const assets::MapPlane& plane) {
    return Plane{
        .plane = plane,
        .pictures = {textures.find(plane.picture), plane.repeat ? std::uint32_t{LayerRepeats} : 0U},
        .size = images.sizeOf(plane)};
  });
}

bool MapLayeredPlanes::moving() const {
  return std::ranges::any_of(planes_, [](const Plane& plane) {
    return plane.plane.drift != glm::vec2{0.0F} || plane.plane.breathe > 0.0F;
  });
}

void MapLayeredPlanes::add(MapLayeredQuads& quads, std::size_t index, const LayeredRegion& region,
                           const PlaneView& view, glm::vec2 tint, std::uint32_t flags) const {
  const auto& [plane, pictures, size] = planes_[index];
  const glm::vec2 middle = mapSize_ * 0.5F;
  const glm::vec2 slide = (plane.factor - 1.0F) * (view.centre - middle);
  const glm::vec2 drift = driftOf(plane, size, mapSize_, view.seconds);
  const glm::vec2 from = middle + plane.offset + drift - (size * 0.5F);
  const float opacity = mixed(plane.opacity, view.hours) * breathOf(plane, view.seconds);
  LayeredVertex vertex{.pictures = {glm::uvec3{pictures}, pictures.w | flags},
                       .part = readPart(plane),
                       .tint = {tint.x, tint.y * opacity}};
  quads.add(region.clipMin, region.clipMax, [&](glm::vec2 corner) {
    const glm::vec2 pixel = glm::mix(region.pixelMin, region.pixelMax, corner);
    vertex.uv = (pixel + slide - from) / size;
    if (plane.horizon) {
      // The rows narrow towards the middle of the picture, and each goes its share of the way.
      vertex.uv.x += (drift.x / size.x) - 0.5F;
      vertex.row = {rowWidth(plane, from.y, size.y, pixel.y + slide.y), 0.5F - (drift.x / size.x)};
    }
    // What opens round the player does so where it is seen; the rest has the light it was drawn in.
    vertex.place = ((flags & LayerClears) != 0 ? pixel : pixel + slide) / mapSize_;
    return vertex;
  });
}

} // namespace dwe::render
