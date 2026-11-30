#include <dwe/input/touch/controls/fan_commands.hpp>
#include <dwe/input/touch/controls/touch_controls.hpp>
#include <dwe/input/touch/controls/touch_pad.hpp>
#include <dwe/input/touch/ds/menu_band.hpp>

#include <algorithm>
#include <ranges>
#include <utility>

#include "control_visibility.hpp"
#include "touch_constants.hpp"
#include "touch_layout.hpp"

namespace dwe::input::touch {
namespace {

void sendButton(platform::GamepadButton button, bool down, std::vector<platform::Event>& out) {
  out.emplace_back(
      platform::GamepadButtonChanged{.id = TouchPadId, .button = button, .down = down});
}

} // namespace

platform::Event TouchControls::connected() {
  return platform::GamepadConnected{.id = TouchPadId,
                                    .family = platform::GamepadFamily::Touch,
                                    .name = std::string{TouchPadName}};
}

void TouchControls::layout(float windowWidth, float windowHeight) {
  const bool partial = inPanel();
  const glm::vec2 origin = partial ? glm::vec2{area_.x, area_.y} : glm::vec2{0.0F};
  const float width = partial ? area_.z : windowWidth;
  const float height = partial ? area_.w : windowHeight;
  windowWidth_ = windowWidth;
  windowHeight_ = windowHeight;
  if (width == width_ && height == height_ && area_ == laidArea_ && scale_ == laidScale_ &&
      !controls_.empty()) {
    return;
  }
  width_ = width;
  height_ = height;
  laidArea_ = area_;
  laidScale_ = scale_;
  const LayoutFrame frame{.origin = origin,
                          .width = width,
                          .height = height,
                          .unit = layoutUnit(width, height, scale_)};
  reach_ = frame.unit * ReachUnits;
  stick_.rest(stickRest(frame), frame.unit * StickUnits);
  shapes_ = layoutShapes(frame);

  std::vector<Control> placed;
  placed.reserve(shapes_.size());
  for (const ControlShape& shape : shapes_) {
    const auto old = std::ranges::find_if(controls_, [&](const Control& control) {
      return control.kind == shape.kind && control.slot == shape.slot;
    });
    const bool kept = old != controls_.end();
    placed.push_back({.kind = shape.kind,
                      .button = shape.button,
                      .position = shape.fieldCenter - shape.size * 0.5F,
                      .size = shape.size,
                      .tint = shape.tint,
                      .slot = shape.slot,
                      .pressed = kept && old->pressed,
                      .glow = kept ? old->glow : 0.0F,
                      .menuButtonHeld = kept ? old->menuButtonHeld : std::nullopt});
  }
  controls_ = std::move(placed);
  refreshPlacement();
}

void TouchControls::refreshPlacement() {
  if (controls_.empty()) {
    return;
  }
  const Placement mode = fan_.placement(careShown_, action_);
  const auto indexOf = [&](ControlKind kind) {
    return static_cast<std::size_t>(std::ranges::find(controls_, kind, &Control::kind) -
                                    controls_.begin());
  };
  const std::size_t hub = indexOf(ControlKind::Hub);
  const std::size_t bubble = indexOf(ControlKind::Bubble);
  for (std::size_t i = 0; i < controls_.size(); ++i) {
    std::size_t from = i;
    if (mode == Placement::Swapped && i == hub) {
      from = bubble;
    } else if (mode == Placement::Swapped && i == bubble) {
      from = hub;
    }
    const ControlShape& shape = shapes_[from];
    const glm::vec2 center = mode == Placement::Menu ? shape.menuCenter : shape.fieldCenter;
    controls_[i].size = shape.size;
    controls_[i].position = center - shape.size * 0.5F;
  }
}

bool TouchControls::stickShown() const {
  return stick_.stick().active || (!inPanel() && careShown_);
}

bool TouchControls::active(const Control& control) const {
  return controlVisible(control, {.careShown = careShown_,
                                  .battle = battle_,
                                  .inPanel = inPanel(),
                                  .panelMenu = panelMenu_,
                                  .fanOpen = fan_.open(),
                                  .action = action_,
                                  .menuActions = menuActions_.size()});
}

void TouchControls::setAction(TouchAction action) {
  action_ = action;
  refreshPlacement();
}

void TouchControls::setCareShown(bool shown) {
  careShown_ = shown;
  refreshPlacement();
}

void TouchControls::setMenuActions(std::vector<platform::GamepadButton> actions) {
  if (actions.size() > static_cast<std::size_t>(MaxMenuActions)) {
    actions.resize(MaxMenuActions);
  }
  menuActions_ = std::move(actions);
}

std::optional<std::size_t> TouchControls::controlAt(glm::vec2 point) const {
  std::optional<std::size_t> best;
  float bestDistance = 0.0F;
  for (std::size_t i = 0; i < controls_.size(); ++i) {
    const Control& control = controls_[i];
    if (!active(control)) {
      continue;
    }
    const glm::vec2 low = control.position - glm::vec2{reach_};
    const glm::vec2 high = control.position + control.size + glm::vec2{reach_};
    if (point.x < low.x || point.y < low.y || point.x > high.x || point.y > high.y) {
      continue;
    }
    const glm::vec2 offset = point - (control.position + control.size * 0.5F);
    const float distance = glm::dot(offset, offset);
    if (!best || distance < bestDistance) {
      best = i;
      bestDistance = distance;
    }
  }
  return best;
}

bool TouchControls::startsStick(glm::vec2 point) const {
  const bool partial = inPanel();
  const float areaBottom = area_.y + area_.w;
  const bool inArea = !partial || (point.y >= area_.y && point.y < areaBottom);
  const bool inZone = partial ? point.x < width_ * PanelStickZoneWidth &&
                                    point.y >= area_.y + (area_.w * PanelStickZoneTop)
                              : point.x < width_ * FieldStickZoneWidth;
  const bool inBand =
      !(panelMenu_ || panelHome_) || point.y >= area_.y + (area_.w * (1.0F - MenuBandFraction));
  return !menuOpen_ && inArea && inZone && inBand;
}

void TouchControls::handle(const FingerEvent& finger, std::vector<platform::Event>& out) {
  refreshPlacement();
  if (controls_.empty()) {
    return;
  }
  touched_ = true;
  if (finger.phase == FingerPhase::Up || finger.phase == FingerPhase::Cancel) {
    if (stick_.heldBy(finger.id)) {
      releaseStick(out);
    }
    fingers_.erase(finger.id);
    refreshPresses(out);
    return;
  }
  const glm::vec2 point = finger.at * glm::vec2{windowWidth_, windowHeight_};
  if (stick_.heldBy(finger.id)) {
    stick_.move(point, out);
    return;
  }
  if (const auto index = controlAt(point)) {
    fingers_[finger.id] = *index;
  } else {
    fingers_.erase(finger.id);
    if (finger.phase == FingerPhase::Down && !stick_.held() && startsStick(point)) {
      stick_.grab(finger.id, point);
      if (haptic_) {
        haptic_();
      }
    }
  }
  refreshPresses(out);
}

void TouchControls::refreshPresses(std::vector<platform::Event>& out) {
  for (std::size_t i = 0; i < controls_.size(); ++i) {
    const bool held = std::ranges::contains(fingers_ | std::views::values, i);
    setPressed(i, held, out);
  }
}

void TouchControls::setPressed(std::size_t index, bool down, std::vector<platform::Event>& out) {
  Control& control = controls_[index];
  if (control.pressed == down) {
    return;
  }
  control.pressed = down;
  if (down && haptic_) {
    haptic_();
  }
  switch (control.kind) {
  case ControlKind::MenuAction:
    pressMenuAction(control, down, out);
    return;
  case ControlKind::Hub:
    pressHub(down, out);
    return;
  case ControlKind::Back:
    pressBack(down, out);
    return;
  case ControlKind::FanItem:
    if (down) {
      fan_.close();
      commands_.emplace_back(FanCommands.at(control.slot));
    }
    return;
  case ControlKind::Bubble:
  case ControlKind::FightBag:
  case ControlKind::SelectPill:
  case ControlKind::StartPill:
    if (control.button) {
      sendButton(*control.button, down, out);
    }
    return;
  }
}

void TouchControls::pressHub(bool down, std::vector<platform::Event>& out) {
  const bool confirms = down ? fan_.pressHub(!careShown_ || inPanel()) : fan_.releaseHub();
  if (confirms) {
    sendButton(platform::GamepadButton::South, down, out);
  }
}

void TouchControls::pressBack(bool down, std::vector<platform::Event>& out) {
  const bool closesFan = down ? fan_.pressBack(careShown_) : fan_.releaseBack();
  if (!closesFan) {
    sendButton(platform::GamepadButton::East, down, out);
  }
}

void TouchControls::pressMenuAction(Control& control, bool down,
                                    std::vector<platform::Event>& out) {
  if (down && control.slot < menuActions_.size()) {
    control.menuButtonHeld = menuActions_[control.slot];
    sendButton(*control.menuButtonHeld, true, out);
  } else if (!down && control.menuButtonHeld) {
    sendButton(*control.menuButtonHeld, false, out);
    control.menuButtonHeld.reset();
  }
}

void TouchControls::releaseStick(std::vector<platform::Event>& out) {
  if (stick_.release(out)) {
    forgetLayout();
  }
}

void TouchControls::releaseAll(std::vector<platform::Event>& out) {
  fingers_.clear();
  releaseStick(out);
  for (std::size_t i = 0; i < controls_.size(); ++i) {
    setPressed(i, false, out);
  }
}

float TouchControls::opacity(std::uint64_t nowMs) {
  refreshPlacement();
  const float seconds = fade_.frame(nowMs, touched_ || holdsFinger());
  touched_ = false;
  if (!careShown_) {
    fan_.close();
  }
  for (Control& control : controls_) {
    const float target = control.pressed ? 1.0F : 0.0F;
    control.glow += (target - control.glow) * std::min(1.0F, GlowSpeed * seconds);
  }
  return opacityScale_ * fade_.opacity(nowMs);
}

} // namespace dwe::input::touch
