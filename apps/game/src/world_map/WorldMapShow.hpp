#pragma once

#include <RenderDrawer.hpp>
#include <Renderer.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/vec2.hpp>

#include <optional>
#include <span>
#include <string>

#include "world_map/WorldMapCanvas.hpp"
#include "world_map/WorldMapFriends.hpp"
#include "world_map/WorldMapMarks.hpp"
#include "world_map/WorldMapPlate.hpp"
#include "world_map/WorldMapSkin.hpp"

namespace dwe::app {

// A frame of the world map: the part of the window the game draws in, how far down the document it
// starts, what the pad's stick pushes and the seconds since the last one.
struct WorldMapMoment {
  render::Renderer& renderer;
  glm::vec2 screen{0.0F};
  float top = 0.0F;
  glm::vec2 push{0.0F};
  float seconds = 0.0F;
};

// What the player sees of the world map: the picture, drawn in place of the scene, and what its
// document is told. The document answers with the names it wrote, the skin's colours and the
// panels it has over the map.
class WorldMapShow {
public:
  // What only the game knows of the player.
  struct Traveller {
    std::string partner;
    // Since the map opened, or since he went back to himself.
    float seconds = 0.0F;
  };

  WorldMapShow(ui::Ui& ui, const assets::VirtualFileSystem& files) : ui_{&ui}, canvas_{files} {}

  // Each frame the map is closed.
  void prepare(render::Renderer& renderer, std::span<const game::world_chart::Picture> pictures) {
    canvas_.prepare(renderer, pictures);
  }
  // Asks the document for the names of what the player knows.
  void open(const game::world_chart::Visit& visit);
  void close() { canvas_.close(); }
  // Takes the document's answers.
  void listen(WorldMapTour& tour);
  // Whether a pixel is the map's own, with no panel over it.
  [[nodiscard]] bool onMap(glm::vec2 pixel) const;
  void update(const WorldMapMoment& moment, const WorldMapTour& tour,
              const WorldMapFriends& friends, const Traveller& traveller);
  // What to draw in place of the scene; nothing before the first update.
  [[nodiscard]] std::span<render::Drawer* const> drawers() const { return canvas_.drawers(); }

private:
  void compose(const WorldMapMoment& moment, const WorldMapTour& tour);

  ui::Ui* ui_;
  WorldMapCanvas canvas_;
  float seconds_ = 0.0F;
  WorldMapMarks marks_;
  WorldMapSkin skin_;
  WorldMapWriting writing_;
  WorldMapPlateRoom plateRoom_;
  std::string names_;
};

} // namespace dwe::app
