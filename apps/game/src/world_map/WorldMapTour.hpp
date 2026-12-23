#pragma once

#include <WorldChartBrowser.hpp>
#include <WorldChartPlan.hpp>
#include <WorldChartRoads.hpp>
#include <WorldChartView.hpp>

#include <cstddef>
#include <string_view>
#include <vector>

#include "world_map/WorldMapPanels.hpp"
#include "world_map/WorldMapTool.hpp"

namespace dwe::app {

// One opening of the world map, from the M key to its close: where the player looks, what he has
// chosen and what the buttons do.
class WorldMapTour {
public:
  // The visit and the notes must outlive it.
  WorldMapTour(const game::world_chart::Visit& visit, const game::world_chart::Screen& screen,
               WorldMapNotes& notes);

  [[nodiscard]] const game::world_chart::Visit& visit() const { return *visit_; }
  [[nodiscard]] game::world_chart::Browser& browser() { return browser_; }
  [[nodiscard]] const game::world_chart::Browser& browser() const { return browser_; }
  [[nodiscard]] const WorldMapNotes& notes() const { return *notes_; }
  [[nodiscard]] const WorldMapPanels& panels() const { return panels_; }
  [[nodiscard]] WorldMapSearch& search() { return panels_.search; }
  // The roads out of the place whose card is open, but the bird and those nobody can tell.
  [[nodiscard]] std::vector<game::world_chart::RoadStep> ways() const;

  void use(WorldMapTool tool);
  // A direction, confirm or cancel; false when cancel leaves the map.
  bool press(std::string_view action);
  // The rows of the panels, by a click.
  void filter(std::size_t row);
  void showWay(std::size_t way);
  void find(std::size_t result);

private:
  void setGoal();
  void clearSheets(WorldMapTool tool);

  const game::world_chart::Visit* visit_;
  WorldMapNotes* notes_;
  game::world_chart::Browser browser_;
  WorldMapPanels panels_;
};

} // namespace dwe::app
