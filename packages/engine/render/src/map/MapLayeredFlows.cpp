#include <map/MapLayeredFlows.hpp>
#include <map/MapLayeredQuads.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace dwe::render {

std::span<const rhi::VertexAttribute> flowAttributes() {
  using enum rhi::VertexFormat;
  static constexpr std::array<rhi::VertexAttribute, 6> Attributes{{
      {.location = 0, .format = Float4, .offset = offsetof(FlowVertex, place)},
      {.location = 1, .format = Float2, .offset = offsetof(FlowVertex, at)},
      {.location = 2, .format = Float2, .offset = offsetof(FlowVertex, eye)},
      {.location = 3, .format = Float2, .offset = offsetof(FlowVertex, turned)},
      {.location = 4, .format = Uint2, .offset = offsetof(FlowVertex, pictures)},
      {.location = 5,
       .format = Uint2,
       .offset = offsetof(FlowVertex, pictures) + sizeof(glm::uvec2)},
  }};
  return Attributes;
}

std::optional<LayeredRegion> flowPart(const LayeredRegion& region, const assets::MapFlow& flow) {
  const glm::vec2 first = glm::max(region.pixelMin, flow.position);
  const glm::vec2 last = glm::min(region.pixelMax, flow.position + flow.size);
  if (first.x >= last.x || first.y >= last.y) {
    return std::nullopt;
  }
  const auto clip = [&region](glm::vec2 pixel) {
    return glm::mix(region.clipMin, region.clipMax,
                    (pixel - region.pixelMin) / (region.pixelMax - region.pixelMin));
  };
  return LayeredRegion{
      .clipMin = clip(first), .clipMax = clip(last), .pixelMin = first, .pixelMax = last};
}

float flowed(const assets::MapFlow& flow, double seconds) {
  const double gone = seconds * flow.speed / (flow.whirl ? 1.0 : flow.length);
  return static_cast<float>(gone - std::floor(gone));
}

void MapLayeredFlows::load(const assets::MapLayers& layers, const MapLayeredTextures& textures,
                           glm::vec2 mapSize) {
  release();
  if (!layers.flows) {
    return;
  }
  mapSize_ = mapSize;
  const std::uint32_t mask = textures.find(layers.flows->mask).id.index;
  for (const assets::MapFlow& flow : layers.flows->list) {
    flows_.push_back({.flow = flow, .pictures = {textures.find(flow.picture), mask}});
  }
}

std::vector<LayeredRegion> MapLayeredFlows::under(std::span<const LayeredRegion> regions) const {
  std::vector<LayeredRegion> parts;
  for (const Flow& entry : flows_) {
    for (const LayeredRegion& region : regions) {
      if (const auto part = flowPart(region, entry.flow)) {
        parts.push_back(*part);
      }
    }
  }
  return parts;
}

void MapLayeredFlows::add(const Flow& entry, const LayeredRegion& part, float gone) {
  const assets::MapFlow& flow = entry.flow;
  FlowVertex vertex{.pictures = entry.pictures};
  if (flow.whirl) {
    vertex.eye = (flow.whirl->eye - flow.whirl->centre) / flow.whirl->radius;
    vertex.turned = {gone, 1.0F};
  }
  const auto corner = [&](float right, float bottom) {
    const glm::vec2 at{right, bottom};
    const glm::vec2 pixel = glm::mix(part.pixelMin, part.pixelMax, at);
    vertex.place = {glm::mix(part.clipMin, part.clipMax, at), pixel / mapSize_};
    const glm::vec2 inside = pixel - flow.position;
    vertex.at = flow.whirl ? (pixel - flow.whirl->centre) / flow.whirl->radius
                           : glm::vec2{(inside.y / flow.length) - gone, inside.x / flow.size.x};
    return vertex;
  };
  const FlowVertex topRight = corner(1.0F, 0.0F);
  const FlowVertex bottomLeft = corner(0.0F, 1.0F);
  vertices_.insert(vertices_.end(), {corner(0.0F, 0.0F), bottomLeft, topRight, topRight, bottomLeft,
                                     corner(1.0F, 1.0F)});
}

bool MapLayeredFlows::draw(DrawContext& context, std::span<const LayeredRegion> regions,
                           const rhi::GraphicsPipeline& pipeline, const LayeredPush& hours,
                           double seconds) {
  vertices_.clear();
  for (const Flow& entry : flows_) {
    const float gone = flowed(entry.flow, seconds);
    for (const LayeredRegion& region : regions) {
      if (const auto part = flowPart(region, entry.flow)) {
        add(entry, *part, gone);
      }
    }
  }
  return drawVertices(context, pipeline, vertices_, hours);
}

} // namespace dwe::render
