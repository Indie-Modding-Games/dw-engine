#include <Renderer.hpp>
#include <dwe/shaders/map_cover.hpp>
#include <dwe/shaders/map_current.hpp>
#include <dwe/shaders/map_fall.hpp>
#include <dwe/shaders/map_flow.hpp>
#include <dwe/shaders/map_layers.hpp>
#include <dwe/shaders/map_water.hpp>

#include <map/MapLayeredFalls.hpp>
#include <map/MapLayeredFlows.hpp>
#include <map/MapLayeredPipelines.hpp>
#include <map/MapLayeredQuads.hpp>
#include <map/MapLayeredWater.hpp>
#include <map/MapPipelines.hpp>

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

namespace dwe::render {

core::Result<MapLayeredPipelines> MapLayeredPipelines::create(Renderer& renderer) {
  const auto make = [&renderer](std::span<const std::uint32_t> shader, rhi::DepthState depth,
                                rhi::BlendMode blend, std::string_view name) {
    return renderer.createPipeline(
        {.spirv = shader,
         .vertex = {.stride = sizeof(LayeredVertex), .attributes = layeredAttributes()},
         .depth = depth,
         .blend = blend,
         .name = name},
        Pass::Scene);
  };
  auto base = make(shaders::MapLayers, {}, rhi::BlendMode::Opaque, "layered ground");
  auto over = make(shaders::MapLayers, {}, rhi::BlendMode::PremultipliedAlpha, "layered planes");
  auto water = renderer.createPipeline(
      {.spirv = shaders::MapWater,
       .vertex = {.stride = sizeof(WaterVertex), .attributes = waterAttributes()},
       .depth = {},
       .blend = rhi::BlendMode::Opaque,
       .name = "layered water"},
      Pass::Scene);
  const auto flowing = [&renderer](std::span<const std::uint32_t> shader, std::string_view name) {
    return renderer.createPipeline(
        {.spirv = shader,
         .vertex = {.stride = sizeof(FlowVertex), .attributes = flowAttributes()},
         .depth = {},
         .blend = rhi::BlendMode::PremultipliedAlpha,
         .name = name},
        Pass::Scene);
  };
  auto current = flowing(shaders::MapCurrent, "layered current");
  auto flows = flowing(shaders::MapFlow, "layered flows");
  auto falls = renderer.createPipeline(
      {.spirv = shaders::MapFall,
       .vertex = {.stride = sizeof(FallVertex), .attributes = fallAttributes()},
       .depth = {},
       .blend = rhi::BlendMode::PremultipliedAlpha,
       .name = "layered falls"},
      Pass::Scene);
  auto pieces = make(shaders::MapLayers, MapDepthTested, rhi::BlendMode::PremultipliedAlpha,
                     "layered pieces");
  auto cover = make(shaders::MapCover, MapDepthTested, rhi::BlendMode::Alpha, "layered cover");
  auto hiding =
      make(shaders::MapCover, MapDepthWritten, rhi::BlendMode::Alpha, "layered cover depth");
  for (const auto* pipeline :
       {&base, &over, &current, &water, &flows, &falls, &pieces, &cover, &hiding}) {
    if (!*pipeline) {
      return std::unexpected{pipeline->error()};
    }
  }
  return MapLayeredPipelines{.base = std::move(*base),
                             .over = std::move(*over),
                             .current = std::move(*current),
                             .water = std::move(*water),
                             .flows = std::move(*flows),
                             .falls = std::move(*falls),
                             .pieces = std::move(*pieces),
                             .cover = std::move(*cover),
                             .coverDepth = std::move(*hiding)};
}

} // namespace dwe::render
