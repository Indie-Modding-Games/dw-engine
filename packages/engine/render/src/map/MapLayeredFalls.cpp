#include <MapWaterShore.hpp>

#include <map/MapLayeredFalls.hpp>
#include <map/MapLayeredQuads.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace dwe::render {

namespace {

// How far round its foot a fall stirs the water, and how high its mist and drops go, in units.
constexpr glm::vec2 StirsFrom{1.1F, 0.9F};
constexpr glm::vec2 StirsTo{1.1F, 1.2F};

} // namespace

std::span<const rhi::VertexAttribute> fallAttributes() {
  using enum rhi::VertexFormat;
  static constexpr std::array<rhi::VertexAttribute, 9> Attributes{{
      {.location = 0, .format = Float4, .offset = offsetof(FallVertex, place)},
      {.location = 1, .format = Float4, .offset = offsetof(FallVertex, at)},
      {.location = 2, .format = Float4, .offset = offsetof(FallVertex, ray)},
      {.location = 3, .format = Float4, .offset = offsetof(FallVertex, eyeAndCurrent)},
      {.location = 4, .format = Float4, .offset = offsetof(FallVertex, foot)},
      {.location = 5, .format = Float4, .offset = offsetof(FallVertex, line)},
      {.location = 6, .format = Float4, .offset = offsetof(FallVertex, now)},
      {.location = 7, .format = Uint16x4, .offset = offsetof(FallVertex, pictures)},
      {.location = 8, .format = Uint16x4, .offset = offsetof(FallVertex, made)},
  }};
  return Attributes;
}

void MapLayeredFalls::release() {
  falls_.clear();
  boxes_.clear();
}

void MapLayeredFalls::load(const assets::MapLayerImages& images, const MapLayeredTextures& textures,
                           const MapCamera& camera) {
  release();
  if (!images.layers.flows || !images.layers.water) {
    return;
  }
  const assets::MapWater& water = *images.layers.water;
  mapSize_ = images.mapSize;
  eye_ = WaterEye::of(camera, water.level);
  const glm::vec2 middle = mapSize_ * 0.5F;
  const glm::vec2 current = eye_.on(middle + water.flow) - eye_.on(middle);
  const assets::Image& mask = *images.find(images.layers.flows->mask);
  const float scale = static_cast<float>(mask.width) / mapSize_.x;
  const auto made = [&textures](std::string_view name) {
    return static_cast<std::uint16_t>(textures.find(name).id.index);
  };
  for (const assets::MapFlow& flow : images.layers.flows->list) {
    const auto foot = flow.whirl ? std::nullopt : assets::fallFoot(mask, scale, flow);
    if (!foot) {
      continue;
    }
    const glm::vec2 left = eye_.on(foot->left);
    const glm::vec2 right = eye_.on(foot->right);
    const glm::vec2 lands = (foot->left + foot->right) * 0.5F;
    const float unit =
        glm::distance(foot->left, foot->right) / std::max(glm::distance(left, right), 1e-3F);
    falls_.push_back(
        {.at = {0.0F, 0.0F, flow.size},
         .eyeAndCurrent = {eye_.place, current},
         .foot = {(left + right) * 0.5F, (right - left) * 0.5F},
         .line = {foot->left - flow.position, foot->right - flow.position},
         .now = {0.0F, flow.speed / flow.length, flow.length, numberOf(flow.position)},
         .pictures = {glm::u16vec3{textures.find(flow.picture)}, made(images.layers.flows->mask)},
         .made = {made(MapWaterShore::Noise), made(MapWaterShore::Lace),
                  made(MapWaterShore::Places), 0}});
    boxes_.add({flow.position, flow.position + flow.size}, flow.tie);
    boxes_.add({glm::vec2{foot->left.x, lands.y} - (StirsFrom * unit),
                glm::vec2{foot->right.x, lands.y} + (StirsTo * unit)},
               flow.tie);
  }
}

void MapLayeredFalls::add(std::size_t box, const LayeredRegion& part, float seconds) {
  FallVertex vertex = falls_[box / BoxesOfOne];
  vertex.now.x = seconds;
  vertex.made.w = static_cast<std::uint16_t>(box % BoxesOfOne);
  const LayeredBox& water = boxes_.all()[box - (box % BoxesOfOne)];
  addRegion(vertices_, part, [&](glm::vec2 pixel, glm::vec2 clip) {
    vertex.place = {clip, pixel / mapSize_};
    vertex.at = {pixel - water.first, water.last - water.first};
    vertex.ray = {eye_.ray(pixel), eye_.height};
    return vertex;
  });
}

bool MapLayeredFalls::draw(const LayeredView& view, const rhi::GraphicsPipeline& pipeline) {
  vertices_.clear();
  boxes_.eachPart(view.regions, [&](std::size_t box, const LayeredRegion& part) {
    add(box, part, static_cast<float>(view.seconds));
  });
  return drawVertices(view.context, pipeline, vertices_, view.hours);
}

} // namespace dwe::render
