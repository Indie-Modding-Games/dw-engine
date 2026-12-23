#include "world_map/WorldMapSpots.hpp"

#include <utility>

namespace dwe::app {

using game::world_chart::Level;
using game::world_chart::Visit;

namespace {

constexpr float CrowdGap = 44.0F;
constexpr float SkinFrame = 18.0F;

} // namespace

glm::vec2 worldMapSpot(const WorldMapScene& scene) {
  const Visit& visit = scene.tour.visit();
  const auto* land = scene.tour.browser().view().level() == Level::World
                         ? visit.chart->land(visit.hereLand())
                         : nullptr;
  return land != nullptr ? land->at : visit.here;
}

std::string worldMapHereId(const WorldMapScene& scene) {
  const Visit& visit = scene.tour.visit();
  switch (scene.tour.browser().view().level()) {
  case Level::World:
    return visit.hereLand();
  case Level::Island:
    return visit.known.hereZone;
  case Level::Zone:
    return visit.known.here;
  }
  std::unreachable();
}

std::optional<glm::vec2> worldMapSpotOf(const WorldMapScene& scene, std::string_view id) {
  const auto& chart = *scene.tour.visit().chart;
  const Level level = scene.tour.browser().view().level();
  if (const auto* place = chart.place(id); place != nullptr && level != Level::World) {
    return place->at;
  }
  if (const auto* zone = chart.zone(id); zone != nullptr && level == Level::Island) {
    return zone->at;
  }
  const auto* land = level == Level::World ? chart.land(id) : nullptr;
  return land != nullptr ? std::optional{land->at} : std::nullopt;
}

glm::vec2 worldMapPixel(const WorldMapScene& scene, glm::vec2 at) {
  return at * scene.tour.browser().view().scale;
}

game::world_chart::Box worldMapSight(const WorldMapScene& scene) {
  const auto& view = scene.tour.browser().view();
  const glm::vec2 corner = view.toScreen(glm::vec2{0.0F});
  const glm::vec2 frame{SkinFrame * view.frame.screen().unit};
  return {.min = frame - corner, .max = view.frame.screen().size - frame - corner};
}

std::vector<game::world_chart::Box> worldMapCovers(const WorldMapScene& scene) {
  const glm::vec2 corner = scene.tour.browser().view().toScreen(glm::vec2{0.0F});
  auto covers = scene.plateRoom.panels;
  for (auto& cover : covers) {
    cover = {.min = cover.min - corner, .max = cover.max - corner};
  }
  return covers;
}

glm::vec2 worldMapPixel(const WorldMapScene& scene, const WorldMapFriends::Spot& spot) {
  // One to each side in turn.
  const auto step = static_cast<float>((spot.crowd + 1) / 2);
  const float side = spot.crowd % 2 == 0 ? -step : step;
  const float unit = scene.tour.browser().view().frame.screen().unit;
  return worldMapPixel(scene, spot.at) + glm::vec2{side * CrowdGap * unit, 0.0F};
}

} // namespace dwe::app
