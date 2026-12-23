#include <WorldChartPoints.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

namespace dwe::game::world_chart {

namespace {

// A point counts as «that way» within this slope of the push, and the further from it the more it
// costs to reach.
constexpr float WidestSlope = 1.9F;
constexpr float SlopeCost = 1.1F;
constexpr float LeastAhead = 0.4F;
constexpr float SmallPointReach = 0.55F;
// The first points of a path, which say where it leaves to.
constexpr std::size_t LeavingPoints = 4;

template <typename Item>
std::vector<Point> pointsOf(const std::vector<Item>& items) {
  std::vector<Point> points;
  for (const Item& item : items) {
    points.push_back({.id = item.id, .at = item.at});
  }
  return points;
}

struct Nearest {
  std::optional<std::string> id;
  float distance;

  void offer(const std::string& candidate, float away) {
    if (away < distance) {
      id = candidate;
      distance = away;
    }
  }
};

} // namespace

std::vector<Point> pointsAt(const WorldChart& chart, const Known& known, Level level) {
  switch (level) {
  case Level::World:
    return pointsOf(chart.lands);
  case Level::Island:
    return pointsOf(chart.zones);
  case Level::Zone:
    break;
  }
  std::vector<Place> shown;
  std::ranges::copy_if(chart.places, std::back_inserter(shown),
                       [&known](const Place& place) { return showsPlace(known, place); });
  return pointsOf(shown);
}

const Point* pointTowards(std::span<const Point> points, std::string_view from,
                          glm::vec2 direction) {
  const auto start = std::ranges::find(points, from, &Point::id);
  if (start == points.end()) {
    return nullptr;
  }
  const Point* best = nullptr;
  float least = 0.0F;
  for (const Point& point : points) {
    const glm::vec2 way = point.at - start->at;
    const float ahead = glm::dot(way, direction);
    if (point.id == from || ahead < LeastAhead) {
      continue;
    }
    const float slope = std::abs((way.x * direction.y) - (way.y * direction.x)) / ahead;
    const float cost = glm::length(way) * (1.0F + (slope * SlopeCost));
    if (slope <= WidestSlope && (best == nullptr || cost < least)) {
      best = &point;
      least = cost;
    }
  }
  return best;
}

bool showsPlace(const Known& known, const Place& place) {
  return known.places.contains(place.id) || known.nextPlaces.contains(place.id) ||
         known.zones.contains(place.zone);
}

std::optional<std::string> pointUnder(const WorldChart& chart, const Known& known, const View& view,
                                      glm::vec2 pixel, float reach) {
  const auto away = [&](glm::vec2 at) { return glm::distance(view.toScreen(at), pixel); };
  Nearest nearest{.id = {}, .distance = reach};
  for (const Point& point : pointsAt(chart, known, view.level())) {
    nearest.offer(point.id, away(point.at));
  }
  if (view.level() != Level::Island) {
    return nearest.id;
  }
  Nearest small{.id = {}, .distance = std::min(nearest.distance, reach * SmallPointReach)};
  for (const Place& place : chart.places) {
    if (chart.zone(place.zone)->mainPlace != place.id && showsPlace(known, place)) {
      small.offer(place.id, away(place.at));
    }
  }
  return small.id ? small.id : nearest.id;
}

Compass compassOf(std::span<const glm::vec2> path) {
  if (path.size() < 2) {
    return Compass::East;
  }
  const glm::vec2 way = path[std::min(LeavingPoints, path.size() - 1)] - path.front();
  const float eighths = std::atan2(way.y, way.x) * 4.0F / std::numbers::pi_v<float>;
  return static_cast<Compass>((std::lround(eighths) + 8) % 8);
}

std::vector<Service> servicesIn(const WorldChart& chart, const Known& known,
                                std::string_view zone) {
  std::vector<Service> services;
  for (const Place& place : chart.places) {
    if (place.zone == zone && known.places.contains(place.id)) {
      services.insert(services.end(), place.services.begin(), place.services.end());
    }
  }
  std::ranges::sort(services);
  const auto repeated = std::ranges::unique(services);
  services.erase(repeated.begin(), repeated.end());
  return services;
}

} // namespace dwe::game::world_chart
