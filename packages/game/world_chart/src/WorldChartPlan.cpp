#include <WorldChartPlan.hpp>

#include <algorithm>

namespace dwe::game::world_chart {

std::string Visit::hereLand() const {
  const auto land = std::ranges::find_if(
      chart->lands, [&](const Land& candidate) { return candidate.box.contains(here); });
  if (land != chart->lands.end()) {
    return land->id;
  }
  return chart->lands.empty() ? std::string{} : chart->lands.front().id;
}

GoalChange Plan::choose(const Visit& visit, std::string_view id) {
  if (leadsTo(*visit.chart, id)) {
    clear();
    return GoalChange::Cleared;
  }
  std::string place{id};
  if (visit.chart->zone(id) != nullptr) {
    const auto nearest = visit.roads->nearestIn(visit.known, id, visit.birdFrom);
    place = nearest.value_or(visit.chart->zone(id)->mainPlace);
  }
  std::optional<Route> route = visit.routeTo(place);
  if (!route) {
    return GoalChange::NoWay;
  }
  if (route->steps.empty()) {
    return GoalChange::AlreadyHere;
  }
  goal_ = std::move(place);
  route_ = std::move(route);
  return GoalChange::Set;
}

void Plan::refresh(const Visit& visit) {
  if (goal_.empty()) {
    return;
  }
  if (goal_ == visit.known.here || visit.chart->place(goal_) == nullptr) {
    clear();
    return;
  }
  route_ = visit.routeTo(goal_);
}

void Plan::clear() {
  goal_.clear();
  route_.reset();
}

bool Plan::leadsTo(const WorldChart& chart, std::string_view id) const {
  return !goal_.empty() && (goal_ == id || chart.place(goal_)->zone == id);
}

} // namespace dwe::game::world_chart
