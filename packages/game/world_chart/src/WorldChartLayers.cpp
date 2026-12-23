#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <VirtualFileSystem.hpp>
#include <WorldChartFile.hpp>

#include <algorithm>
#include <array>
#include <expected>
#include <format>
#include <functional>
#include <tuple>
#include <utility>

namespace dwe::game::world_chart {

namespace {

template <typename Item, typename Id>
void putOver(std::vector<Item>& items, const std::vector<Item>& layer, Id id) {
  for (const Item& item : layer) {
    const auto same = std::ranges::find_if(
        items, [&](const Item& other) { return std::invoke(id, other) == std::invoke(id, item); });
    if (same == items.end()) {
      items.push_back(item);
    } else {
      *same = item;
    }
  }
}

core::Result<void> checkPlaces(const WorldChart& chart) {
  for (const Zone& zone : chart.zones) {
    if (chart.place(zone.mainPlace) == nullptr) {
      return core::fail(std::format("the zone {} has no main place {}", zone.id, zone.mainPlace));
    }
  }
  for (const Place& place : chart.places) {
    if (chart.zone(place.zone) == nullptr) {
      return core::fail(std::format("the place {} is in no zone {}", place.id, place.zone));
    }
    if (chart.zone(place.id) != nullptr) {
      return core::fail(std::format("a zone and a place are both called {}", place.id));
    }
    if (!place.anchor.empty() && chart.place(place.anchor) == nullptr) {
      return core::fail(std::format("the place {} hangs from no {}", place.id, place.anchor));
    }
  }
  return {};
}

} // namespace

core::Result<void> checkWorldChart(const WorldChart& chart) {
  if (auto places = checkPlaces(chart); !places) {
    return places;
  }
  for (const Road& road : chart.roads) {
    const bool leadsNowhere = chart.place(road.to) == nullptr;
    if (leadsNowhere || chart.place(road.from) == nullptr) {
      return core::fail(std::format("the road from {} to {} has no such end", road.from, road.to));
    }
  }
  for (const auto& [map, spot] : chart.maps) {
    if (chart.place(spot.place) == nullptr) {
      return core::fail(std::format("the map {} is in no place {}", map, spot.place));
    }
  }
  return {};
}

WorldChart withLayer(WorldChart chart, const WorldChart& layer) {
  putOver(chart.zones, layer.zones, &Zone::id);
  putOver(chart.places, layer.places, &Place::id);
  putOver(chart.roads, layer.roads,
          [](const Road& road) { return std::tie(road.from, road.to, road.kind); });
  putOver(chart.lands, layer.lands, &Land::id);
  putOver(chart.pictures, layer.pictures, &Picture::image);
  // A layer may bring the sea around the island, which then goes under it.
  std::ranges::stable_sort(chart.pictures, std::ranges::greater{}, [](const Picture& picture) {
    return picture.box.size().x * picture.box.size().y;
  });
  for (const auto& [map, spot] : layer.maps) {
    chart.maps.insert_or_assign(map, spot);
  }
  return chart;
}

core::Result<std::vector<ChartLayer>> loadChartLayers(const assets::VirtualFileSystem& files) {
  const auto id = assets::AssetId::parse(ChartAsset);
  if (!id) {
    return std::unexpected{id.error()};
  }
  std::vector<ChartLayer> layers;
  for (const assets::AssetSource& source : files.sources(*id)) {
    const auto bytes = files.read(source);
    auto chart = bytes.and_then([&source](const std::vector<std::byte>& read) {
      return parseWorldChart({reinterpret_cast<const char*>(read.data()), read.size()},
                             source.file.string());
    });
    if (chart) {
      layers.push_back({.pack = source.packId, .chart = std::move(*chart)});
    } else if (layers.empty()) {
      return std::unexpected{chart.error()};
    } else {
      core::logWarning("world map: {} adds nothing: {}", source.packId, chart.error().message);
    }
  }
  return layers;
}

WorldChart activeChart(std::span<const ChartLayer> layers,
                       const std::function<bool(std::string_view)>& packActive) {
  if (layers.empty()) {
    return {};
  }
  WorldChart chart = layers.front().chart;
  for (const ChartLayer& layer : layers.subspan(1)) {
    if (!packActive(layer.pack)) {
      continue;
    }
    WorldChart joined = withLayer(chart, layer.chart);
    if (const auto checked = checkWorldChart(joined); checked) {
      chart = std::move(joined);
    } else {
      core::logWarning("world map: {} adds nothing: {}", layer.pack, checked.error().message);
    }
  }
  return chart;
}

} // namespace dwe::game::world_chart
