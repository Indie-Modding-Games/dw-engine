#include "world_map/WorldMapTold.hpp"

#include <WorldChartFilters.hpp>

#include <algorithm>
#include <format>

#include "world_map/WorldMapNames.hpp"

namespace dwe::app {

using game::world_chart::Hanging;
using game::world_chart::Known;
using game::world_chart::Place;
using game::world_chart::Service;
using game::world_chart::Visit;
using game::world_chart::WorldChart;
using game::world_chart::Zone;

namespace {

WorldMapTold toldOfLand(const Visit& visit, std::string_view id) {
  WorldMapTold told{.key = worldMapNameKey(*visit.chart, id), .note = "land"};
  if (id == visit.hereLand()) {
    told.done = visit.known.zones.size();
    told.total = visit.chart->zones.size();
  }
  return told;
}

WorldMapTold toldOfZone(const Visit& visit, const Zone& zone) {
  const Known& known = visit.known;
  if (!known.zones.contains(zone.id)) {
    return {.note = known.nextZones.contains(zone.id) ? "next" : "unknown"};
  }
  WorldMapTold told{.key = worldMapNameKey(*visit.chart, zone.id),
                    .services = knownServices(*visit.chart, known, zone.id)};
  for (const Place& place : visit.chart->places) {
    if (place.zone == zone.id) {
      ++told.total;
      told.done += known.places.contains(place.id) ? 1 : 0;
    }
  }
  const std::string_view whole = told.total == 1 ? "visited" : "all_visited";
  told.note = told.done == told.total ? whole : "some";
  return told;
}

WorldMapTold toldOfPlace(const Visit& visit, const Place& place) {
  const WorldChart& chart = *visit.chart;
  const Known& known = visit.known;
  const std::string zone =
      known.zones.contains(place.zone) ? worldMapNameKey(chart, place.zone) : std::string{};
  if (!known.places.contains(place.id)) {
    return {.note = known.nextPlaces.contains(place.id) ? "next" : "unvisited", .of = zone};
  }
  WorldMapTold told{.key = place.nameKey, .note = "plain", .services = place.services, .of = zone};
  if (!place.anchor.empty()) {
    told.note = place.hanging == Hanging::Below ? "below" : "inside";
    told.of = known.places.contains(place.anchor) ? worldMapNameKey(chart, place.anchor) : "";
  }
  return told;
}

std::string joined(const std::vector<Service>& services) {
  std::string names;
  for (const Service service : services) {
    names += names.empty() ? "" : ",";
    names += nameOf(service);
  }
  return names;
}

} // namespace

WorldMapTold worldMapTold(const Visit& visit, std::string_view id) {
  if (const Zone* zone = visit.chart->zone(id)) {
    return toldOfZone(visit, *zone);
  }
  if (const Place* place = visit.chart->place(id)) {
    return toldOfPlace(visit, *place);
  }
  return toldOfLand(visit, id);
}

void addTold(screens::ScreenSettings& settings, std::string_view name, const WorldMapTold& told) {
  const auto add = [&](std::string_view field, ui::UiValue value) {
    settings.push_back({.name = std::format("{}_{}", name, field), .value = std::move(value)});
  };
  add("key", told.key);
  add("note", std::string{told.note});
  add("done", static_cast<double>(told.done));
  add("total", static_cast<double>(told.total));
  add("services", joined(told.services));
  add("of", told.of);
}

} // namespace dwe::app
