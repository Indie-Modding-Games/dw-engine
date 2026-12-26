#include <WorldChartRoads.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <queue>
#include <ranges>
#include <utility>

namespace dwe::game::world_chart {

namespace {

// A flight costs the same to anywhere, and each change of place a little, in units.
constexpr float FlightLength = 40.0F;
constexpr float StepLength = 2.0F;

// The kinds of road that lead straight to the next place on the player's own feet.
bool walked(RoadKind kind) {
  return kind != RoadKind::Bird && kind != RoadKind::Maze;
}

using Waiting = std::pair<float, std::string>;
using Queue = std::priority_queue<Waiting, std::vector<Waiting>, std::greater<>>;

} // namespace

float lengthOf(const std::vector<glm::vec2>& path) {
  float length = 0.0F;
  for (std::size_t next = 1; next < path.size(); ++next) {
    length += glm::distance(path[next - 1], path[next]);
  }
  return length;
}

std::vector<RoadKind> Route::transports(const WorldChart& chart) const {
  std::vector<RoadKind> kinds;
  for (const RoadStep& step : steps) {
    const RoadKind kind = chart.roads.at(step.road).kind;
    if (kind != RoadKind::Walk && kind != RoadKind::Inside && !std::ranges::contains(kinds, kind)) {
      kinds.push_back(kind);
    }
  }
  return kinds;
}

struct RoadNetwork::Search {
  std::map<std::string, float, std::less<>> lengths;
  // How each place was reached: the step and the place it left from.
  std::map<std::string, std::pair<RoadStep, std::string>, std::less<>> reached;

  [[nodiscard]] bool improves(std::string_view place, float length) const {
    const auto best = lengths.find(place);
    return best == lengths.end() || length < best->second;
  }
};

RoadNetwork::RoadNetwork(const WorldChart& chart) : chart_{&chart} {
  for (std::size_t index = 0; index < chart.roads.size(); ++index) {
    const Road& road = chart.roads[index];
    lengths_.push_back(road.kind == RoadKind::Bird ? FlightLength : lengthOf(road.path));
    steps_[road.from].push_back({.road = index, .to = road.to, .back = false});
    if (road.kind != RoadKind::Fall) {
      steps_[road.to].push_back({.road = index, .to = road.from, .back = true});
    }
  }
}

std::span<const RoadStep> RoadNetwork::from(std::string_view place) const {
  const auto found = steps_.find(place);
  return found == steps_.end() ? std::span<const RoadStep>{} : std::span{found->second};
}

Known RoadNetwork::known(const std::set<std::string, std::less<>>& visitedMaps,
                         std::string_view hereMap) const {
  Known known;
  const Place* here = chart_->placeOfMap(hereMap);
  for (const std::string& map : visitedMaps) {
    if (const Place* place = chart_->placeOfMap(map)) {
      known.places.insert(place->id);
      known.zones.insert(place->zone);
    }
  }
  if (here == nullptr) {
    return known;
  }
  known.here = here->id;
  known.hereZone = here->zone;
  known.places.insert(here->id);
  known.zones.insert(here->zone);
  addNext(known);
  return known;
}

// What is one road away from the player, and from the places known in the zone.
void RoadNetwork::addNext(Known& known) const {
  for (const RoadStep& step : from(known.here)) {
    if (walked(chart_->roads[step.road].kind)) {
      known.nextPlaces.insert(step.to);
    }
  }
  for (const std::string& place : known.places) {
    if (chart_->place(place)->zone != known.hereZone) {
      continue;
    }
    for (const RoadStep& step : from(place)) {
      const RoadKind kind = chart_->roads[step.road].kind;
      if (walked(kind) && (kind != RoadKind::Boat || place == known.here)) {
        known.nextZones.insert(chart_->place(step.to)->zone);
      }
    }
  }
  known.nextZones.erase(known.hereZone);
}

RoadNetwork::Search RoadNetwork::search(const Known& known, std::string_view to,
                                        std::string_view birdFrom) const {
  const auto open = [&](std::string_view place, const RoadStep& step) {
    const RoadKind kind = chart_->roads[step.road].kind;
    if (kind == RoadKind::Bird) {
      return place == birdFrom && known.places.contains(step.to);
    }
    return kind != RoadKind::Maze && (known.places.contains(step.to) || step.to == to);
  };
  Search search;
  search.lengths[known.here] = 0.0F;
  Queue queue;
  queue.emplace(0.0F, known.here);
  while (!queue.empty()) {
    const auto [length, place] = queue.top();
    queue.pop();
    if (length > search.lengths[place] || !known.places.contains(place)) {
      continue;
    }
    for (const RoadStep& step : from(place)) {
      const float next = length + lengths_[step.road] + StepLength;
      if (open(place, step) && search.improves(step.to, next)) {
        search.lengths[step.to] = next;
        search.reached[step.to] = {step, place};
        queue.emplace(next, step.to);
      }
    }
  }
  return search;
}

std::optional<Route> RoadNetwork::route(const Known& known, std::string_view to,
                                        std::string_view birdFrom) const {
  if (known.here.empty()) {
    return std::nullopt;
  }
  const Search found = search(known, to, birdFrom);
  const auto length = found.lengths.find(to);
  if (length == found.lengths.end()) {
    return std::nullopt;
  }
  Route route{.steps = {}, .path = {}, .length = length->second};
  for (std::string place{to}; place != known.here;) {
    const auto& [step, before] = found.reached.at(place);
    route.steps.push_back(step);
    place = before;
  }
  std::ranges::reverse(route.steps);
  for (const RoadStep& step : route.steps) {
    std::vector<glm::vec2> path = chart_->roads[step.road].path;
    if (step.back) {
      std::ranges::reverse(path);
    }
    route.path.insert(route.path.end(), path.begin() + (route.path.empty() ? 0 : 1), path.end());
  }
  return route;
}

std::optional<std::string> RoadNetwork::nearestIn(const Known& known, std::string_view zone,
                                                  std::string_view birdFrom) const {
  std::optional<std::string> nearest;
  float shortest = 0.0F;
  for (const Place& place : chart_->places) {
    if (place.zone != zone) {
      continue;
    }
    const auto way = route(known, place.id, birdFrom);
    if (way && (!nearest || way->length < shortest)) {
      nearest = place.id;
      shortest = way->length;
    }
  }
  return nearest;
}

} // namespace dwe::game::world_chart
