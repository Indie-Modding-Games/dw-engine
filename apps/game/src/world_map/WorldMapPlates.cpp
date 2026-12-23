#include "world_map/WorldMapPlates.hpp"

#include <WorldChartFilters.hpp>
#include <WorldChartPoints.hpp>

#include "world_map/WorldMapPlate.hpp"
#include "world_map/WorldMapScene.hpp"
#include "world_map/WorldMapSpots.hpp"

namespace dwe::app {

using game::world_chart::Box;

namespace {

// In pixels of a 1920 x 1080 screen: how far from its point the plate goes.
constexpr float PlateOver = 26.0F;
constexpr float PlateOverBadges = 54.0F;
constexpr float PlateAside = 16.0F;

bool badged(const WorldMapScene& scene, std::string_view id) {
  const auto& visit = scene.tour.visit();
  return scene.tour.notes().filters.any() || !knownServices(*visit.chart, visit.known, id).empty();
}

std::optional<Box> toldPlate(const WorldMapScene& scene, std::string_view told) {
  const auto at = worldMapSpotOf(scene, told);
  if (!at || told == scene.tour.browser().selection().chosen) {
    return std::nullopt;
  }
  WorldMapPlate plate = worldMapOwnPlate(scene);
  plate.size = scene.plateRoom.toldSize;
  if (told != worldMapHereId(scene)) {
    plate.at = *at;
    plate.over = badged(scene, told) ? PlateOverBadges : PlateOver;
    plate.aside = PlateAside;
  }
  const auto corner = worldMapPlateSpot(scene, plate);
  return corner ? std::optional{Box{.min = *corner, .max = *corner + plate.size}} : std::nullopt;
}

} // namespace

WorldMapPlates worldMapPlates(const WorldMapScene& scene) {
  const std::string told{scene.tour.browser().selection().told()};
  WorldMapPlates plates{.told = toldPlate(scene, told),
                        .own = worldMapPlateSpot(scene, worldMapOwnPlate(scene))};
  if (plates.own && plates.told) {
    const Box own{.min = *plates.own, .max = *plates.own + scene.plateRoom.size};
    if (told == worldMapHereId(scene) || own.overlaps(*plates.told)) {
      plates.own.reset();
    }
  }
  return plates;
}

} // namespace dwe::app
