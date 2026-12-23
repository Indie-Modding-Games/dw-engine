#pragma once

#include <RenderDrawer.hpp>
#include <Renderer.hpp>
#include <RhiPipeline.hpp>

#include <memory>
#include <span>

#include "world_map/WorldMapArt.hpp"
#include "world_map/WorldMapInk.hpp"
#include "world_map/WorldMapMist.hpp"
#include "world_map/WorldMapPicture.hpp"
#include "world_map/WorldMapPoints.hpp"

namespace dwe::app {

// Draws the world map in place of the scene (apps/docs/modules/apps/game.md, «World map»): the
// ground, the roads and the points. Names, cards and markers are the document's, over it.
class WorldMapDrawer final : public render::Drawer {
public:
  static core::Result<WorldMapDrawer> create(render::Renderer& renderer,
                                             const assets::VirtualFileSystem& files);

  // While the map is closed: asks for the pictures it opens with and takes in one a frame.
  void getReady(std::span<const game::world_chart::Picture> pictures);
  // Gets ready to show a chart: its mist, and its pictures as a whole.
  void open(const game::world_chart::Visit& visit);
  void close();
  // Before each frame the map is shown in.
  void compose(const WorldMapPicture& picture);

  void draw(render::DrawContext& context) override;

private:
  WorldMapDrawer(rhi::GraphicsPipeline pipeline, render::Renderer& renderer,
                 const assets::VirtualFileSystem& files)
      : pipeline_{std::move(pipeline)}, mist_{std::make_unique<WorldMapMist>(renderer)},
        art_{std::make_unique<WorldMapArt>(renderer, files)} {}

  void keepFirst(std::span<const game::world_chart::Picture> pictures);

  rhi::GraphicsPipeline pipeline_;
  std::unique_ptr<WorldMapMist> mist_;
  std::unique_ptr<WorldMapArt> art_;
  bool prepared_ = false;
  WorldMapInk ink_;
  WorldMapPoints points_;
  glm::vec4 sea_{0.0F};
  // Saturation, contrast, seconds and pixels per unit.
  glm::vec4 look_{1.0F, 1.0F, 0.0F, 1.0F};
};

} // namespace dwe::app
