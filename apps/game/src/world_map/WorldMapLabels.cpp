#include "world_map/WorldMapLabels.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "world_map/WorldMapSpots.hpp"

namespace dwe::app {

using game::world_chart::Box;
using game::world_chart::Label;
using game::world_chart::Level;
using game::world_chart::Screen;
using game::world_chart::View;
using game::world_chart::Visit;

namespace {

// In pixels of a 1920 x 1080 screen: half of a player's mark, the air round his plate, the goal's
// flag and the names of the lands.
constexpr float PlayerMarkHalf = 32.0F;
constexpr float PlateAir = 4.0F;
constexpr glm::vec2 Flag{38.0F, 54.0F};
constexpr float LandNameUnder = 38.0F;
constexpr float LandNameSize = 26.0F;

// The names find their places again each time the zoom changes this much.
constexpr float ZoomSteps = 28.0F;

Box markBox(glm::vec2 at, float height, float unit) {
  return {.min = at - (glm::vec2{PlayerMarkHalf, height} * unit),
          .max = at + (glm::vec2{PlayerMarkHalf, 8.0F} * unit)};
}

// What stands on the map and no name may cover.
std::vector<Box> marksOf(const WorldMapScene& scene, const std::optional<glm::vec2>& plate) {
  const Visit& visit = scene.tour.visit();
  const View& view = scene.tour.browser().view();
  const Screen& screen = view.frame.screen();
  std::vector<Box> marks{
      markBox(worldMapPixel(scene, visit.here), WorldMapMarkHeight, screen.unit)};
  if (plate) {
    const glm::vec2 air{PlateAir * screen.unit};
    marks.push_back({.min = *plate - air, .max = *plate + scene.plateRoom.size + air});
  }
  for (std::size_t row = 0; row < scene.friends.players().size(); ++row) {
    if (const auto& spot = scene.friends.spot(row)) {
      marks.push_back(markBox(worldMapPixel(scene, *spot), WorldMapMarkHeight, screen.unit));
    }
  }
  if (const auto* goal = visit.chart->place(scene.tour.notes().plan.goal())) {
    const glm::vec2 at = worldMapPixel(scene, goal->at);
    marks.push_back({.min = at - (glm::vec2{8.0F, Flag.y} * screen.unit),
                     .max = at + (glm::vec2{Flag.x, 6.0F} * screen.unit)});
  }
  return marks;
}

// The names under the other lands of the world.
std::vector<Label> landNames(const WorldMapScene& scene) {
  const View& view = scene.tour.browser().view();
  const Visit& visit = scene.tour.visit();
  std::vector<Label> names;
  if (view.level() != Level::World) {
    return names;
  }
  const float unit = view.frame.screen().unit;
  for (const auto& land : visit.chart->lands) {
    if (land.id != visit.hereLand()) {
      names.push_back({.id = land.id,
                       .zone = true,
                       .at = land.at,
                       .offset = {0.0F, LandNameUnder * unit},
                       .size = LandNameSize * unit * scene.textSize});
    }
  }
  return names;
}

} // namespace

WorldMapLabels::Seen WorldMapLabels::seenOf(const WorldMapScene& scene,
                                            const std::optional<glm::vec2>& plate) const {
  const View& view = scene.tour.browser().view();
  const Visit& visit = scene.tour.visit();
  std::vector<glm::vec2> marks;
  for (std::size_t row = 0; row < scene.friends.players().size(); ++row) {
    if (const auto& spot = scene.friends.spot(row)) {
      marks.push_back(spot->at + glm::vec2{static_cast<float>(spot->crowd)});
    }
  }
  if (const auto* goal = visit.chart->place(scene.tour.notes().plan.goal())) {
    marks.push_back(goal->at);
  }
  const bool still = !scene.tour.browser().camera().moving() || !seen_;
  return {.zoom = static_cast<int>(std::lround(std::log(view.scale) * ZoomSteps)),
          .level = view.level(),
          .screen = view.frame.screen().size,
          .textSize = scene.textSize,
          .texts = scene.writing.texts.size(),
          .plate = plate ? glm::ivec2{glm::round(*plate - worldMapPixel(scene, visit.here))}
                         : glm::ivec2{0},
          .plateSize = plate ? glm::ivec2{glm::round(scene.plateRoom.size)} : glm::ivec2{0},
          .marks = std::move(marks),
          .corner = still ? glm::ivec2{glm::round(view.toScreen(glm::vec2{0.0F}))} : seen_->corner,
          .panels = still ? scene.plateRoom.panels.size() : seen_->panels};
}

const std::vector<Label>& WorldMapLabels::place(const WorldMapScene& scene,
                                                const std::optional<glm::vec2>& plate) {
  Seen seen = seenOf(scene, plate);
  if (seen_ == seen) {
    return labels_;
  }
  seen_ = std::move(seen);
  const View& view = scene.tour.browser().view();
  labels_ = game::world_chart::placeLabels({.chart = *scene.tour.visit().chart,
                                            .known = scene.tour.visit().known,
                                            .view = view,
                                            .textSize = scene.textSize,
                                            .texts = scene.writing.texts,
                                            .kept = marksOf(scene, plate),
                                            .sight = worldMapSight(scene),
                                            .panels = worldMapCovers(scene)});
  labels_.append_range(landNames(scene));
  return labels_;
}

} // namespace dwe::app
