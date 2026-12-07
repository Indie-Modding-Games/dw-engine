#include <ChartLayout.hpp>

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <utility>

namespace dwe::species {

namespace {

constexpr std::int32_t ChartTop = 43;
constexpr std::int32_t RowStep = 19;
constexpr std::int32_t BabyRowStep = 38;

struct ChartPlace {
  std::int32_t x = 0;
  std::int32_t y = 0;

  auto operator<=>(const ChartPlace&) const = default;
};

std::vector<std::int32_t> rowsFrom(std::int32_t count, std::int32_t step) {
  std::vector<std::int32_t> rows;
  for (std::int32_t row = 0; row < count; ++row) {
    rows.push_back(ChartTop + (row * step));
  }
  return rows;
}

std::vector<ChartPlace> placesOf(const ChartBox& box) {
  std::vector<ChartPlace> places;
  for (const std::int32_t x : box.columns) {
    for (const std::int32_t y : box.rows) {
      places.push_back({.x = x, .y = y});
    }
  }
  return places;
}

std::optional<ChartPlace> nearPlace(const assets::EvolutionChart& chart, const ChartHint& hint) {
  if (!hint.near) {
    return std::nullopt;
  }
  const auto near = std::ranges::find(chart.entries, *hint.near, &assets::ChartCell::digimon);
  if (near == chart.entries.end()) {
    return std::nullopt;
  }
  return ChartPlace{.x = near->x, .y = near->y};
}

ChartPlace placeFor(const ChartBox& box, const std::set<ChartPlace>& taken,
                    std::optional<ChartPlace> near) {
  std::vector<ChartPlace> places = placesOf(box);
  if (near) {
    std::ranges::stable_sort(places, {}, [&](const ChartPlace& place) {
      return std::pair{std::abs(place.y - near->y), std::abs(place.x - near->x)};
    });
  }
  const auto free =
      std::ranges::find_if(places, [&](const ChartPlace& place) { return !taken.contains(place); });
  return free != places.end() ? *free : places.front();
}

struct ChartIcon {
  std::string image{};
  std::int32_t u = 0;
  std::int32_t v = 0;
  std::int32_t palette = 0;
};

ChartIcon iconOf(const assets::EvolutionChart& chart, const CatalogSpecies& species,
                 const ChartLayoutInput& input) {
  std::string icon = species.definition.id.assetFolder() + "/icon";
  if (!input.hasAsset || input.hasAsset(icon) || chart.entries.empty()) {
    return {.image = std::move(icon)};
  }
  auto near = chart.entries.begin();
  if (species.chart.near) {
    near = std::ranges::find(chart.entries, *species.chart.near, &assets::ChartCell::digimon);
    near = near != chart.entries.end() ? near : chart.entries.begin();
  }
  return {.image = near->image, .u = near->u, .v = near->v, .palette = near->palette};
}

} // namespace

const ChartGrid& originalChartGrid() {
  static const ChartGrid grid{
      ChartBox{.columns = {30}, .rows = rowsFrom(4, BabyRowStep)},
      ChartBox{.columns = {67}, .rows = rowsFrom(4, BabyRowStep)},
      ChartBox{.columns = {104}, .rows = rowsFrom(9, RowStep)},
      ChartBox{.columns = {141, 165, 189, 213}, .rows = rowsFrom(8, RowStep)},
      ChartBox{.columns = {250, 274}, .rows = rowsFrom(8, RowStep)},
      ChartBox{.columns = {297}, .rows = rowsFrom(8, RowStep)},
  };
  return grid;
}

assets::EvolutionChart layoutChart(assets::EvolutionChart chart, const ChartLayoutInput& input) {
  if (input.catalog == nullptr) {
    return chart;
  }
  std::set<ChartPlace> taken;
  for (const assets::ChartCell& cell : chart.entries) {
    taken.insert({.x = cell.x, .y = cell.y});
  }
  for (const CatalogSpecies& species : input.catalog->species()) {
    const std::string id = species.definition.id.contentId();
    const bool onChart = std::ranges::contains(chart.entries, id, &assets::ChartCell::digimon);
    if (species.original || species.hatch || onChart || (input.reached && !input.reached(id))) {
      continue;
    }
    const auto level = static_cast<std::size_t>(species.definition.level - 1);
    const ChartPlace place =
        placeFor(input.grid->at(level), taken, nearPlace(chart, species.chart));
    taken.insert(place);
    const auto* row = input.species != nullptr ? input.species->find(id) : nullptr;
    ChartIcon icon = iconOf(chart, species, input);
    chart.entries.push_back({.digimon = id,
                             .index = row != nullptr ? row->index : 0,
                             .x = place.x,
                             .y = place.y,
                             .u = icon.u,
                             .v = icon.v,
                             .palette = icon.palette,
                             .image = std::move(icon.image)});
  }
  return chart;
}

} // namespace dwe::species
