#include "world_map/WorldMapPlate.hpp"

#include <WorldChartPoints.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "world_map/WorldMapScene.hpp"
#include "world_map/WorldMapSpots.hpp"

namespace dwe::app {

using game::world_chart::Box;
using game::world_chart::Level;
using game::world_chart::Place;
using game::world_chart::Point;
using game::world_chart::View;
using game::world_chart::Visit;

namespace {

// In pixels of a 1920 x 1080 screen: the player's mark's half width, the air round a
// mark, half of a point and of a road's stop, and what is left free at the edges of the screen.
constexpr float MarkHalf = 30.0F;
constexpr float Air = 8.0F;
constexpr float PointHalf = 13.0F;
constexpr float StopHalf = 8.0F;
constexpr float EdgeMargin = 14.0F;

// How much a stop of a road counts against one of the big points.
constexpr float StopWeight = 0.3F;

Box around(glm::vec2 middle, float half) {
  return {.min = middle - half, .max = middle + half};
}

class PlateRoom {
public:
  PlateRoom(const WorldMapScene& scene, const WorldMapPlate& plate)
      : scene_{scene}, view_{scene.tour.browser().view()}, unit_{view_.frame.screen().unit},
        plate_{plate}, foot_{view_.toScreen(plate.at)} {
    collectPoints();
  }

  // The free spot with the least under it; between two alike, the first one.
  [[nodiscard]] std::optional<glm::vec2> best() const {
    std::optional<glm::vec2> found;
    float least = std::numeric_limits<float>::max();
    for (const glm::vec2 corner : corners()) {
      const Box box{.min = corner, .max = corner + plate_.size};
      if (const float under = pointsUnder(box); free(box) && under < least) {
        least = under;
        found = corner;
      }
    }
    return found;
  }

private:
  void collectPoints() {
    const Visit& visit = scene_.tour.visit();
    for (const Point& point : pointsAt(*visit.chart, visit.known, view_.level())) {
      points_.push_back(around(view_.toScreen(point.at), PointHalf * unit_));
    }
    for (const Place& place : visit.chart->places) {
      if (view_.level() == Level::Island && showsPlace(visit.known, place)) {
        stops_.push_back(around(view_.toScreen(place.at), StopHalf * unit_));
      }
    }
  }

  [[nodiscard]] float pointsUnder(const Box& box) const {
    const auto under = [&](const Box& point) { return point.overlaps(box); };
    return static_cast<float>(std::ranges::count_if(points_, under)) +
           (StopWeight * static_cast<float>(std::ranges::count_if(stops_, under)));
  }

  // Over what it tells of first, then beside it from the middle outwards, and under it.
  [[nodiscard]] std::vector<glm::vec2> corners() const {
    const float air = Air * unit_;
    const float aside = (plate_.aside * unit_) + air;
    const float right = foot_.x + aside;
    const float left = foot_.x - aside - plate_.size.x;
    const float middle = foot_.x - (plate_.size.x * 0.5F);
    const float highest = foot_.y - (plate_.over * unit_) - air - plate_.size.y;
    const float lowest = foot_.y + (PointHalf * unit_) + air;
    std::vector<glm::vec2> spots{{middle, highest}};
    for (const float part : {0.4F, 0.6F, 0.2F, 0.8F, 0.0F, 1.0F}) {
      const float y = std::lerp(highest, lowest, part);
      spots.emplace_back(right, y);
      spots.emplace_back(left, y);
    }
    spots.emplace_back(middle, lowest);
    return spots;
  }

  [[nodiscard]] bool free(const Box& box) const {
    const glm::vec2 margin{EdgeMargin * unit_};
    const Box screen{.min = margin, .max = view_.frame.screen().size - margin};
    return screen.contains(box.min) && screen.contains(box.max) &&
           std::ranges::none_of(scene_.plateRoom.panels,
                                [&](const Box& panel) { return panel.overlaps(box); });
  }

  const WorldMapScene& scene_;
  const View& view_;
  float unit_;
  WorldMapPlate plate_;
  glm::vec2 foot_;
  std::vector<Box> points_;
  std::vector<Box> stops_;
};

} // namespace

WorldMapPlate worldMapOwnPlate(const WorldMapScene& scene) {
  return {.at = worldMapSpot(scene),
          .size = scene.plateRoom.size,
          .over = WorldMapMarkHeight,
          .aside = MarkHalf};
}

std::optional<glm::vec2> worldMapPlateSpot(const WorldMapScene& scene, const WorldMapPlate& plate) {
  const auto corner = PlateRoom{scene, plate}.best();
  const glm::vec2 chart = scene.tour.browser().view().toScreen(glm::vec2{0.0F});
  return corner ? std::optional{*corner - chart} : std::nullopt;
}

} // namespace dwe::app
