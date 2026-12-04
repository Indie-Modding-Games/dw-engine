#pragma once

#include <SpeciesCatalog.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/evolution_chart.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

namespace dwe::species {

// The chart's stage boxes by level, in the chart's pixels: the columns and rows of their cells, as
// the pause menu's chart draws them (ui/pause_menu/chart/layout.lua).
struct ChartBox {
  std::vector<std::int32_t> columns{};
  std::vector<std::int32_t> rows{};
};
using ChartGrid = std::array<ChartBox, 5>;
[[nodiscard]] const ChartGrid& originalChartGrid();

// What the layout needs to place an installed species' cell.
struct ChartLayoutInput {
  const SpeciesCatalog* catalog = nullptr;
  const assets::DigimonTable* species = nullptr;
  // Whether some path or special evolution leads to a species: one nothing reaches stays off.
  std::function<bool(std::string_view)> reached{};
  // Whether an asset is there: a species with no icon borrows the one of the cell it is near.
  std::function<bool(std::string_view)> hasAsset{};
  const ChartGrid* grid = &originalChartGrid();
};

// The chart with a cell for each installed species something reaches: the cells already there
// keep their places, and a new one takes the free place of its level's box nearest to the species
// its chart.yaml names (or the first free one), with its own icon. A full box gives a taken place,
// which the chart moves on to a free one on a next page.
[[nodiscard]] assets::EvolutionChart layoutChart(assets::EvolutionChart chart,
                                                 const ChartLayoutInput& input);

} // namespace dwe::species
