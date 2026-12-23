#pragma once

#include <WorldChart.hpp>
#include <WorldChartFilters.hpp>
#include <WorldChartPlan.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "world_map/WorldMapSearch.hpp"

namespace dwe::app {

// What stays from one opening of the world map to the next.
struct WorldMapNotes {
  game::world_chart::Plan plan;
  game::world_chart::Filters filters;
  bool legend = false;
};

// The rows of the filters: the services in the order they are looked for, then the visited places.
inline constexpr std::array WorldMapFilterRows{
    game::world_chart::Service::Shop,    game::world_chart::Service::Restaurant,
    game::world_chart::Service::Toilet,  game::world_chart::Service::Training,
    game::world_chart::Service::Fishing, game::world_chart::Service::Save,
    game::world_chart::Service::Drinks,  game::world_chart::Service::Boat,
    game::world_chart::Service::Bird,    game::world_chart::Service::Arena,
    game::world_chart::Service::Play,    game::world_chart::Service::Cards,
};
inline constexpr std::size_t WorldMapVisitedRow = WorldMapFilterRows.size();

// The panels open over the map and where the keys are in them.
struct WorldMapPanels {
  bool filters = false;
  std::size_t filterRow = 0;
  WorldMapSearch search;
  // A line shown for a moment: the key of its text, and how many there have been.
  std::string_view notice;
  int notices = 0;

  void tell(std::string_view key) {
    notice = key;
    ++notices;
  }
};

} // namespace dwe::app
