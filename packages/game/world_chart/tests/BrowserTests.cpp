#include <WorldChartBrowser.hpp>

#include "ChartFixture.hpp"

using namespace dwe::game::world_chart;
using namespace dwe::game::world_chart::testing;

namespace {

struct Tour {
  WorldChart chart = chartOf(SmallChart);
  RoadNetwork roads{chart};
  Visit visit{.chart = &chart,
              .roads = &roads,
              .known = roads.known({"wood01", "wood02"}, "vill01"),
              .here = {10, 25},
              .birdFrom = {}};
  Browser browser{visit, Frame{chart.bounds(), chart.lands.front().box, {}}};

  void settle() {
    for (int frame = 0; frame < 200; ++frame) {
      browser.camera().update(0.016F);
    }
  }
};

} // namespace

TEST_CASE("the keys start on the player's zone and go from point to point") {
  Tour tour;
  tour.browser.step({1, 0});
  CHECK(tour.browser.selection().pointed == "village");
  tour.browser.step({1, 0});
  CHECK(tour.browser.selection().pointed == "wood");
  tour.browser.enter("wood");
  tour.settle();
  CHECK(tour.browser.view().level() == Level::Zone);
  CHECK(tour.browser.selection().pointed == "glade");
  CHECK(tour.browser.zoneInView() == "wood");
  tour.browser.choose("dock");
  CHECK(tour.browser.zoneInView() == "village");
}

TEST_CASE("back closes the card, then leaves the zone, then the map") {
  Tour tour;
  tour.browser.step({1, 0});
  tour.browser.enter("hollow");
  tour.settle();
  CHECK(tour.browser.selection().chosen == "hollow");
  CHECK(tour.browser.back());
  CHECK(tour.browser.selection().chosen.empty());
  CHECK(tour.browser.back());
  tour.settle();
  CHECK(tour.browser.view().level() == Level::Island);
  CHECK(tour.browser.selection().pointed == "wood");
  CHECK_FALSE(tour.browser.back());
}

TEST_CASE(
    "the pointer names a point, else the zone it is over, and the player's mark is his zone") {
  Tour tour;
  const View& view = tour.browser.view();
  tour.browser.point(view.toScreen({50, 25}), 34);
  CHECK(tour.browser.selection().told() == "wood");
  tour.browser.point(view.toScreen({40, 14}), 34);
  CHECK(tour.browser.selection().pointed.empty());
  CHECK(tour.browser.selection().zoneUnder == "wood");
  tour.browser.point(view.toScreen({10, 25}) - glm::vec2{0, 60}, 34);
  CHECK(tour.browser.selection().pointed == "village");
  tour.browser.point(std::nullopt, 34);
  CHECK(tour.browser.selection().pointed.empty());
}

TEST_CASE("the level buttons go to the zone in view, or to the player's") {
  Tour tour;
  tour.browser.enterLevel(Level::Zone);
  tour.settle();
  CHECK(tour.browser.zoneInView() == "village");
  tour.browser.enterLevel(Level::Island);
  tour.settle();
  CHECK(tour.browser.view().level() == Level::Island);
  tour.browser.find("hollow");
  tour.settle();
  CHECK(tour.browser.selection().chosen == "hollow");
  CHECK(tour.browser.view().level() == Level::Zone);
  tour.browser.goHome();
  tour.settle();
  CHECK(tour.browser.view().centre.y == doctest::Approx(25).epsilon(0.05));
}

TEST_CASE("the goal of a zone is its nearest place, and choosing it again takes it off") {
  Tour tour;
  Plan plan;
  CHECK(plan.choose(tour.visit, "wood") == GoalChange::Set);
  CHECK(plan.goal() == "glade");
  CHECK(plan.leadsTo(tour.chart, "wood"));
  CHECK(plan.choose(tour.visit, "wood") == GoalChange::Cleared);
  CHECK(plan.choose(tour.visit, "square") == GoalChange::AlreadyHere);
  CHECK(plan.choose(tour.visit, "peak") == GoalChange::NoWay);
  CHECK(plan.choose(tour.visit, "hollow") == GoalChange::Set);
  tour.visit.known = tour.roads.known({"vill01", "wood02"}, "wood01");
  plan.refresh(tour.visit);
  CHECK(plan.route()->steps.size() == 1);
  tour.visit.known = tour.roads.known({}, "wood02");
  plan.refresh(tour.visit);
  CHECK(plan.goal().empty());
}

TEST_CASE("a way fits on screen beside the card") {
  Tour tour;
  tour.browser.choose("hollow");
  tour.browser.showWay(*tour.visit.routeTo("hollow"));
  tour.settle();
  const Box seen = tour.browser.view().visible();
  CHECK(seen.contains({10, 25}));
  CHECK(seen.contains({60, 35}));
  tour.browser.back();
  CHECK_FALSE(tour.browser.selection().shown);
}
