#pragma once

#include <WorldChart.hpp>
#include <WorldChartRoads.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::game::world_chart {

// What the map knows when it opens: the chart, its roads and where the player is. The chart and the
// roads must outlive it.
struct Visit {
  const WorldChart* chart = nullptr;
  const RoadNetwork* roads = nullptr;
  Known known;
  // The spot of the player's map.
  glm::vec2 here{0.0F};
  // The place the bird would take him from; empty when it does not fly for him.
  std::string birdFrom;

  // The land the player is on; empty when the chart has none.
  [[nodiscard]] std::string hereLand() const;
  [[nodiscard]] std::optional<Route> routeTo(std::string_view place) const {
    return roads->route(known, place, birdFrom);
  }
};

enum class GoalChange : std::uint8_t {
  Set,
  Cleared,
  AlreadyHere,
  NoWay,
};

// Where the player wants to go and the way there, which stays when the map closes.
class Plan {
public:
  // A zone's goal is its place with the shortest way. Choosing the goal again takes it off.
  GoalChange choose(const Visit& visit, std::string_view id);
  // The way again from where the player is now; it is over once he arrives.
  void refresh(const Visit& visit);
  void clear();

  [[nodiscard]] const std::string& goal() const { return goal_; }
  [[nodiscard]] const std::optional<Route>& route() const { return route_; }
  // Whether the goal is this place, or lies in this zone.
  [[nodiscard]] bool leadsTo(const WorldChart& chart, std::string_view id) const;

private:
  std::string goal_;
  std::optional<Route> route_;
};

} // namespace dwe::game::world_chart
