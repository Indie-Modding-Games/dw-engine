#pragma once

#include <WorldChart.hpp>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::world_chart {

using Names = std::set<std::string, std::less<>>;

// A step along a road from one of its ends.
struct RoadStep {
  std::size_t road = 0;
  std::string to;
  // Whether it goes from the road's second place to its first.
  bool back = false;
};

// What the player knows of the map: the places with a map he has been to, the one he is in, and
// where he can walk to straight from there.
struct Known {
  Names places;
  Names zones;
  std::string here;
  std::string hereZone;
  Names nextPlaces;
  Names nextZones;
};

struct Route {
  std::vector<RoadStep> steps;
  std::vector<glm::vec2> path;
  float length = 0.0F;

  // The ways other than on foot it takes, each once, in order.
  [[nodiscard]] std::vector<RoadKind> transports(const WorldChart& chart) const;
};

// The roads of a chart from each place. The chart must outlive it.
class RoadNetwork {
public:
  explicit RoadNetwork(const WorldChart& chart);

  [[nodiscard]] std::span<const RoadStep> from(std::string_view place) const;

  [[nodiscard]] Known known(const std::set<std::string, std::less<>>& visitedMaps,
                            std::string_view hereMap) const;

  // The shortest way from where the player is over places he knows; the last one may be new. The
  // bird is taken only from `birdFrom` to a place he knows, and nobody can tell the way through a
  // maze. Nothing when he knows no way.
  [[nodiscard]] std::optional<Route> route(const Known& known, std::string_view to,
                                           std::string_view birdFrom) const;
  // The place of a zone with the shortest way there.
  [[nodiscard]] std::optional<std::string> nearestIn(const Known& known, std::string_view zone,
                                                     std::string_view birdFrom) const;

private:
  struct Search;
  void addNext(Known& known) const;
  [[nodiscard]] Search search(const Known& known, std::string_view to,
                              std::string_view birdFrom) const;

  const WorldChart* chart_;
  std::vector<float> lengths_;
  std::map<std::string, std::vector<RoadStep>, std::less<>> steps_;
};

[[nodiscard]] float lengthOf(const std::vector<glm::vec2>& path);

} // namespace dwe::game::world_chart
