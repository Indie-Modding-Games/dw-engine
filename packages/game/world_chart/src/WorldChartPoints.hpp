#pragma once

#include <WorldChart.hpp>
#include <WorldChartRoads.hpp>
#include <WorldChartView.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::world_chart {

// Something of the map that can be chosen: a land, a zone or a place, by the level.
struct Point {
  std::string id;
  glm::vec2 at{0.0F};
};

// The points of a level: every land, every zone, or the places the map shows.
[[nodiscard]] std::vector<Point> pointsAt(const WorldChart& chart, const Known& known, Level level);

// The point the player means by pushing the stick that way from another; nothing when there is
// none.
[[nodiscard]] const Point* pointTowards(std::span<const Point> points, std::string_view from,
                                        glm::vec2 direction);

// The point under a pixel, `reach` pixels around it. At the island level the places the player
// knows of can be chosen too, a little harder than the zones.
[[nodiscard]] std::optional<std::string> pointUnder(const WorldChart& chart, const Known& known,
                                                    const View& view, glm::vec2 pixel, float reach);

// Whether the map shows a place: visited, next to the player or in a zone he knows.
[[nodiscard]] bool showsPlace(const Known& known, const Place& place);

enum class Compass : std::uint8_t {
  East,
  SouthEast,
  South,
  SouthWest,
  West,
  NorthWest,
  North,
  NorthEast,
};

// The side a road leaves by, from its first points.
[[nodiscard]] Compass compassOf(std::span<const glm::vec2> path);

// The services of the places of a zone the player has been to, in the services' own order.
[[nodiscard]] std::vector<Service> servicesIn(const WorldChart& chart, const Known& known,
                                              std::string_view zone);

} // namespace dwe::game::world_chart
