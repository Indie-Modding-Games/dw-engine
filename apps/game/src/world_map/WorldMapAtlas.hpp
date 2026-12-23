#pragma once

#include <VirtualFileSystem.hpp>
#include <WorldChart.hpp>
#include <WorldChartFile.hpp>
#include <WorldChartRoads.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "world_map/WorldMapErrand.hpp"

namespace dwe::app {

// Whether what a pack adds to the map shows in this game: the game's own always does, an
// expansion's only while the save plays it.
using PackPlays = std::function<bool(std::string_view)>;

// The world map's chart as this game plays it: the layers of the packs, read once, and the chart
// and the roads they make together.
class WorldMapAtlas {
public:
  explicit WorldMapAtlas(const assets::VirtualFileSystem& files) : files_{&files} {}

  // Starts reading the layers, off the frame.
  void prepare();
  // The pictures of the game's own layer, once it is read.
  [[nodiscard]] std::span<const game::world_chart::Picture> pictures();
  // Joins the layers that play now. False, logged once, when the packs have no map.
  bool open(const PackPlays& plays);
  [[nodiscard]] const game::world_chart::WorldChart& chart() const { return joined_->chart; }
  [[nodiscard]] const game::world_chart::RoadNetwork& roads() const { return joined_->roads; }

private:
  struct Joined {
    explicit Joined(game::world_chart::WorldChart made) : chart{std::move(made)}, roads{chart} {}

    game::world_chart::WorldChart chart;
    game::world_chart::RoadNetwork roads;
  };

  using Layers = std::vector<game::world_chart::ChartLayer>;

  bool load();

  const assets::VirtualFileSystem* files_;
  std::optional<Layers> layers_;
  WorldMapErrand<Layers> reading_;
  std::vector<bool> playing_;
  std::unique_ptr<Joined> joined_;
};

} // namespace dwe::app
