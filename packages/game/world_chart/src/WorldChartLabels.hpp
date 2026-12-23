#pragma once

#include <WorldChart.hpp>
#include <WorldChartRoads.hpp>
#include <WorldChartView.hpp>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::world_chart {

// A name as the screen writes it: its text and how wide it is, in parts of the letters' size.
struct LabelText {
  std::string text;
  float width = 0.0F;
};

struct LabelScene {
  const WorldChart& chart;
  const Known& known;
  View view;
  // The skin's own size over the common one.
  float textSize = 1.0F;
  // Zones and places by id; one without a text gets no name on the map.
  std::map<std::string, LabelText, std::less<>> texts{};
  // Boxes nothing may cover, in pixels from the chart's origin: the players' marks and the flag.
  std::vector<Box> kept{};
  // The part of the screen where a name shows whole and the panels over it, in the same pixels: a
  // name goes elsewhere only when it has nowhere better.
  std::optional<Box> sight{};
  std::vector<Box> panels{};
};

// A name on the map: its middle is `offset` pixels from its point.
struct Label {
  std::string id;
  bool zone = false;
  glm::vec2 at{0.0F};
  glm::vec2 offset{0.0F};
  float size = 0.0F;
};

// The names that fit at the camera's zoom, the important ones first: none over another, over a
// point or closer to somebody else's point. Without a sight, panning changes nothing in it.
[[nodiscard]] std::vector<Label> placeLabels(const LabelScene& scene);

} // namespace dwe::game::world_chart
