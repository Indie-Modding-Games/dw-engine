#include <MapWaterShore.hpp>

#include <map/MapLayeredFlows.hpp>
#include <map/MapLayeredQuads.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace dwe::render {

namespace {

// The turns a second at the rim at which the seconds of a whirl are the clock's.
constexpr double Pace = 0.067;

} // namespace

std::span<const rhi::VertexAttribute> flowAttributes() {
  using enum rhi::VertexFormat;
  static constexpr std::array<rhi::VertexAttribute, 5> Attributes{{
      {.location = 0, .format = Float4, .offset = offsetof(FlowVertex, place)},
      {.location = 1, .format = Float4, .offset = offsetof(FlowVertex, at)},
      {.location = 2, .format = Float4, .offset = offsetof(FlowVertex, now)},
      {.location = 3, .format = Uint16x4, .offset = offsetof(FlowVertex, pictures)},
      {.location = 4, .format = Uint16x4, .offset = offsetof(FlowVertex, made)},
  }};
  return Attributes;
}

void MapLayeredFlows::release() {
  whirls_.clear();
  boxes_.clear();
}

void MapLayeredFlows::load(const assets::MapLayerImages& images,
                           const MapLayeredTextures& textures) {
  release();
  if (!images.layers.flows) {
    return;
  }
  mapSize_ = images.mapSize;
  const auto made = [&textures](std::string_view name) {
    return static_cast<std::uint16_t>(textures.find(name).id.index);
  };
  const FlowVertex every{
      .now = {0.0F, 0.0F, 1.0F / mapSize_},
      .pictures = {glm::u16vec3{textures.ground(images.layers)}, made(images.layers.flows->mask)},
      .made = {made(MapWaterShore::Noise), made(MapWaterShore::Lace), 0, 0}};
  for (const assets::MapFlow& flow : images.layers.flows->list) {
    if (!flow.whirl) {
      continue;
    }
    Whirl& whirl = whirls_.emplace_back(flow, every);
    whirl.every.at = {0.0F, 0.0F, (flow.whirl->eye - flow.whirl->centre) / flow.whirl->radius};
    whirl.every.now.y = numberOf(flow.position);
    boxes_.add({flow.position, flow.position + flow.size}, flow.tie);
  }
}

void MapLayeredFlows::add(const Whirl& whirl, const LayeredRegion& part, double seconds) {
  const assets::MapWhirl& rim = *whirl.flow.whirl;
  FlowVertex vertex = whirl.every;
  vertex.now.x = static_cast<float>(seconds * whirl.flow.speed / Pace);
  addRegion(vertices_, part, [&](glm::vec2 pixel, glm::vec2 clip) {
    const glm::vec2 at = (pixel - rim.centre) / rim.radius;
    vertex.place = {clip, pixel / mapSize_};
    vertex.at.x = at.x;
    vertex.at.y = at.y;
    return vertex;
  });
}

bool MapLayeredFlows::draw(const LayeredView& view, const rhi::GraphicsPipeline& pipeline) {
  vertices_.clear();
  boxes_.eachPart(view.regions, [&](std::size_t whirl, const LayeredRegion& part) {
    add(whirls_[whirl], part, view.seconds);
  });
  return drawVertices(view.context, pipeline, vertices_, view.hours);
}

} // namespace dwe::render
