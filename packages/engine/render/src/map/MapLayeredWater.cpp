#include <map/MapLayeredQuads.hpp>
#include <map/MapLayeredWater.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace dwe::render {

namespace {

// The light of an hour on the water: on the foam, and of the sky in it. The fourths are how strong
// the net on the bottom is, or a sea's light (its own numbers are of the day), and its glints.
struct WaterLight {
  glm::vec4 white;
  glm::vec4 sky;
};
// Linear for a lake, stored for a sea, as map_water.slang works.
constexpr assets::PerHour<WaterLight> LakeLight{
    {{.white = {0.86F, 0.84F, 0.80F, 1.0F}, .sky = {0.20F, 0.28F, 0.34F, 0.8F}},
     {.white = {0.60F, 0.45F, 0.34F, 0.6F}, .sky = {0.20F, 0.17F, 0.19F, 0.8F}},
     {.white = {0.11F, 0.185F, 0.24F, 0.28F}, .sky = {0.026F, 0.045F, 0.075F, 0.6F}}}};
constexpr assets::PerHour<WaterLight> SeaLight{
    {{.white = {1.0F, 0.996F, 0.98F, 1.0F}, .sky = {0.0F, 0.0F, 0.0F, 1.0F}},
     {.white = {0.97F, 0.80F, 0.70F, 0.85F}, .sky = {0.0F, 0.0F, 0.0F, 0.85F}},
     {.white = {0.44F, 0.50F, 0.62F, 0.45F}, .sky = {0.0F, 0.0F, 0.0F, 0.55F}}}};
constexpr glm::vec2 NoGlint{1.0e6F};
// Rings and what stands in the water, as far from a square as they are drawn, in units.
constexpr float RingsReach = 3.0F;

} // namespace

std::span<const rhi::VertexAttribute> waterAttributes() {
  using enum rhi::VertexFormat;
  constexpr auto Four = sizeof(glm::vec4);
  static constexpr std::array<rhi::VertexAttribute, 16> Attributes{{
      {.location = 0, .format = Float4, .offset = offsetof(WaterVertex, place)},
      {.location = 1, .format = Float4, .offset = offsetof(WaterVertex, ray)},
      {.location = 2, .format = Float4, .offset = offsetof(WaterVertex, landAndEye)},
      {.location = 3, .format = Uint16x4, .offset = offsetof(WaterVertex, ground)},
      {.location = 4, .format = Uint16x4, .offset = offsetof(WaterVertex, bed)},
      {.location = 5, .format = Uint16x4, .offset = offsetof(WaterVertex, shore)},
      {.location = 6, .format = Float4, .offset = offsetof(WaterVertex, now)},
      {.location = 7, .format = Float4, .offset = offsetof(WaterVertex, white)},
      {.location = 8, .format = Float4, .offset = offsetof(WaterVertex, sky)},
      {.location = 9, .format = Float4, .offset = offsetof(WaterVertex, fronts)},
      {.location = 10, .format = Float4, .offset = offsetof(WaterVertex, fronts) + Four},
      {.location = 11, .format = Float4, .offset = offsetof(WaterVertex, fronts) + (2 * Four)},
      {.location = 12, .format = Float4, .offset = offsetof(WaterVertex, fronts) + (3 * Four)},
      {.location = 13, .format = Float4, .offset = offsetof(WaterVertex, rings)},
      {.location = 14, .format = Float4, .offset = offsetof(WaterVertex, rings) + Four},
      {.location = 15, .format = Float4, .offset = offsetof(WaterVertex, stands)},
  }};
  return Attributes;
}

MapLayeredWater::Eye MapLayeredWater::Eye::of(const MapCamera& camera, float level) {
  const MapCameraDesc& desc = camera.desc();
  // Across the picture and away from the eye, level: the axes of the water.
  const glm::mat3 toWorld = glm::transpose(glm::mat3{camera.view()});
  const glm::vec3 right = toWorld[0];
  const glm::vec3 away = glm::normalize(glm::cross(glm::vec3{0.0F, 1.0F, 0.0F}, right));
  const auto axes = [&](glm::vec3 way) {
    return glm::vec3{glm::dot(way, right), -way.y, glm::dot(way, away)};
  };
  const glm::vec3 eye = axes(desc.eye) / assets::WaterUnit;
  const glm::vec2 middle = desc.backgroundSize * 0.5F;
  return {.place = {eye.x, eye.z},
          .height = -eye.y - level,
          .first =
              axes(toWorld * glm::vec3{-middle.x, middle.y, -desc.focalLength}) / desc.focalLength,
          .across = axes(toWorld[0]) / desc.focalLength,
          .down = axes(-toWorld[1]) / desc.focalLength};
}

glm::vec3 MapLayeredWater::Eye::ray(glm::vec2 pixel) const {
  return first + (across * pixel.x) + (down * pixel.y);
}

glm::vec2 MapLayeredWater::Eye::on(glm::vec2 pixel) const {
  constexpr float Horizon = 0.02F;
  const glm::vec3 way = ray(pixel);
  return place + (glm::vec2{way.x, way.z} * (height / std::max(way.y, Horizon)));
}

void MapLayeredWater::load(const assets::MapLayerImages& images, const MapWaterShore& shore,
                           const MapLayeredTextures& textures, const MapCamera& camera) {
  release();
  if (!images.layers.water) {
    return;
  }
  const assets::MapWater& water = *images.layers.water;
  shore_ = shore;
  mapSize_ = images.mapSize;
  eye_ = Eye::of(camera, water.level);
  const glm::vec2 middle = mapSize_ * 0.5F;
  flow_ = eye_.on(middle + water.flow) - eye_.on(middle);
  assets::MapHourNames ground;
  for (std::size_t hour = 0; hour < ground.size(); ++hour) {
    ground[hour] = images.layers.hours[hour] ? images.layers.hours[hour]->picture : "";
  }
  const auto made = [&](std::string_view name) {
    return static_cast<std::uint16_t>(textures.find(name).id.index);
  };
  still_ = {.ground = {glm::u16vec3{textures.find(ground)}, made(MapWaterShore::Noise)},
            .bed = {glm::u16vec3{textures.find(water.bed)}, made(MapWaterShore::Lace)},
            .shore = {made(MapWaterShore::Distances), made(MapWaterShore::Places),
                      static_cast<std::uint16_t>(water.kind), 0}};
  waves_->load(water, std::move(shore_.line));
  water_ = water;
}

void MapLayeredWater::release() {
  water_.reset();
  waves_->clear();
  shore_ = {};
}

// The same for every square. A current carries all that is drawn on the water, so the eye goes
// against it.
WaterVertex MapLayeredWater::common(const LayeredPush& hours, double seconds) const {
  WaterVertex vertex = still_;
  const auto& lights = water_->kind == assets::MapWaterKind::Sea ? SeaLight : LakeLight;
  for (std::size_t hour = 0; hour < lights.size(); ++hour) {
    vertex.white += lights[hour].white * hours.weight[hour];
    vertex.sky += lights[hour].sky * hours.weight[hour];
  }
  const glm::vec2 carried = flow_ * static_cast<float>(seconds);
  const glm::vec2 glint = water_->glint ? eye_.on(*water_->glint) : NoGlint;
  vertex.now = {static_cast<float>(seconds), water_->along, glint - carried};
  vertex.landAndEye = {0.0F, 0.0F, eye_.place - carried};
  return vertex;
}

void MapLayeredWater::addWaves(WaterVertex& vertex, const WaterSquareRange& square,
                               double seconds) const {
  struct Near {
    float away;
    glm::vec4 value;
  };
  const auto keepNearest = [](std::vector<Near>& found, std::span<glm::vec4> into) {
    std::ranges::sort(found, {}, &Near::away);
    found.resize(std::min(found.size(), into.size()));
    std::ranges::transform(found, into.begin(), &Near::value);
  };
  std::vector<Near> found;
  for (const WaterFront& front : fronts_) {
    const auto since = static_cast<float>(seconds - front.due);
    const float away = frontDistance(water_->kind, front, since, square.low, square.high);
    if (away < 1.0F) {
      found.push_back({away, {since, front.reach, front.seed, front.height}});
    }
  }
  keepNearest(found, vertex.fronts);
  found.clear();
  const glm::vec2 carried = eye_.place - glm::vec2{vertex.landAndEye.z, vertex.landAndEye.w};
  const glm::vec2 middle = eye_.on(square.first + (WaterSquare * 0.5F));
  for (const WaterRing& ring : rings_) {
    const auto place =
        static_cast<std::size_t>(ring.place * static_cast<float>(shore_.open.size()));
    const glm::vec2 at = eye_.on(shore_.open[std::min(place, shore_.open.size() - 1)]);
    const float away = glm::distance(at, middle);
    if (away < RingsReach) {
      found.push_back(
          {away, {at - carried, static_cast<float>(seconds - ring.born), ring.strength}});
    }
  }
  keepNearest(found, vertex.rings);
  found.clear();
  for (std::size_t index = 0; index < water_->stands.size(); ++index) {
    const assets::MapWaterStand& stand = water_->stands[index];
    const glm::vec2 at = eye_.on(stand.position);
    const float away = glm::distance(at, middle) - stand.radius;
    if (away < RingsReach) {
      found.push_back({away, {at - carried, stand.radius, static_cast<float>(index)}});
    }
  }
  keepNearest(found, {&vertex.stands, 1});
}

// The way up the land at a pixel, on the water.
glm::vec2 MapLayeredWater::landward(glm::vec2 pixel) const {
  const glm::vec2 slope = shore_.landAt(pixel);
  const glm::vec2 here = eye_.on(pixel);
  const float across = std::max(glm::distance(eye_.on(pixel + glm::vec2{1.0F, 0.0F}), here), 1e-6F);
  const float away = std::max(glm::distance(eye_.on(pixel + glm::vec2{0.0F, 1.0F}), here), 1e-6F);
  const glm::vec2 way{slope.x / across, -slope.y / away};
  const float length = glm::length(way);
  return length > 0.0F ? way / length : glm::vec2{0.0F, 1.0F};
}

void MapLayeredWater::addSquare(const LayeredRegion& region, const WaterSquareRange& square,
                                WaterVertex vertex) {
  const glm::vec2 end = glm::min(square.first + WaterSquare, mapSize_);
  const glm::vec2 first = glm::max(square.first, region.pixelMin);
  const glm::vec2 last = glm::min(end, region.pixelMax);
  const auto corner = [&](bool right, bool bottom) {
    const glm::vec2 pixel{right ? last.x : first.x, bottom ? last.y : first.y};
    const glm::vec2 part = (pixel - region.pixelMin) / (region.pixelMax - region.pixelMin);
    vertex.place = {glm::mix(region.clipMin, region.clipMax, part), pixel / mapSize_};
    vertex.ray = {eye_.ray(pixel), eye_.height};
    const glm::vec2 inSquare = (pixel - square.first) / WaterSquare;
    const glm::vec2 across{WaterSquare, 0.0F};
    const glm::vec2 down{0.0F, WaterSquare};
    const glm::vec2 land = glm::mix(
        glm::mix(landward(square.first), landward(square.first + across), inSquare.x),
        glm::mix(landward(square.first + down), landward(square.first + across + down), inSquare.x),
        inSquare.y);
    vertex.landAndEye.x = land.x;
    vertex.landAndEye.y = land.y;
    return vertex;
  };
  const WaterVertex topRight = corner(true, false);
  const WaterVertex bottomLeft = corner(false, true);
  vertices_.insert(vertices_.end(), {corner(false, false), bottomLeft, topRight, topRight,
                                     bottomLeft, corner(true, true)});
}

bool MapLayeredWater::draw(DrawContext& context, std::span<const LayeredRegion> regions,
                           const rhi::GraphicsPipeline& pipeline, const LayeredPush& hours,
                           double seconds) {
  fronts_ = frontsAt(*water_, seconds);
  rings_ = shore_.open.empty() ? std::vector<WaterRing>{} : render::ringsAt(*water_, seconds);
  const WaterVertex every = common(hours, seconds);
  vertices_.clear();
  for (const WaterSquareRange& square : shore_.squares) {
    WaterVertex vertex = every;
    bool waves = false;
    for (const LayeredRegion& region : regions) {
      if (glm::any(glm::greaterThanEqual(square.first, region.pixelMax)) ||
          glm::any(glm::lessThanEqual(square.first + WaterSquare, region.pixelMin))) {
        continue;
      }
      if (!std::exchange(waves, true)) {
        addWaves(vertex, square, seconds);
      }
      addSquare(region, square, vertex);
    }
  }
  return drawVertices(context, pipeline, vertices_, hours);
}

} // namespace dwe::render
