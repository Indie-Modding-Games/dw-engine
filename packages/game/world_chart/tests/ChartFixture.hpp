#pragma once

#include <CoreError.hpp>
#include <WorldChart.hpp>
#include <WorldChartFile.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

namespace dwe::game::world_chart::testing {

template <typename T>
std::string errorOf(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

// Three zones in a row on a 100 x 50 land: the village (two places), the wood (two places) and the
// peak, with a road between each, a maze from the wood's end to the peak and a bird to the peak.
inline constexpr std::string_view SmallChart = R"(
lands:
  - {id: isle, name: t.isle, at: [50, 25], box: [0, 0, 100, 50]}
pictures:
  - {image: map/isle, box: [0, 0, 100, 50], tiles: {columns: 4, rows: 2, from_scale: 20}}
zones:
  - {id: village, name: 7, main: square, at: [10, 25], outlines: [[[0, 10], [25, 10], [25, 40], [0, 40]]]}
  - {id: wood, name: t.wood, about: t.wood_about, main: glade, at: [50, 25],
     outlines: [[[30, 10], [70, 10], [70, 40], [30, 40]]]}
  - {id: peak, name: 9, main: top, at: [90, 25], outlines: [[[75, 10], [100, 10], [100, 40], [75, 40]]]}
places:
  - {id: square, zone: village, at: [10, 25], name: t.square, services: [shop, toilet, bird]}
  - {id: dock, zone: village, at: [20, 35], name: t.dock, services: [boat]}
  - {id: glade, zone: wood, at: [50, 25], name: t.glade}
  - {id: hollow, zone: wood, at: [60, 35], name: t.hollow, services: [shop], below: glade}
  - {id: top, zone: peak, at: [90, 25], name: t.top}
roads:
  - {from: square, to: dock, kind: walk, path: [[10, 25], [20, 35]]}
  - {from: square, to: glade, kind: walk, path: [[10, 25], [50, 25]]}
  - {from: glade, to: hollow, kind: lift, path: [[50, 25], [60, 35]]}
  - {from: hollow, to: top, kind: maze, path: [[60, 35], [90, 25]]}
  - {from: top, to: glade, kind: fall, path: [[90, 25], [50, 25]]}
  - {from: square, to: top, kind: bird, path: [[10, 25], [90, 25]]}
maps:
  vill01: {place: square, at: [10, 25]}
  vill02: {place: dock, at: [21, 36]}
  wood01: {place: glade, at: [50, 25]}
  wood02: {place: hollow, at: [60, 35]}
  peak01: {place: top, at: [90, 25]}
)";

// What another pack adds: a cave under the hollow with a zone of its own, and a land to the north.
inline constexpr std::string_view CaveLayer = R"(
lands:
  - {id: north, name: t.north, at: [50, -80], box: [0, -120, 100, 80], seaway: [[50, 0], [50, -40]]}
pictures:
  - {image: map/north, box: [-50, -150, 200, 210]}
zones:
  - {id: cave, name: t.cave, main: grotto, at: [62, 45]}
places:
  - {id: grotto, zone: cave, at: [62, 45], name: t.grotto, inside: hollow}
  - {id: hollow, zone: wood, at: [60, 36], name: t.new_hollow}
roads:
  - {from: hollow, to: grotto, kind: mine, path: [[60, 36], [62, 45]]}
maps:
  cave01: {place: grotto, at: [62, 45]}
)";

inline WorldChart chartOf(std::string_view yaml) {
  auto chart = parseWorldChart(yaml, "chart");
  REQUIRE_MESSAGE(chart.has_value(), errorOf(chart));
  return *chart;
}

} // namespace dwe::game::world_chart::testing
