#include "LabelGround.hpp"

#include <WorldChartPoints.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::game::world_chart {

namespace {

// Sizes in pixels of a 1920 x 1080 screen.
constexpr float StopPoint = 9.0F;
constexpr float BigPoint = 14.0F;
// The badges of a place's services, over it.
constexpr float BadgeHalf = 17.0F;
constexpr float BadgeTop = 50.0F;
constexpr std::size_t MostBadges = 5;

// A road is looked at every so many pixels, and each of those under a name costs this much.
constexpr float RoadLook = 10.0F;
constexpr float RoadPrice = 0.4F;
constexpr float StopPrice = 8.0F;
constexpr float CutPrice = 60.0F;

Box square(glm::vec2 middle, float half) {
  return {.min = middle - half, .max = middle + half};
}

} // namespace

LabelGround::LabelGround(const LabelScene& scene)
    : solid_{scene.kept}, sight_{scene.sight}, panels_{scene.panels} {
  const float scale = scene.view.scale;
  const float unit = scene.view.frame.screen().unit;
  for (const Place& place : scene.chart.places) {
    if (showsPlace(scene.known, place)) {
      addPlace(scene, place);
    }
  }
  const Names& been = scene.known.places;
  for (const Road& road : scene.chart.roads) {
    if (road.kind != RoadKind::Bird && (been.contains(road.from) || been.contains(road.to))) {
      addRoad(road, scale, RoadLook * unit);
    }
  }
  if (scene.view.level() == Level::Island) {
    for (const Zone& zone : scene.chart.zones) {
      solid_.push_back(square(zone.at * scale, BigPoint * unit));
    }
  }
}

void LabelGround::addPlace(const LabelScene& scene, const Place& place) {
  const bool island = scene.view.level() == Level::Island;
  const float unit = scene.view.frame.screen().unit;
  const glm::vec2 at = place.at * scene.view.scale;
  if (island && scene.chart.zone(place.zone)->mainPlace != place.id) {
    stops_.push_back(square(at, StopPoint * unit));
    return;
  }
  solid_.push_back(square(at, BigPoint * unit));
  const bool visited = scene.known.places.contains(place.id);
  const std::size_t badges =
      visited && place.id != scene.known.here ? std::min(place.services.size(), MostBadges) : 0;
  if (!island && badges > 0) {
    const float half = ((BadgeHalf * static_cast<float>(badges)) + 2.0F) * unit;
    solid_.push_back(
        {.min = at - glm::vec2{half, BadgeTop * unit}, .max = at + glm::vec2{half, 0}});
  }
}

void LabelGround::addRoad(const Road& road, float scale, float step) {
  for (std::size_t i = 1; i < road.path.size(); ++i) {
    const glm::vec2 from = road.path[i - 1] * scale;
    const glm::vec2 to = road.path[i] * scale;
    const int parts = std::max(1, static_cast<int>(std::ceil(glm::distance(from, to) / step)));
    for (int part = 0; part < parts; ++part) {
      roads_.push_back(glm::mix(from, to, static_cast<float>(part) / static_cast<float>(parts)));
    }
  }
}

std::optional<float> LabelGround::price(const Box& box, bool overStops) const {
  const auto under = [&](const Box& other) { return box.overlaps(other); };
  if (std::ranges::any_of(solid_, under)) {
    return std::nullopt;
  }
  const auto stops = std::ranges::count_if(stops_, under);
  if (stops > 0 && !overStops) {
    return std::nullopt;
  }
  const auto road = std::ranges::count_if(roads_, [&](glm::vec2 at) { return box.contains(at); });
  return (StopPrice * static_cast<float>(stops)) + (RoadPrice * static_cast<float>(road)) +
         (cut(box) ? CutPrice : 0.0F);
}

bool LabelGround::cut(const Box& box) const {
  return (sight_ && !(sight_->contains(box.min) && sight_->contains(box.max))) ||
         std::ranges::any_of(panels_, [&](const Box& panel) { return box.overlaps(panel); });
}

} // namespace dwe::game::world_chart
