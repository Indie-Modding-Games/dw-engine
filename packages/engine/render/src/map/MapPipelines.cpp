#include <Renderer.hpp>
#include <dwe/shaders/map.hpp>

#include <map/MapPipelines.hpp>
#include <map/MapQuads.hpp>

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

namespace dwe::render {

namespace {

using assets::SpriteBlend;

// map.slang's vertex input.
constexpr std::array<rhi::VertexAttribute, 7> mapAttributes() {
  const auto attribute = [](std::uint32_t location, rhi::VertexFormat format, std::size_t offset) {
    return rhi::VertexAttribute{
        .location = location, .format = format, .offset = static_cast<std::uint32_t>(offset)};
  };
  return {
      attribute(0, rhi::VertexFormat::Float4, offsetof(MapVertex, position)),
      attribute(1, rhi::VertexFormat::Float2, offsetof(MapVertex, uv)),
      attribute(2, rhi::VertexFormat::Uint2, offsetof(MapVertex, textures)),
      attribute(3, rhi::VertexFormat::Float4, offsetof(MapVertex, color)),
      attribute(4, rhi::VertexFormat::Uint2, offsetof(MapVertex, sampling)),
      attribute(5, rhi::VertexFormat::Float2, offsetof(MapVertex, sourceUv)),
      attribute(6, rhi::VertexFormat::Float4, offsetof(MapVertex, rect)),
  };
}

} // namespace

core::Result<MapPipelines> MapPipelines::create(Renderer& renderer) {
  static constexpr auto Attributes = mapAttributes();
  const auto make = [&renderer](rhi::DepthState depth, rhi::BlendMode blend,
                                std::string_view name) -> core::Result<rhi::GraphicsPipeline> {
    return renderer.createPipeline(
        {
            .spirv = shaders::Map,
            .vertex = {.stride = sizeof(MapVertex), .attributes = Attributes},
            .depth = depth,
            .blend = blend,
            .name = name,
        },
        Pass::Scene);
  };
  auto background = make({}, rhi::BlendMode::Opaque, "map background");
  auto opaque = make(MapDepthWritten, rhi::BlendMode::Opaque, "map layers");
  auto alpha = make(MapDepthTested, rhi::BlendMode::Alpha, "map layers, average");
  auto additive = make(MapDepthTested, rhi::BlendMode::Additive, "map layers, additive");
  auto subtractive = make(MapDepthTested, rhi::BlendMode::Subtractive, "map layers, subtractive");
  auto darken = make(MapDepthTested, rhi::BlendMode::Darken, "map layers, darken");
  for (const auto* pipeline : {&background, &opaque, &alpha, &additive, &subtractive, &darken}) {
    if (!*pipeline) {
      return std::unexpected{pipeline->error()};
    }
  }
  return MapPipelines{
      .background = std::move(*background),
      .opaque = std::move(*opaque),
      .alpha = std::move(*alpha),
      .additive = std::move(*additive),
      .subtractive = std::move(*subtractive),
      .darken = std::move(*darken),
  };
}

const rhi::GraphicsPipeline& MapPipelines::of(SpriteBlend blend) const {
  switch (blend) {
  case SpriteBlend::Opaque:
    return opaque;
  case SpriteBlend::Average:
    return alpha;
  case SpriteBlend::Add:
  case SpriteBlend::AddQuarter:
    return additive;
  case SpriteBlend::Subtract:
    return subtractive;
  case SpriteBlend::Darken:
    return darken;
  }
  return opaque;
}

} // namespace dwe::render
