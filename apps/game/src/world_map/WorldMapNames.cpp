#include "world_map/WorldMapNames.hpp"

#include <CoreNumberText.hpp>
#include <LocalizationCatalog.hpp>

#include <format>
#include <ranges>
#include <utility>

namespace dwe::app {

using game::world_chart::LabelText;
using game::world_chart::Place;
using game::world_chart::SearchEntry;
using game::world_chart::Service;
using game::world_chart::ServiceCount;
using game::world_chart::Visit;
using game::world_chart::WorldChart;
using game::world_chart::Zone;

namespace {

std::string keyOf(const Zone& zone) {
  return zone.nameSlot ? localization::mapNameKey(*zone.nameSlot) : zone.nameKey;
}

// A line of the report: the id, how wide its name is and the name, with tabs between.
void readLine(std::string_view line, WorldMapWriting& writing) {
  const std::size_t width = line.find('\t');
  const std::size_t text = width == std::string_view::npos ? width : line.find('\t', width + 1);
  if (text == std::string_view::npos) {
    return;
  }
  float size = 0.0F;
  core::fromChars(line.data() + width + 1, line.data() + text, size);
  writing.texts.insert_or_assign(
      std::string{line.substr(0, width)},
      LabelText{.text = std::string{line.substr(text + 1)}, .width = size});
}

// A place is found by its own name, its zone's and what it has.
SearchEntry entryOf(const Place& place, const WorldMapWriting& writing) {
  SearchEntry entry{.id = place.id, .texts = {}};
  const auto add = [&](std::string_view id) {
    if (const auto found = writing.texts.find(id); found != writing.texts.end()) {
      entry.texts.push_back(found->second.text);
    }
  };
  add(place.id);
  add(place.zone);
  for (const Service service : place.services) {
    add(nameOf(service));
  }
  return entry;
}

} // namespace

std::string worldMapNameKey(const WorldChart& chart, std::string_view id) {
  if (const Zone* zone = chart.zone(id)) {
    return keyOf(*zone);
  }
  if (const Place* place = chart.place(id)) {
    return place->nameKey;
  }
  const auto* land = chart.land(id);
  return land != nullptr ? land->nameKey : std::string{};
}

std::string worldMapServiceKey(Service service) {
  return std::format("world_map.service.{}", nameOf(service));
}

std::vector<WorldMapName> worldMapNames(const Visit& visit) {
  const WorldChart& chart = *visit.chart;
  std::vector<WorldMapName> names;
  for (const auto* known : {&visit.known.zones, &visit.known.places}) {
    for (const std::string& id : *known) {
      names.push_back({.id = id, .key = worldMapNameKey(chart, id)});
    }
  }
  for (std::size_t i = 0; i < ServiceCount; ++i) {
    const auto service = static_cast<Service>(i);
    names.push_back({.id = std::string{nameOf(service)}, .key = worldMapServiceKey(service)});
  }
  return names;
}

WorldMapWriting worldMapWritingOf(std::string_view report, const Visit& visit) {
  WorldMapWriting writing;
  for (const auto line : std::views::split(report, '\n')) {
    readLine(std::string_view{line}, writing);
  }
  for (const Zone& zone : visit.chart->zones) {
    const auto text = writing.texts.find(zone.id);
    if (visit.known.zones.contains(zone.id) && text != writing.texts.end()) {
      writing.entries.push_back({.id = zone.id, .texts = {text->second.text}});
    }
  }
  for (const Place& place : visit.chart->places) {
    if (visit.known.places.contains(place.id)) {
      writing.entries.push_back(entryOf(place, writing));
    }
  }
  return writing;
}

} // namespace dwe::app
