#include <WorldChartPoints.hpp>

#include <algorithm>
#include <array>
#include <utility>

#include "world_map/WorldMapScene.hpp"
#include "world_map/WorldMapTold.hpp"

namespace dwe::app {

using game::world_chart::Compass;
using game::world_chart::Road;
using game::world_chart::RoadStep;
using game::world_chart::Service;
using game::world_chart::Visit;
using screens::listEntryName;
using screens::ScreenSettings;

namespace {

constexpr std::array<std::string_view, 8> Sides{"east", "southeast", "south", "southwest",
                                                "west", "northwest", "north", "northeast"};

struct Card {
  std::string_view kind = "none";
  std::string about{};
  std::size_t maps = 0;
  bool enter = false;
  bool goal = false;
  bool bird = false;
};

Card cardOf(const Visit& visit, std::string_view id) {
  if (const auto* zone = visit.chart->zone(id)) {
    const bool known = visit.known.zones.contains(zone->id);
    return {.kind = "zone",
            .about = known ? zone->about : std::string{},
            .enter = known,
            .goal = zone->id != visit.known.hereZone};
  }
  if (const auto* place = visit.chart->place(id)) {
    const bool flies = std::ranges::contains(place->services, Service::Bird);
    return {.kind = "place",
            .maps = static_cast<std::size_t>(std::ranges::count_if(
                visit.chart->maps, [&](const auto& map) { return map.second.place == id; })),
            .goal = id != visit.known.here,
            .bird = flies && visit.known.places.contains(place->id)};
  }
  const auto* land = visit.chart->land(id);
  return land != nullptr
             ? Card{.kind = "land", .about = land->about, .enter = land->id == visit.hereLand()}
             : Card{};
}

// The exits of the card's place: where each leads, how and by which side.
void addWays(const WorldMapScene& scene, ScreenSettings& out) {
  const Visit& visit = scene.tour.visit();
  const std::vector<RoadStep> ways = scene.tour.ways();
  out.push_back({.name = "world_map.ways", .value = static_cast<double>(ways.size())});
  for (std::size_t row = 0; row < ways.size(); ++row) {
    const Road& road = visit.chart->roads[ways[row].road];
    std::vector<glm::vec2> path = road.path;
    if (ways[row].back) {
      std::ranges::reverse(path);
    }
    const bool known = visit.known.places.contains(ways[row].to);
    const Compass side = game::world_chart::compassOf(path);
    out.push_back({.name = listEntryName("world_map.way", row, "name"),
                   .value = known ? worldMapNameKey(*visit.chart, ways[row].to) : std::string{}});
    out.push_back({.name = listEntryName("world_map.way", row, "kind"),
                   .value = std::string{nameOf(road.kind)}});
    out.push_back({.name = listEntryName("world_map.way", row, "side"),
                   .value = std::string{Sides.at(static_cast<std::size_t>(side))}});
  }
}

} // namespace

ScreenSettings worldMapCard(const WorldMapScene& scene) {
  const Visit& visit = scene.tour.visit();
  const std::string& chosen = scene.tour.browser().selection().chosen;
  const Card card = cardOf(visit, chosen);
  ScreenSettings out{{.name = "world_map.card", .value = std::string{card.kind}}};
  if (card.kind == "none") {
    return out;
  }
  const bool goal = scene.tour.notes().plan.leadsTo(*visit.chart, chosen);
  const std::string_view goalButton = !card.goal ? "none" : (goal ? "clear" : "set");
  const auto player = scene.friends.rowAt(chosen);
  addTold(out, "world_map.card", worldMapTold(visit, chosen));
  out.append_range(ScreenSettings{
      {.name = "world_map.card_about", .value = card.about},
      {.name = "world_map.card_maps", .value = static_cast<double>(card.maps)},
      {.name = "world_map.card_goal", .value = std::string{goalButton}},
      {.name = "world_map.card_enter", .value = card.enter},
      {.name = "world_map.card_player", .value = player ? static_cast<double>(*player) : -1.0},
      {.name = "world_map.card_bird", .value = card.bird},
  });
  addWays(scene, out);
  return out;
}

} // namespace dwe::app
