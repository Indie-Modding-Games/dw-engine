#include <WorldChartBrowser.hpp>
#include <WorldChartPoints.hpp>

#include <algorithm>
#include <cmath>
#include <span>

namespace dwe::game::world_chart {

namespace {

// Zooms over the home scale: into a zone and to the player at least, and to a chosen place.
constexpr float ZoneZoom = 2.3F;
constexpr float FoundZoom = 2.8F;
constexpr float PlaceZoom = 3.0F;
constexpr float RouteZoom = 3.2F;
constexpr float DeepestZone = 0.8F;
// The room left around a route, in units.
constexpr glm::vec2 RouteBefore{3.0F, 4.0F};
constexpr glm::vec2 RouteAfter{3.0F, 2.0F};

// The player's mark stands over his spot: this wide and tall it can be pressed.
constexpr float MarkHalfWidth = 30.0F;
constexpr float MarkHeight = 84.0F;
constexpr float MarkFoot = 8.0F;
constexpr float SurePoint = 12.0F;

// The part of the screen the pointed place stays in, and how much further the view goes.
constexpr glm::vec2 SafeFrom{0.05F, 0.1F};
constexpr glm::vec2 SafeTo{0.95F, 0.9F};
constexpr float SafeWithCard = 560.0F;
constexpr float SafeOverSheet = 0.5F;
constexpr float KeepOvershoot = 1.6F;
constexpr float KeepSeconds = 0.32F;

Box boxOf(std::span<const glm::vec2> path) {
  Box box{.min = path.front(), .max = path.front()};
  for (const glm::vec2 point : path) {
    box.min = glm::min(box.min, point);
    box.max = glm::max(box.max, point);
  }
  return box;
}

// The player's own point of a level.
std::string ownPoint(const Visit& visit, Level level) {
  switch (level) {
  case Level::World:
    return visit.hereLand();
  case Level::Island:
    return visit.known.hereZone;
  case Level::Zone:
    return visit.known.here;
  }
  return {};
}

} // namespace

Browser::Browser(const Visit& visit, const Frame& frame) : visit_{&visit}, camera_{frame} {}

std::string Browser::under(glm::vec2 pixel, float reach) const {
  const auto found = pointUnder(*visit_->chart, visit_->known, view(), pixel, reach);
  const float unit = view().frame.screen().unit;
  const glm::vec2 mark = view().toScreen(visit_->here) - pixel;
  const bool onMark =
      std::abs(mark.x) < MarkHalfWidth * unit && mark.y > -MarkFoot && mark.y < MarkHeight * unit;
  const bool sure =
      found && pointUnder(*visit_->chart, visit_->known, view(), pixel, SurePoint * unit);
  return onMark && !sure ? ownPoint(*visit_, view().level()) : found.value_or(std::string{});
}

void Browser::point(std::optional<glm::vec2> pixel, float reach) {
  selection_.zoneUnder.clear();
  if (!pixel) {
    if (!selection_.byKeys) {
      selection_.pointed.clear();
    }
    return;
  }
  selection_.byKeys = false;
  selection_.pointed = under(*pixel, reach);
  if (selection_.pointed.empty() && view().level() == Level::Island) {
    const Zone* zone = visit_->chart->zoneAt(view().toChart(*pixel));
    selection_.zoneUnder = zone != nullptr ? zone->id : std::string{};
  }
}

void Browser::choose(std::string_view id) {
  selection_.chosen = id;
  selection_.shown.reset();
}

void Browser::enter(std::string_view id) {
  if (visit_->chart->land(id) != nullptr) {
    choose({});
    goToLand(id);
    selection_.pointed = selection_.byKeys ? visit_->known.hereZone : std::string{};
    return;
  }
  if (const Zone* zone = visit_->chart->zone(id)) {
    choose({});
    const Frame& frame = view().frame;
    camera_.fit(world_chart::boxOf(*zone), frame.homeScale() * ZoneZoom,
                frame.mostScale() * DeepestZone, false);
    const std::string& inside =
        zone->id == visit_->known.hereZone ? visit_->known.here : zone->mainPlace;
    selection_.pointed = selection_.byKeys ? inside : std::string{};
    return;
  }
  if (const Place* place = visit_->chart->place(id)) {
    choose(id);
    camera_.focus(place->at, std::max(view().scale, view().frame.homeScale() * PlaceZoom), true);
  }
}

void Browser::enterLevel(Level level) {
  const Zone* chosen = visit_->chart->zone(selection_.chosen);
  std::string zone = view().level() == Level::Zone ? zoneInView() : visit_->known.hereZone;
  if (chosen != nullptr) {
    zone = chosen->id;
  }
  choose({});
  if (level == Level::World) {
    const Frame& frame = view().frame;
    camera_.flyTo(visit_->chart->bounds().centre(), frame.leastScale());
  } else if (level == Level::Island) {
    goToLand(visit_->hereLand());
  } else if (!zone.empty()) {
    enter(zone);
  }
}

bool Browser::back() {
  if (!selection_.chosen.empty() || selection_.shown) {
    choose({});
    return true;
  }
  if (view().level() != Level::Zone) {
    return false;
  }
  const Place* place = visit_->chart->place(selection_.pointed);
  const std::string zone = place != nullptr ? place->zone : zoneInView();
  selection_.pointed = selection_.byKeys ? zone : std::string{};
  goToLand(visit_->hereLand());
  return true;
}

void Browser::goHome() {
  choose({});
  const bool world = view().level() == Level::World;
  if (world) {
    goToLand(visit_->hereLand());
  } else {
    camera_.focus(visit_->here, std::max(view().scale, view().frame.homeScale() * HomeZoom), false);
  }
  const std::string& mine = world ? visit_->known.hereZone : visit_->known.here;
  selection_.pointed = selection_.byKeys ? mine : std::string{};
}

void Browser::step(glm::vec2 direction) {
  selection_.byKeys = true;
  selection_.zoneUnder.clear();
  selection_.shown.reset();
  const auto points = pointsAt(*visit_->chart, visit_->known, view().level());
  const auto listed = [&](const std::string& id) {
    return std::ranges::find(points, id, &Point::id) != points.end();
  };
  const std::string& from = listed(selection_.pointed) ? selection_.pointed : selection_.chosen;
  if (!listed(from)) {
    selection_.pointed = ownPoint(*visit_, view().level());
  } else {
    const Point* next = pointTowards(points, from, direction);
    selection_.pointed = next != nullptr ? next->id : std::string{from};
  }
  if (!selection_.chosen.empty()) {
    selection_.chosen = selection_.pointed;
  }
  if (const auto at = std::ranges::find(points, selection_.pointed, &Point::id);
      at != points.end()) {
    keepInView(at->at);
  }
}

void Browser::find(std::string_view id) {
  choose(id);
  if (const Place* place = visit_->chart->place(id)) {
    camera_.focus(place->at, std::max(view().scale, view().frame.homeScale() * FoundZoom), true);
    return;
  }
  selection_.pointed.clear();
  if (view().level() != Level::Island) {
    goToLand(visit_->hereLand());
  }
}

void Browser::showWay(const Route& route) {
  if (route.path.empty()) {
    return;
  }
  selection_.shown = route;
  Box box = boxOf(route.path);
  box.min -= RouteBefore;
  box.max += RouteAfter;
  const float home = view().frame.homeScale();
  camera_.fit(box, home, home * RouteZoom, !selection_.chosen.empty());
}

std::string Browser::zoneInView() const {
  const bool chosen = !selection_.chosen.empty();
  const std::string& held = chosen || !selection_.byKeys ? selection_.chosen : selection_.pointed;
  if (const auto* place = visit_->chart->place(held); place != nullptr) {
    return place->zone;
  }
  const Place* nearest = nullptr;
  float least = 0.0F;
  const float scale = view().scale;
  const glm::vec2 card =
      selection_.chosen.empty() ? glm::vec2{0.0F} : view().frame.cardShift(scale);
  const glm::vec2 middle = view().centre - card;
  for (const Place& place : visit_->chart->places) {
    const float away = glm::distance(place.at, middle);
    if (nearest == nullptr || away < least) {
      nearest = &place;
      least = away;
    }
  }
  return nearest != nullptr ? nearest->zone : std::string{};
}

// A land bigger than the screen, on an upright phone, opens where the player is.
void Browser::goToLand(std::string_view id) {
  const Land* land = visit_->chart->land(id);
  if (land == nullptr) {
    return;
  }
  const Frame& frame = view().frame;
  if (land->id != visit_->hereLand()) {
    camera_.fit(land->box, frame.leastScale(), frame.homeScale(), false);
    return;
  }
  glm::vec2 centre = land->box.centre();
  if (frame.screen().size.x / frame.homeScale() < land->box.size().x) {
    centre.x = visit_->here.x;
  }
  camera_.flyTo(centre, frame.homeScale());
}

void Browser::keepInView(glm::vec2 point) {
  const Screen& screen = view().frame.screen();
  glm::vec2 most = screen.size * SafeTo;
  if (!selection_.chosen.empty()) {
    if (screen.compact) {
      most.y = screen.size.y * SafeOverSheet;
    } else {
      most.x = screen.size.x - (SafeWithCard * screen.unit);
    }
  }
  const glm::vec2 pixel = view().toScreen(point);
  const glm::vec2 beyond = pixel - glm::clamp(pixel, screen.size * SafeFrom, most);
  if (beyond != glm::vec2{0.0F}) {
    camera_.flyTo(view().centre + (beyond * KeepOvershoot / view().scale), view().scale,
                  KeepSeconds);
  }
}

} // namespace dwe::game::world_chart
