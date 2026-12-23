#pragma once

#include <WorldChart.hpp>
#include <WorldChartRoads.hpp>

#include <set>
#include <string_view>
#include <vector>

namespace dwe::game::world_chart {

// The services the player knows of in a place or in a zone, in the services' own order.
[[nodiscard]] std::vector<Service> knownServices(const WorldChart& chart, const Known& known,
                                                 std::string_view id);

// What the player looks for: points with one of these services, or the ones he has been to.
struct Filters {
  std::set<Service> services;
  bool visited = false;

  [[nodiscard]] bool any() const { return visited || !services.empty(); }
  // Whether a point is one of those; every one is when nothing is looked for, and lands always are.
  [[nodiscard]] bool passes(const WorldChart& chart, const Known& known, std::string_view id) const;
  // The services of a point to mark: the ones looked for.
  [[nodiscard]] std::vector<Service> found(const WorldChart& chart, const Known& known,
                                           std::string_view id) const;
  void toggle(Service service);
};

// How many of the places the player has been to have a service.
[[nodiscard]] std::size_t placesWith(const WorldChart& chart, const Known& known, Service service);

} // namespace dwe::game::world_chart
