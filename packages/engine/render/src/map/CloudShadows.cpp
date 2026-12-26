#include <MapWaterShore.hpp>

#include <map/CloudShadows.hpp>
#include <map/WaterNoise.hpp>

#include <algorithm>

namespace dwe::render {

namespace {

// How dark the middle of a shadow is, and how fast they go, in background pixels a second.
constexpr float Darkness = 0.2F;
constexpr double Speed = 9.0;
constexpr glm::dvec2 UsualWay{0.97, 0.24};
// Texels of the noise a background pixel: a shadow is some 200 pixels wide, and flat on the ground.
constexpr glm::dvec2 Texels{0.3, 0.5};

} // namespace

void CloudShadows::load(const assets::MapLayerImages& images, const MapLayeredTextures& textures) {
  const assets::MapLayers& layers = images.layers;
  mapSize_ = images.mapSize;
  pictures_ = {textures.find(MapWaterShore::Noise).id.index, textures.ground(layers).x, 0,
               std::uint32_t{LayerCloud}};
  const auto sky = std::ranges::find_if(layers.far, [](const assets::MapPlane& plane) {
    return plane.repeat && plane.drift != glm::vec2{0.0F};
  });
  drift_ = Speed * (sky == layers.far.end() ? UsualWay : glm::normalize(glm::dvec2{sky->drift}));
}

void CloudShadows::add(MapLayeredQuads& quads, const LayeredRegion& region, double seconds,
                       float strength) const {
  const glm::dvec2 gone =
      glm::mod(-drift_ * Texels * seconds, glm::dvec2{2.0 * render::WaterNoiseSize});
  LayeredVertex vertex{
      .pictures = pictures_, .tint = {1.0F, Darkness * strength}, .row = glm::vec2{gone}};
  quads.add(region, [&](glm::vec2 pixel) {
    vertex.uv = pixel * glm::vec2{Texels};
    vertex.place = pixel / mapSize_;
    return vertex;
  });
}

} // namespace dwe::render
