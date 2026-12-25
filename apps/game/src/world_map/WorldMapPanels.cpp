#include "world_map/WorldMapPanels.hpp"

#include <WorldChartFilters.hpp>
#include <WorldChartPoints.hpp>

#include <algorithm>
#include <utility>

#include "world_map/WorldMapScene.hpp"

namespace dwe::app {

using game::world_chart::Hanging;
using game::world_chart::Level;
using game::world_chart::Place;
using game::world_chart::RoadKind;
using game::world_chart::Visit;
using screens::listEntryName;
using screens::ScreenSettings;

namespace {

// The letters shown at once, around the one the pad is on.
constexpr std::size_t LettersShown = 28;

class PanelsWriter {
public:
  explicit PanelsWriter(const WorldMapScene& scene)
      : tour_{scene.tour}, visit_{scene.tour.visit()}, notes_{scene.tour.notes()},
        panels_{scene.tour.panels()}, underCard_{tour_.browser().view().frame.screen().compact &&
                                                 !tour_.browser().selection().chosen.empty()} {}

  void addLevel() {
    const Level level = tour_.browser().view().level();
    const std::string zone = level == Level::Zone ? tour_.browser().zoneInView() : std::string{};
    put("world_map.level",
        std::string{level == Level::World ? "world"
                                          : (level == Level::Island ? "island" : "zone")});
    put("world_map.world", visit_.chart->lands.size() > 1);
    put("world_map.land_key", worldMapNameKey(*visit_.chart, visit_.hereLand()));
    put("world_map.zone_key",
        visit_.known.zones.contains(zone) ? worldMapNameKey(*visit_.chart, zone) : std::string{});
    put("world_map.legend_open", notes_.legend && !underCard_);
    put("world_map.below", std::ranges::any_of(visit_.chart->places, [](const Place& place) {
          return !place.anchor.empty() && place.hanging == Hanging::Below;
        }));
    put("world_map.notice", std::string{panels_.notice});
    put("world_map.notices", static_cast<double>(panels_.notices));
  }

  void addRoute() {
    const auto& route = notes_.plan.route();
    put("world_map.route", route.has_value());
    if (!route) {
      return;
    }
    const std::string& goal = notes_.plan.goal();
    std::string kinds;
    for (const RoadKind kind : route->transports(*visit_.chart)) {
      if (kind != RoadKind::Inside) {
        kinds += kinds.empty() ? "" : ",";
        kinds += nameOf(kind);
      }
    }
    put("world_map.route_key",
        visit_.known.places.contains(goal) ? worldMapNameKey(*visit_.chart, goal) : std::string{});
    put("world_map.route_steps", static_cast<double>(route->steps.size()));
    put("world_map.route_kinds", kinds);
  }

  void addFilters() {
    put("world_map.filters_open", panels_.filters && !underCard_);
    put("world_map.filters", static_cast<double>(WorldMapVisitedRow + 1));
    for (std::size_t row = 0; row < WorldMapFilterRows.size(); ++row) {
      const auto service = WorldMapFilterRows.at(row);
      addFilter(row, nameOf(service), placesWith(*visit_.chart, visit_.known, service),
                notes_.filters.services.contains(service));
    }
    addFilter(WorldMapVisitedRow, "visited", visit_.known.places.size(), notes_.filters.visited);
  }

  void addSearch() {
    const WorldMapSearch& search = panels_.search;
    put("world_map.search_open", search.isOpen());
    put("world_map.search_text", search.text());
    put("world_map.results", static_cast<double>(search.results().size()));
    for (std::size_t row = 0; row < search.results().size(); ++row) {
      const std::string& id = search.results()[row];
      const auto* place = visit_.chart->place(id);
      put(listEntryName("world_map.result", row, "name"), worldMapNameKey(*visit_.chart, id));
      put(listEntryName("world_map.result", row, "zone"),
          place != nullptr ? worldMapNameKey(*visit_.chart, place->zone) : std::string{});
      put(listEntryName("world_map.result", row, "focus"),
          row == search.picked() && !search.letters().held());
    }
    addLetters(search.letters());
  }

  ScreenSettings take() { return std::move(out_); }

private:
  void put(std::string name, ui::UiValue value) {
    out_.push_back({.name = std::move(name), .value = std::move(value)});
  }

  void addLetters(const WorldMapLetters& letters) {
    const std::size_t shown = std::min(letters.all().size(), LettersShown);
    const std::size_t before = std::min(letters.at(), LettersShown / 2);
    const std::size_t first = std::min(letters.at() - before, letters.all().size() - shown);
    put("world_map.letters", static_cast<double>(shown));
    for (std::size_t slot = 0; slot < shown; ++slot) {
      put(listEntryName("world_map.letter", slot, "text"), letters.all()[first + slot]);
      put(listEntryName("world_map.letter", slot, "focus"),
          letters.held() && first + slot == letters.at());
    }
  }

  void addFilter(std::size_t row, std::string_view id, std::size_t count, bool on) {
    put(listEntryName("world_map.filter", row, "id"), std::string{id});
    put(listEntryName("world_map.filter", row, "count"), static_cast<double>(count));
    put(listEntryName("world_map.filter", row, "on"), on);
    put(listEntryName("world_map.filter", row, "focus"), row == panels_.filterRow);
  }

  const WorldMapTour& tour_;
  const Visit& visit_;
  const WorldMapNotes& notes_;
  const WorldMapPanels& panels_;
  // On a phone the card takes the place of the filters and the legend.
  bool underCard_;
  ScreenSettings out_;
};

} // namespace

ScreenSettings worldMapNamesToMeasure(const Visit& visit) {
  const std::vector<WorldMapName> names = worldMapNames(visit);
  ScreenSettings settings{{.name = "world_map.names", .value = static_cast<double>(names.size())}};
  for (std::size_t row = 0; row < names.size(); ++row) {
    settings.push_back(
        {.name = listEntryName("world_map.name", row, "id"), .value = names[row].id});
    settings.push_back(
        {.name = listEntryName("world_map.name", row, "key"), .value = names[row].key});
  }
  return settings;
}

ScreenSettings worldMapPanels(const WorldMapScene& scene) {
  PanelsWriter writer{scene};
  writer.addLevel();
  writer.addRoute();
  writer.addFilters();
  writer.addSearch();
  return writer.take();
}

} // namespace dwe::app
