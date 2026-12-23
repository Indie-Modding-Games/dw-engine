#pragma once

#include <ScreenSettings.hpp>
#include <WorldChart.hpp>
#include <WorldChartPlan.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// What the map tells of a point under its name, on its plate and on its card.
struct WorldMapTold {
  // The key of its name; empty while the player does not know it.
  std::string key{};
  // One of the notes of the contract (world_map_note).
  std::string_view note{};
  std::size_t done = 0;
  std::size_t total = 0;
  std::vector<game::world_chart::Service> services{};
  // The key of what it lies in, or hangs from.
  std::string of{};
};

[[nodiscard]] WorldMapTold worldMapTold(const game::world_chart::Visit& visit, std::string_view id);

// As the settings `<name>_key`, `<name>_note` and so on.
void addTold(screens::ScreenSettings& settings, std::string_view name, const WorldMapTold& told);

} // namespace dwe::app
