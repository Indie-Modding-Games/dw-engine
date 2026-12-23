#include <WorldChartFill.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "ChartFixture.hpp"

using namespace dwe::game::world_chart;
using namespace dwe::game::world_chart::testing;

namespace {

float areaOf(const std::vector<glm::vec2>& ring) {
  float total = 0.0F;
  for (std::size_t index = 0; index < ring.size(); ++index) {
    const glm::vec2 from = ring[index];
    const glm::vec2 to = ring[(index + 1) % ring.size()];
    total += (from.x * to.y) - (from.y * to.x);
  }
  return std::abs(total) / 2.0F;
}

float areaOfTriangles(const std::vector<glm::vec2>& points) {
  float total = 0.0F;
  for (std::size_t index = 0; index + 2 < points.size(); index += 3) {
    total += areaOf({points[index], points[index + 1], points[index + 2]});
  }
  return total;
}

} // namespace

TEST_CASE("the triangles of a bay fill it exactly, whichever way it turns") {
  Outline bay{{0, 0}, {10, 0}, {10, 10}, {6, 10}, {6, 4}, {4, 4}, {4, 10}, {0, 10}};
  CHECK(areaOfTriangles(trianglesOf(bay)) == doctest::Approx(88));
  std::ranges::reverse(bay);
  CHECK(areaOfTriangles(trianglesOf(bay)) == doctest::Approx(88));
  CHECK(trianglesOf({{0, 0}, {1, 1}}).empty());
}

TEST_CASE("every zone of the real map fills whole") {
  std::ifstream file{std::filesystem::path{DWE_GAME_PACK} / "world_map/chart.yaml"};
  const WorldChart chart = chartOf(std::string{std::istreambuf_iterator<char>{file}, {}});
  for (const Zone& zone : chart.zones) {
    for (const Outline& outline : zone.outlines) {
      CHECK_MESSAGE(areaOfTriangles(trianglesOf(outline)) ==
                        doctest::Approx(areaOf(outline)).epsilon(0.02),
                    zone.id);
    }
  }
}
