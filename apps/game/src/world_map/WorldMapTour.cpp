#include "world_map/WorldMapTour.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace dwe::app {

using game::world_chart::Frame;
using game::world_chart::GoalChange;
using game::world_chart::Level;
using game::world_chart::RoadKind;
using game::world_chart::RoadStep;
using game::world_chart::Selection;
using game::world_chart::View;
using game::world_chart::Visit;
using game::world_chart::WorldChart;

namespace {

constexpr float ToolZoom = 1.45F;
constexpr int FilterColumns = 2;

constexpr std::string_view ChooseFirstText = "world_map.choose_first";
constexpr std::string_view AlreadyHereText = "world_map.already_here";
constexpr std::string_view NoWayText = "world_map.no_way";

// The land the map opens on fills the screen.
Frame frameOf(const Visit& visit, const game::world_chart::Screen& screen) {
  const auto* land = visit.chart->land(visit.hereLand());
  const game::world_chart::Box world = visit.chart->bounds();
  return {world, land != nullptr ? land->box : world, screen};
}

std::optional<glm::vec2> directionOf(std::string_view action) {
  constexpr std::array Directions{
      std::pair{std::string_view{"left"}, glm::vec2{-1.0F, 0.0F}},
      std::pair{std::string_view{"right"}, glm::vec2{1.0F, 0.0F}},
      std::pair{std::string_view{"up"}, glm::vec2{0.0F, -1.0F}},
      std::pair{std::string_view{"down"}, glm::vec2{0.0F, 1.0F}},
  };
  const auto found =
      std::ranges::find(Directions, action, [](const auto& entry) { return entry.first; });
  return found != Directions.end() ? std::optional{found->second} : std::nullopt;
}

// Where a zoom from the keys holds the chart still: the pointed point, else the middle.
glm::vec2 heldPixel(const Visit& visit, const View& view, const Selection& selection) {
  const WorldChart& chart = *visit.chart;
  if (const auto* place = chart.place(selection.pointed)) {
    return view.toScreen(place->at);
  }
  if (const auto* zone = chart.zone(selection.pointed)) {
    return view.toScreen(zone->at);
  }
  return view.frame.screen().size * 0.5F;
}

// The pad's buttons while the search is open; the keyboard writes in it.
void pressSearch(WorldMapTour& tour, std::string_view action) {
  WorldMapSearch& search = tour.search();
  if (action == "cancel") {
    search.text().empty() ? search.close() : search.erase();
  } else if (action == "confirm") {
    search.letters().held() ? search.writeLetter() : tour.find(search.picked());
  } else if (const auto direction = directionOf(action)) {
    direction->y != 0.0F ? search.step(static_cast<int>(direction->y))
                         : search.letters().step(static_cast<int>(direction->x));
  }
}

// The keys while the filters are.
void pressFilters(WorldMapTour& tour, WorldMapPanels& panels, std::string_view action) {
  if (action == "cancel") {
    panels.filters = false;
  } else if (action == "confirm") {
    tour.filter(panels.filterRow);
  } else if (const auto direction = directionOf(action)) {
    const int row = static_cast<int>(panels.filterRow) + static_cast<int>(direction->x) +
                    (static_cast<int>(direction->y) * FilterColumns);
    if (row >= 0 && row <= static_cast<int>(WorldMapVisitedRow)) {
      panels.filterRow = static_cast<std::size_t>(row);
    }
  }
}

} // namespace

WorldMapTour::WorldMapTour(const Visit& visit, const game::world_chart::Screen& screen,
                           WorldMapNotes& notes)
    : visit_{&visit}, notes_{&notes}, browser_{visit, frameOf(visit, screen)} {
  notes_->plan.refresh(visit);
}

std::vector<RoadStep> WorldMapTour::ways() const {
  std::vector<RoadStep> ways;
  const std::string& chosen = browser_.selection().chosen;
  if (!visit_->known.places.contains(chosen)) {
    return ways;
  }
  std::ranges::copy_if(visit_->roads->from(chosen), std::back_inserter(ways),
                       [this](const RoadStep& step) {
                         const RoadKind kind = visit_->chart->roads[step.road].kind;
                         return kind != RoadKind::Bird && kind != RoadKind::Maze;
                       });
  return ways;
}

// On a phone the card, the filters and the legend share the bottom of the screen: one at a time.
void WorldMapTour::clearSheets(WorldMapTool tool) {
  const bool sheet = tool == WorldMapTool::Filters || tool == WorldMapTool::Legend;
  if (!sheet || !browser_.view().frame.screen().compact) {
    return;
  }
  const bool carded = !browser_.selection().chosen.empty();
  browser_.choose({});
  panels_.filters = panels_.filters && !carded && tool == WorldMapTool::Filters;
  notes_->legend = notes_->legend && !carded && tool == WorldMapTool::Legend;
}

void WorldMapTour::use(WorldMapTool tool) {
  clearSheets(tool);
  switch (tool) {
  case WorldMapTool::ZoomIn:
    browser_.camera().zoomAt(ToolZoom, heldPixel(*visit_, browser_.view(), browser_.selection()));
    return;
  case WorldMapTool::ZoomOut:
    browser_.camera().zoomAt(1.0F / ToolZoom, browser_.view().frame.screen().size * 0.5F);
    return;
  case WorldMapTool::Home:
    browser_.goHome();
    return;
  case WorldMapTool::Filters:
    panels_.filters = !panels_.filters;
    return;
  case WorldMapTool::Search:
    panels_.search.isOpen() ? panels_.search.close() : panels_.search.open();
    return;
  case WorldMapTool::Legend:
    notes_->legend = !notes_->legend;
    return;
  case WorldMapTool::Goal:
    setGoal();
    return;
  case WorldMapTool::ClearGoal:
    notes_->plan.clear();
    return;
  case WorldMapTool::Enter:
    browser_.enter(std::string{browser_.selection().told()});
    return;
  case WorldMapTool::CloseCard:
    browser_.choose({});
    return;
  case WorldMapTool::Friend:
    return;
  }
}

void WorldMapTour::setGoal() {
  const std::string id = browser_.selection().told();
  if (id.empty() || visit_->chart->land(id) != nullptr) {
    panels_.tell(ChooseFirstText);
    return;
  }
  switch (notes_->plan.choose(*visit_, id)) {
  case GoalChange::Set:
    browser_.showWay(*notes_->plan.route());
    return;
  case GoalChange::AlreadyHere:
    panels_.tell(AlreadyHereText);
    return;
  case GoalChange::NoWay:
    panels_.tell(NoWayText);
    return;
  case GoalChange::Cleared:
    return;
  }
}

bool WorldMapTour::press(std::string_view action) {
  if (panels_.search.isOpen()) {
    pressSearch(*this, action);
    return true;
  }
  if (panels_.filters) {
    pressFilters(*this, panels_, action);
    return true;
  }
  if (const auto direction = directionOf(action)) {
    browser_.step(*direction);
    return true;
  }
  if (action == "confirm") {
    const std::string told = browser_.selection().told();
    told.empty() ? browser_.step({0.0F, 0.0F}) : browser_.enter(told);
    return true;
  }
  return action != "cancel" || browser_.back();
}

void WorldMapTour::filter(std::size_t row) {
  if (row < WorldMapFilterRows.size()) {
    notes_->filters.toggle(WorldMapFilterRows.at(row));
  } else if (row == WorldMapVisitedRow) {
    notes_->filters.visited = !notes_->filters.visited;
  }
}

void WorldMapTour::showWay(std::size_t way) {
  const std::vector<RoadStep> all = ways();
  if (way >= all.size()) {
    return;
  }
  const auto route = visit_->routeTo(all[way].to);
  if (!route) {
    panels_.tell(NoWayText);
  } else if (route->steps.empty()) {
    panels_.tell(AlreadyHereText);
  } else {
    browser_.showWay(*route);
  }
}

void WorldMapTour::find(std::size_t result) {
  if (result < panels_.search.results().size()) {
    browser_.find(panels_.search.results()[result]);
    panels_.search.close();
  }
}

} // namespace dwe::app
