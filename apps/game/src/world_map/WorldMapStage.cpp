#include "world_map/WorldMapStage.hpp"

#include <InputKeys.hpp>

#include <algorithm>
#include <utility>
#include <variant>

namespace dwe::app {

using game::world_chart::Known;
using game::world_chart::MapSpot;
using game::world_chart::RoadKind;
using game::world_chart::Screen;
using game::world_chart::WorldChart;

namespace {

// How fast the pad's stick moves the map, in pixels of a 1920 x 1080 screen per second.
constexpr float PushSpeed = 1100.0F;

Screen screenOf(glm::vec2 size) {
  constexpr glm::vec2 Common{1920.0F, 1080.0F};
  constexpr glm::vec2 Phone{480.0F, 760.0F};
  const bool compact = size.x < size.y;
  const glm::vec2 parts = size / (compact ? Phone : Common);
  return {
      .size = size, .unit = std::clamp(std::min(parts.x, parts.y), 0.5F, 2.0F), .compact = compact};
}

// The bird's roads all leave from its city.
std::string birdPlace(const WorldChart& chart) {
  const auto road = std::ranges::find(chart.roads, RoadKind::Bird, &game::world_chart::Road::kind);
  return road != chart.roads.end() ? road->from : std::string{};
}

std::string_view mapToStandOn(const WorldChart& chart, const WorldMapArrival& arrival) {
  const auto known = [&](std::string_view map) { return chart.spotOf(map) != nullptr; };
  const auto door = std::ranges::find_if(arrival.doors, known);
  return known(arrival.mapId) || door == arrival.doors.end() ? arrival.mapId
                                                             : std::string_view{*door};
}

// The keys the search box answers to; the letters come as text (WorldMapTour::write).
void pressSearchKey(platform::KeyCode key, WorldMapTour& tour) {
  WorldMapSearch& search = tour.search();
  if (key == input::keys::Backspace) {
    search.erase();
  } else if (key == input::keys::Escape || key == input::keys::SystemBack) {
    search.close();
  } else if (key == input::keys::Return) {
    tour.find(search.picked());
  } else if (key == input::keys::Up) {
    search.step(-1);
  } else if (key == input::keys::Down) {
    search.step(1);
  }
}

} // namespace

bool WorldMapStage::open(WorldMapArrival arrival) {
  close();
  if (!atlas_.open(arrival.plays)) {
    return false;
  }
  const WorldChart& chart = atlas_.chart();
  const std::string_view hereMap = mapToStandOn(chart, arrival);
  const MapSpot* here = chart.spotOf(hereMap);
  const glm::vec2 at = here != nullptr ? here->at : chart.bounds().centre();
  opening_ = std::make_unique<Opening>(
      game::world_chart::Visit{.chart = &chart,
                               .roads = &atlas_.roads(),
                               .known = atlas_.roads().known(arrival.visited, hereMap),
                               .here = at,
                               .birdFrom = arrival.birdFlies ? birdPlace(chart) : std::string{}},
      screen_, notes_);
  opening_->traveller.partner = std::move(arrival.partner);
  friends_.unpick();
  friends_.place(chart, at);
  show_.open(opening_->visit);
  return true;
}

void WorldMapStage::close() {
  show_.close();
  opening_.reset();
}

void WorldMapStage::setFriends(std::vector<WorldMapPlayer> players) {
  friends_.set(std::move(players));
  if (opening_ != nullptr) {
    friends_.place(*opening_->visit.chart, opening_->visit.here);
  }
}

void WorldMapStage::showFriend(std::optional<std::size_t> row) {
  if (opening_ == nullptr) {
    return;
  }
  friends_.pick(row);
  if (const auto picked = friends_.picked()) {
    opening_->tour.browser().find(friends_.spot(*picked)->place);
  }
}

void WorldMapStage::use(WorldMapTool tool) {
  if (opening_ == nullptr) {
    return;
  }
  if (tool == WorldMapTool::Friend) {
    showFriend(std::nullopt);
    return;
  }
  if (tool == WorldMapTool::Home) {
    opening_->traveller.seconds = 0.0F;
  }
  opening_->tour.use(tool);
}

WorldMapAnswer WorldMapStage::press(std::string_view action) {
  if (action == "menu" || (opening_ == nullptr && action == "cancel")) {
    return WorldMapAnswer::Leave;
  }
  if (opening_ == nullptr) {
    return WorldMapAnswer::Stay;
  }
  const auto picked = friends_.picked();
  if (action == "confirm" && picked && friends_.players()[*picked].canGo &&
      opening_->tour.browser().selection().chosen == friends_.spot(*picked)->place) {
    return WorldMapAnswer::GoToFriend;
  }
  friends_.unpick();
  return opening_->tour.press(action) ? WorldMapAnswer::Stay : WorldMapAnswer::Leave;
}

bool WorldMapStage::handle(const platform::Event& event) {
  if (opening_ == nullptr) {
    return false;
  }
  const auto* key = std::get_if<platform::KeyChanged>(&event);
  if (key == nullptr) {
    opening_->pointer.handle(event, opening_->tour,
                             [this](glm::vec2 pixel) { return show_.onMap(pixel); });
    return false;
  }
  if (!opening_->tour.panels().search.isOpen()) {
    return false;
  }
  if (key->down) {
    pressSearchKey(key->key, opening_->tour);
  }
  return true;
}

void WorldMapStage::touch(const input::touch::FingerEvent& finger, glm::vec2 window) {
  if (opening_ != nullptr) {
    opening_->pointer.touch(finger, window, opening_->tour);
  }
}

void WorldMapStage::update(const WorldMapMoment& moment) {
  const Screen screen = screenOf(moment.screen);
  if (opening_ == nullptr) {
    screen_ = screen;
    atlas_.prepare();
    show_.prepare(moment.renderer, atlas_.pictures());
    return;
  }
  auto& camera = opening_->tour.browser().camera();
  if (screen.size != screen_.size) {
    const bool turned = std::exchange(screen_, screen).compact != screen.compact;
    camera.resize(screen);
    if (turned) {
      opening_->tour.browser().enterLevel(game::world_chart::Level::Island);
    }
  }
  opening_->traveller.seconds += moment.seconds;
  opening_->pointer.update(moment.seconds, opening_->tour);
  if (moment.push != glm::vec2{0.0F}) {
    camera.pan(moment.push * (PushSpeed * screen.unit * moment.seconds));
  }
  camera.update(moment.seconds);
  show_.listen(opening_->tour);
  show_.update(moment, opening_->tour, friends_, opening_->traveller);
}

} // namespace dwe::app
