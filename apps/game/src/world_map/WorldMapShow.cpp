#include "world_map/WorldMapShow.hpp"

#include <algorithm>
#include <ranges>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "world_map.hpp"
#include "world_map/WorldMapScene.hpp"

namespace dwe::app {

using game::world_chart::Box;
using screens::ScreenSettings;

namespace {

constexpr std::string_view ContentRevision = "world_map.revision";
constexpr std::string_view MarksRevision = "world_map.view_revision";
// Of the screen's short side.
constexpr float EdgeStrip = 0.05F;

std::string reportOf(const ui::Ui& ui, std::string_view name) {
  const ui::UiValue value = ui.reported(name);
  const auto* text = std::get_if<std::string>(&value);
  return text != nullptr ? *text : std::string{};
}

// A hidden element keeps the box of its last layout, which counts for nothing here.
std::optional<Box> drawnBox(const ui::Ui& ui, std::string_view element) {
  if (!ui.elementShown(WorldMapDocument, element)) {
    return std::nullopt;
  }
  const auto rect = ui.elementDrawnRect(WorldMapDocument, element);
  if (!rect || rect->left >= rect->right) {
    return std::nullopt;
  }
  return Box{.min = {rect->left, rect->top}, .max = {rect->right, rect->bottom}};
}

// What the document has over the map (world_map.panels).
std::vector<Box> panelsOf(const ui::Ui& ui) {
  const std::string names = reportOf(ui, "world_map.panels");
  std::vector<Box> panels;
  for (const auto name : std::views::split(names, ' ')) {
    if (const auto panel = drawnBox(ui, std::string_view{name})) {
      panels.push_back(*panel);
    }
  }
  return panels;
}

// The strip between a panel and the edge of the screen is the panel's.
Box grownToEdges(Box panel, glm::vec2 screen) {
  const float strip = EdgeStrip * std::min(screen.x, screen.y);
  for (const int axis : {0, 1}) {
    if (panel.min[axis] < strip) {
      panel.min[axis] = 0.0F;
    }
    if (panel.max[axis] > screen[axis] - strip) {
      panel.max[axis] = screen[axis];
    }
  }
  return panel;
}

// What is free for the plates; they keep their last size while they are hidden.
WorldMapPlateRoom plateRoomOf(const ui::Ui& ui, const WorldMapMoment& moment,
                              const WorldMapPlateRoom& last) {
  const auto own = drawnBox(ui, "me-plate");
  const auto told = drawnBox(ui, "plate");
  WorldMapPlateRoom room{.size = own ? own->size() : last.size,
                         .toldSize = told ? told->size() : last.toldSize,
                         .panels = panelsOf(ui)};
  for (Box& panel : room.panels) {
    panel.min.y -= moment.top;
    panel.max.y -= moment.top;
    panel = grownToEdges(panel, moment.screen);
  }
  return room;
}

} // namespace

void WorldMapShow::open(const game::world_chart::Visit& visit) {
  screens::publish(*ui_, worldMapNamesToMeasure(visit), ContentRevision);
  canvas_.open();
  names_.clear();
  seconds_ = 0.0F;
}

void WorldMapShow::listen(WorldMapTour& tour) {
  if (const auto skin = worldMapSkinOf(reportOf(*ui_, "world_map.look"))) {
    skin_ = *skin;
  }
  std::string names = reportOf(*ui_, "world_map.names");
  if (names != names_) {
    names_ = std::move(names);
    writing_ = worldMapWritingOf(names_, tour.visit());
    tour.search().setNames(writing_.entries);
  }
}

bool WorldMapShow::onMap(glm::vec2 pixel) const {
  return std::ranges::none_of(panelsOf(*ui_),
                              [&](const Box& panel) { return panel.contains(pixel); });
}

void WorldMapShow::compose(const WorldMapMoment& moment, const WorldMapTour& tour) {
  canvas_.compose(moment.renderer, {.visit = tour.visit(),
                                    .view = tour.browser().view(),
                                    .selection = tour.browser().selection(),
                                    .plan = tour.notes().plan,
                                    .filters = tour.notes().filters,
                                    .look = skin_.look,
                                    .seconds = seconds_,
                                    .frameSeconds = moment.seconds});
}

void WorldMapShow::update(const WorldMapMoment& moment, const WorldMapTour& tour,
                          const WorldMapFriends& friends, const Traveller& traveller) {
  seconds_ += moment.seconds;
  compose(moment, tour);
  plateRoom_ = plateRoomOf(*ui_, moment, plateRoom_);
  const WorldMapScene scene{.tour = tour,
                            .friends = friends,
                            .writing = writing_,
                            .textSize = skin_.textSize,
                            .partner = traveller.partner,
                            .seconds = traveller.seconds,
                            .plateRoom = plateRoom_};
  ScreenSettings content = worldMapPanels(scene);
  content.append_range(worldMapCard(scene));
  screens::publish(*ui_, content, ContentRevision);
  screens::publish(*ui_, marks_.settings(scene), MarksRevision);
  const glm::vec2 corner = tour.browser().view().toScreen(glm::vec2{0.0F});
  ui_->setSetting("world_map.top", static_cast<double>(moment.top));
  ui_->setSetting("world_map.pan_x", static_cast<double>(corner.x));
  ui_->setSetting("world_map.pan_y", static_cast<double>(corner.y));
}

} // namespace dwe::app
