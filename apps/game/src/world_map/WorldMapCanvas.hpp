#pragma once

#include <CoreError.hpp>
#include <RenderDrawer.hpp>
#include <Renderer.hpp>
#include <VirtualFileSystem.hpp>

#include <memory>
#include <span>

#include "world_map/WorldMapDrawer.hpp"
#include "world_map/WorldMapErrand.hpp"

namespace dwe::app {

// The map's drawer, made on a thread while the map is closed, and what it has to draw. The files
// and the renderer must outlive it.
class WorldMapCanvas {
public:
  explicit WorldMapCanvas(const assets::VirtualFileSystem& files) : files_{&files} {}

  // Each frame the map is closed: makes the drawer, then asks for its first pictures.
  void prepare(render::Renderer& renderer, std::span<const game::world_chart::Picture> pictures);
  void open() { opened_ = false; }
  void close();
  // Each frame the map is open; nothing is drawn until the drawer is made.
  void compose(render::Renderer& renderer, const WorldMapPicture& picture);
  // What to draw in place of the scene; nothing before the first picture.
  [[nodiscard]] std::span<render::Drawer* const> drawers() const;

private:
  // Null until it is made, or when it cannot be.
  WorldMapDrawer* drawer(render::Renderer& renderer);

  const assets::VirtualFileSystem* files_;
  std::unique_ptr<WorldMapDrawer> drawer_;
  WorldMapErrand<core::Result<WorldMapDrawer>> making_;
  render::Drawer* shown_ = nullptr;
  bool drawerTried_ = false;
  bool opened_ = false;
};

} // namespace dwe::app
