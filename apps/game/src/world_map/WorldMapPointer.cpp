#include "world_map/WorldMapPointer.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <variant>

namespace dwe::app {

using game::world_chart::Level;
using input::touch::FingerEvent;
using input::touch::FingerPhase;

namespace {

// In pixels of a 1920 x 1080 screen.
constexpr float MouseReach = 34.0F;
constexpr float FingerReach = 46.0F;
constexpr float DragStarts = 6.0F;

constexpr float WheelZoom = 1.23F;
constexpr float ClickZoom = 2.0F;
constexpr float DoubleClickSeconds = 0.35F;
constexpr float LongPressSeconds = 0.55F;
// A pointer still for longer than this before it lets go throws nothing.
constexpr float ThrowSeconds = 0.07F;

} // namespace

float WorldMapPointer::reach(const WorldMapTour& tour) const {
  return (byFinger_ ? FingerReach : MouseReach) * tour.browser().view().frame.screen().unit;
}

void WorldMapPointer::handle(const platform::Event& event, WorldMapTour& tour, const OnMap& onMap) {
  if (pinches_) {
    return;
  }
  if (const auto* moved = std::get_if<platform::MouseMoved>(&event)) {
    move({moved->x, moved->y}, tour, onMap);
    return;
  }
  if (const auto* wheel = std::get_if<platform::MouseWheelMoved>(&event);
      wheel != nullptr && onMap(at_)) {
    tour.browser().camera().zoomAt(std::pow(WheelZoom, wheel->y), at_);
    return;
  }
  const auto* button = std::get_if<platform::MouseButtonChanged>(&event);
  if (button == nullptr || button->button != platform::MouseButton::Left) {
    return;
  }
  if (button->down && onMap(at_)) {
    press_ = Press{.from = at_};
    tour.browser().camera().grab();
  } else if (!button->down) {
    release(tour);
  }
}

void WorldMapPointer::move(glm::vec2 to, WorldMapTour& tour, const OnMap& onMap) {
  const glm::vec2 by = to - at_;
  at_ = to;
  if (!press_) {
    if (!byFinger_) {
      tour.browser().point(onMap(at_) ? std::optional{at_} : std::nullopt, reach(tour));
    }
    return;
  }
  press_->pending += by;
  press_->still = 0.0F;
  press_->drags = press_->drags || glm::distance(at_, press_->from) >=
                                       DragStarts * tour.browser().view().frame.screen().unit;
}

void WorldMapPointer::release(WorldMapTour& tour) {
  if (!press_) {
    return;
  }
  const Press press = *press_;
  press_.reset();
  tour.browser().camera().release(press.drags && press.still < ThrowSeconds);
  if (!press.drags) {
    click(tour);
  }
}

void WorldMapPointer::click(WorldMapTour& tour) {
  game::world_chart::Browser& browser = tour.browser();
  std::string id = browser.under(at_, reach(tour));
  const bool twice = last_ && last_->age < DoubleClickSeconds && last_->id == id;
  last_.reset();
  if (!twice) {
    browser.choose(id);
    last_ = Click{.id = std::move(id)};
    return;
  }
  if (id.empty() && browser.view().level() == Level::Island) {
    const auto* zone = tour.visit().chart->zoneAt(browser.view().toChart(at_));
    id = zone != nullptr ? zone->id : std::string{};
  }
  id.empty() ? browser.camera().zoomAt(ClickZoom, at_) : browser.enter(id);
}

void WorldMapPointer::touch(const FingerEvent& finger, glm::vec2 window, WorldMapTour& tour) {
  byFinger_ = true;
  const glm::vec2 at = finger.at * window;
  const auto known = std::ranges::find(fingers_, finger.id, &Finger::id);
  if (finger.phase == FingerPhase::Down) {
    fingers_.push_back({.id = finger.id, .at = at});
    if (fingers_.size() == 2) {
      pinches_ = true;
      press_.reset();
      tour.browser().camera().release(false);
    }
    return;
  }
  if (known == fingers_.end()) {
    return;
  }
  if (finger.phase != FingerPhase::Move) {
    fingers_.erase(known);
    pinches_ = pinches_ && !fingers_.empty();
    return;
  }
  const Finger before = *known;
  known->at = at;
  if (pinches_ && fingers_.size() == 2) {
    const glm::vec2 other = fingers_[known == fingers_.begin() ? 1 : 0].at;
    const float gap = std::max(glm::distance(before.at, other), 1.0F);
    tour.browser().camera().pinch((before.at + other) * 0.5F, (at + other) * 0.5F,
                                  glm::distance(at, other) / gap);
  }
}

void WorldMapPointer::update(float seconds, WorldMapTour& tour) {
  if (last_) {
    last_->age += seconds;
  }
  if (!press_) {
    return;
  }
  press_->held += seconds;
  press_->still += seconds;
  if (press_->drags && press_->pending != glm::vec2{0.0F}) {
    tour.browser().camera().drag(press_->pending, seconds);
  }
  press_->pending = press_->drags ? glm::vec2{0.0F} : press_->pending;
  if (byFinger_ && !press_->drags && press_->held >= LongPressSeconds) {
    press_.reset();
    tour.browser().camera().release(false);
    if (std::string id = tour.browser().under(at_, reach(tour)); !id.empty()) {
      tour.browser().choose(id);
      tour.use(WorldMapTool::Goal);
    }
  }
}

} // namespace dwe::app
