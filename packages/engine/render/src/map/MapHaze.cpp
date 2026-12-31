#include <MapWaterShore.hpp>

#include <map/LightPictures.hpp>
#include <map/MapHaze.hpp>
#include <map/MapQuads.hpp>
#include <map/WaterNoise.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace dwe::render {

namespace {

// Birds and gusts go by faster than a mist does, in background pixels a second.
constexpr float FastestMist = 20.0F;
constexpr glm::dvec2 HazeDrift{6.0, 1.0};
// HazeTexels of the noise a background pixel: its banks are wide, and flat on the ground.
constexpr glm::dvec2 HazeTexels{0.35, 0.8};
// How far down the window it reaches.
constexpr float HazeReach = 0.45F;
constexpr glm::vec3 HazeByDay{0.68F, 0.74F, 0.66F};
constexpr std::size_t HazeReads = 8;

// One colour for the whole map: the light picture has the leaves and the shadows in it, and place
// by place they would show through.
glm::vec3 hazeIn(const assets::MapLayerImages& images, const assets::Image& light, float top) {
  const auto& day = images.layers.hours[assets::DayHour];
  const assets::Image* ground = day ? images.find(day->picture) : nullptr;
  glm::vec4 sum{0.0F};
  for (std::size_t read = 0; read < HazeReads * HazeReads; ++read) {
    const glm::vec2 place =
        (glm::vec2{read % HazeReads, read / HazeReads} + 0.5F) / float{HazeReads};
    const float seen = ground != nullptr ? texel(*ground, place).a + 0.001F : 1.0F;
    sum += seen * glm::vec4{relit(HazeByDay, light, top, place), 1.0F};
  }
  return glm::vec3{sum} / sum.w;
}

} // namespace

bool bringsMist(std::span<const assets::MapPlane> front) {
  return std::ranges::any_of(front, [](const assets::MapPlane& plane) {
    return plane.repeat && glm::length(plane.drift) < FastestMist;
  });
}

void MapHaze::load(const assets::MapLayerImages& images, const MapLayeredTextures& textures) {
  mapSize_ = images.mapSize;
  wanted_ = !bringsMist(images.layers.front);
  noise_ = textures.find(MapWaterShore::Noise).id.index;
  ground_ = textures.ground(images.layers).x;
  colours_.fill(HazeByDay);
  for (std::size_t hour = 0; hour < colours_.size(); ++hour) {
    const auto& own = images.layers.hours[hour];
    if (const assets::Image* light = own ? images.find(own->relight) : nullptr) {
      colours_[hour] = hazeIn(images, *light, own->top);
    }
  }
}

void MapHaze::name(LayeredPush& push) const {
  push.hazeNoise = noise_;
  push.hazeGround = ground_;
}

glm::vec4 HazeShown::banks(glm::vec2 pixel) const {
  const glm::vec2 at = pixel * glm::vec2{HazeTexels};
  return {at + gone, (at * 2.1F) + (gone * 1.6F) + 70.0F};
}

std::optional<HazeShown> MapHaze::shown(const MapCamera& camera, const LayeredPush& hours,
                                        double seconds, float strength) const {
  if (!wanted_ || strength <= 0.0F) {
    return std::nullopt;
  }
  const float top = camera.scroll().y;
  glm::vec3 colour{0.0F};
  for (std::size_t hour = 0; hour < colours_.size(); ++hour) {
    colour += hours.weight[hour] * colours_[hour];
  }
  colour *= glm::vec3{hours.tint[0], hours.tint[1], hours.tint[2]};
  return HazeShown{.colour = {colour, strength},
                   .gone = glm::vec2{glm::mod(-HazeDrift * HazeTexels * seconds,
                                              glm::dvec2{10.0 * render::WaterNoiseSize})},
                   .top = top,
                   .end = top + (camera.visibleSize().y * HazeReach)};
}

void MapHaze::add(MapLayeredQuads& quads, const MapCamera& camera, const HazeShown& haze) const {
  const glm::vec2 seen = camera.scroll();
  const glm::vec2 first = glm::max(seen, glm::vec2{0.0F});
  const glm::vec2 last = glm::min(glm::vec2{seen.x + camera.visibleSize().x, haze.end}, mapSize_);
  if (glm::any(glm::greaterThanEqual(first, last))) {
    return;
  }
  const auto corners = backgroundCorners(camera, first, last, MapFarClip);
  const auto vertex = [&](std::size_t corner, glm::vec2 pixel) {
    return LayeredVertex{.position = corners[corner],
                         .place = pixel / mapSize_,
                         .pictures = {0, 0, 0, std::uint32_t{LayerHaze}},
                         .banks = haze.banks(pixel),
                         .haze = haze.colour,
                         .far = haze.far(pixel.y)};
  };
  quads.add({vertex(0, first), vertex(1, {last.x, first.y}), vertex(2, {first.x, last.y}),
             vertex(3, last)});
}

} // namespace dwe::render
