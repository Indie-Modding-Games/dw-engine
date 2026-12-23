#include <WorldChartFilters.hpp>

#include "ChartFixture.hpp"

using namespace dwe::game::world_chart;
using namespace dwe::game::world_chart::testing;

TEST_CASE("filters keep the points with a service the player knows of") {
  const WorldChart chart = chartOf(SmallChart);
  const Known known = RoadNetwork{chart}.known({"wood01"}, "vill01");
  Filters filters;
  CHECK(filters.passes(chart, known, "top"));

  filters.toggle(Service::Shop);
  CHECK(filters.passes(chart, known, "village"));
  CHECK(filters.passes(chart, known, "square"));
  CHECK_FALSE(filters.passes(chart, known, "glade"));
  // The hollow has a shop, but the player has not been there.
  CHECK_FALSE(filters.passes(chart, known, "hollow"));
  CHECK_FALSE(filters.passes(chart, known, "wood"));
  CHECK(filters.passes(chart, known, "isle"));
  CHECK(filters.found(chart, known, "square") == std::vector{Service::Shop});

  filters.toggle(Service::Shop);
  filters.visited = true;
  CHECK(filters.passes(chart, known, "glade"));
  CHECK_FALSE(filters.passes(chart, known, "top"));
  CHECK(placesWith(chart, known, Service::Shop) == 1);
}
