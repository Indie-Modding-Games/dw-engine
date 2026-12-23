#pragma once

#include <WorldChart.hpp>
#include <WorldChartLabels.hpp>

#include <optional>
#include <vector>

namespace dwe::game::world_chart {

// What lies under the names of the map, in pixels from the chart's origin: the points with their
// badges, the players' marks, the roads and the names already there.
class LabelGround {
public:
  explicit LabelGround(const LabelScene& scene);

  // How much a name in this box would hide, or nothing when it cannot go there. Only a zone's name
  // may cover a stop of a road.
  [[nodiscard]] std::optional<float> price(const Box& box, bool overStops) const;
  void take(const Box& box) { solid_.push_back(box); }

private:
  [[nodiscard]] bool cut(const Box& box) const;
  void addPlace(const LabelScene& scene, const Place& place);
  void addRoad(const Road& road, float scale, float step);

  std::vector<Box> solid_;
  std::vector<Box> stops_;
  std::vector<glm::vec2> roads_;
  std::optional<Box> sight_;
  std::vector<Box> panels_;
};

} // namespace dwe::game::world_chart
