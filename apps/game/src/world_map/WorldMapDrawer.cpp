#include "world_map/WorldMapDrawer.hpp"

#include <RenderCamera.hpp>
#include <dwe/shaders/world_map.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <utility>

#include "world_map/WorldMapGround.hpp"
#include "world_map/WorldMapRoads.hpp"

namespace dwe::app {

namespace {

constexpr rhi::VertexAttribute attribute(std::uint32_t location, rhi::VertexFormat format,
                                         std::size_t offset) {
  return {.location = location, .format = format, .offset = static_cast<std::uint32_t>(offset)};
}

constexpr std::array Attributes{
    attribute(0, rhi::VertexFormat::Float2, offsetof(MapVertex, position)),
    attribute(1, rhi::VertexFormat::Float2, offsetof(MapVertex, local)),
    attribute(2, rhi::VertexFormat::Float4, offsetof(MapVertex, shape)),
    attribute(3, rhi::VertexFormat::Float4, offsetof(MapVertex, color)),
    attribute(4, rhi::VertexFormat::Uint2, offsetof(MapVertex, textures)),
    attribute(5, rhi::VertexFormat::Uint1, offsetof(MapVertex, kind)),
};

struct Push {
  glm::mat4 projection;
  glm::vec4 sea;
  glm::vec4 look;
};

} // namespace

core::Result<WorldMapDrawer> WorldMapDrawer::create(render::Renderer& renderer,
                                                    const assets::VirtualFileSystem& files) {
  auto pipeline =
      renderer.createPipeline({.spirv = shaders::WorldMap,
                               .vertex = {.stride = sizeof(MapVertex), .attributes = Attributes},
                               .blend = rhi::BlendMode::Alpha,
                               .name = "world map"},
                              render::Pass::Scene);
  if (!pipeline) {
    return std::unexpected{pipeline.error()};
  }
  return WorldMapDrawer{std::move(*pipeline), renderer, files};
}

void WorldMapDrawer::keepFirst(std::span<const game::world_chart::Picture> pictures) {
  for (const std::string& image : worldMapFirstImages(pictures)) {
    art_->keep(image);
  }
}

void WorldMapDrawer::getReady(std::span<const game::world_chart::Picture> pictures) {
  if (!pictures.empty() && !std::exchange(prepared_, true)) {
    keepFirst(pictures);
  }
  art_->update();
}

void WorldMapDrawer::open(const game::world_chart::Visit& visit) {
  mist_->cover(visit);
  keepFirst(visit.chart->pictures);
}

void WorldMapDrawer::close() {
  art_->letGo();
  points_.clear();
  ink_.clear();
}

void WorldMapDrawer::compose(const WorldMapPicture& picture) {
  art_->update();
  mist_->update();
  ink_.clear();
  drawWorldMapSea(picture.view, ink_);
  if (mist_->ready()) {
    drawWorldMapGround(picture, *art_, ink_);
    drawWorldMapRoads(picture, ink_);
    drawWorldMapMist(picture.view, *mist_, *art_, ink_);
    points_.drawOutlines(picture, ink_);
    points_.draw(picture, ink_);
  }
  const WorldMapLook& look = picture.look;
  sea_ = look.sea;
  look_ = {look.saturation, look.contrast, picture.seconds, picture.view.scale};
}

void WorldMapDrawer::draw(render::DrawContext& context) {
  if (context.pass() != render::Pass::Scene || ink_.vertices().empty()) {
    return;
  }
  const auto vertices = context.upload().upload(ink_.vertices());
  if (!vertices) {
    return;
  }
  rhi::CommandList& commands = context.commands();
  commands.bindPipeline(pipeline_);
  commands.pushConstants(
      Push{.projection = render::pixelProjection(context.extent()), .sea = sea_, .look = look_});
  commands.bindVertexBuffer(*vertices);
  commands.draw(static_cast<std::uint32_t>(ink_.vertices().size()));
}

} // namespace dwe::app
