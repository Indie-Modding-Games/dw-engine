#include <TouchControls.hpp>
#include <TouchPad.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>

#include "control_visibility.hpp"
#include "touch_constants.hpp"
#include "touch_layout.hpp"

namespace dwe::input::touch {
namespace {

void placeHub(TouchLayout& layout, const HubFan& fan, const TouchScene& scene) {
  layout.place(fan.placement(scene.careShown, scene.action));
}

// The closest control shown within reach of the point.
std::optional<std::size_t> controlAt(const TouchControls& touch, glm::vec2 point) {
  const std::vector<Control>& controls = touch.frame().controls();
  const glm::vec2 reach{touch.frame().reach()};
  std::optional<std::size_t> best;
  float bestDistance = 0.0F;
  for (std::size_t i = 0; i < controls.size(); ++i) {
    const Control& control = controls[i];
    const glm::vec2 low = control.position - reach;
    const glm::vec2 high = control.position + control.size + reach;
    if (!touch.active(control) || point.x < low.x || point.y < low.y || point.x > high.x ||
        point.y > high.y) {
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

void releaseStick(VirtualStick& stick, TouchLayout& layout, std::vector<platform::Event>& out) {
  if (stick.release(out)) {
    layout.forget();
  }
}

} // namespace

void TouchControls::layout(float windowWidth, float windowHeight) {
  window_ = {windowWidth, windowHeight};
  if (const std::optional<LayoutFrame> frame = layout_.fit(windowWidth, windowHeight)) {
    stick_.rest(tweakedStickRest(stickRest(*frame),
                                 layout_.tweaks().forWindow(frame->width, frame->height),
                                 frame->unit),
                frame->unit * StickUnits);
    placeHub(layout_, presses_.fan(), scene_);
  }
}

void TouchControls::setScene(TouchScene scene) {
  if (scene.menuActions.size() > static_cast<std::size_t>(MaxMenuActions)) {
    scene.menuActions.resize(MaxMenuActions);
  }
  scene_ = std::move(scene);
  placeHub(layout_, presses_.fan(), scene_);
}

bool TouchControls::stickShown() const {
  return stick_.stick().active || (!layout_.inPanel() && scene_.careShown);
}

bool TouchControls::active(const Control& control) const {
  return controlVisible(control, {.careShown = scene_.careShown,
                                  .battle = scene_.battle,
                                  .ownButtons = scene_.ownButtons,
                                  .inPanel = layout_.inPanel(),
                                  .panelMenu = layout_.panel().menu,
                                  .fanOpen = presses_.fan().open(),
                                  .action = scene_.action,
                                  .menuActions = scene_.menuActions.size()});
}

void TouchControls::handle(const FingerEvent& finger, std::vector<platform::Event>& out) {
  placeHub(layout_, presses_.fan(), scene_);
  if (layout_.controls().empty()) {
    return;
  }
  presses_.fade().touch();
  ScreenTap& tap = presses_.tap();
  const TouchPresses::Scene scene{layout_.controls(), scene_, layout_.inPanel()};
  if (finger.phase == FingerPhase::Up || finger.phase == FingerPhase::Cancel) {
    tap.noteUse(holdsFinger());
    if (stick_.heldBy(finger.id)) {
      releaseStick(stick_, layout_, out);
    } else if (tap.heldBy(finger.id)) {
      tap.lift(finger.phase == FingerPhase::Up ? std::optional{finger.at * window_} : std::nullopt);
    }
    presses_.lift(finger.id);
    presses_.refresh(scene, out);
    return;
  }
  const glm::vec2 point = finger.at * window_;
  if (stick_.heldBy(finger.id)) {
    stick_.move(point, out);
    return;
  }
  if (tap.heldBy(finger.id)) {
    return;
  }
  if (const auto index = controlAt(*this, point)) {
    presses_.hold(finger.id, *index);
  } else {
    presses_.lift(finger.id);
    const bool down = finger.phase == FingerPhase::Down;
    if (down && tap.press(finger.id, point, scene_.screenButtons, layout_.reach())) {
      presses_.buzz();
    } else if (down && !stick_.held() && layout_.startsStick(point, scene_.menuOpen)) {
      stick_.grab(finger.id, point);
      presses_.buzz();
    }
  }
  presses_.refresh(scene, out);
}

void TouchControls::claimPointer(std::vector<platform::Event>& events) {
  presses_.tap().claim(events, holdsFinger());
}

void TouchControls::releaseAll(std::vector<platform::Event>& out) {
  presses_.liftAll();
  releaseStick(stick_, layout_, out);
  presses_.refresh({layout_.controls(), scene_, layout_.inPanel()}, out);
}

float TouchControls::opacity(std::uint64_t nowMs) {
  placeHub(layout_, presses_.fan(), scene_);
  const float seconds = presses_.fade().frame(nowMs, holdsFinger());
  if (!scene_.careShown) {
    presses_.fan().close();
  }
  for (Control& control : layout_.controls()) {
    const float target = control.pressed ? 1.0F : 0.0F;
    control.glow += (target - control.glow) * std::min(1.0F, GlowSpeed * seconds);
  }
  return layout_.opacityScale() * presses_.fade().opacity(nowMs);
}

} // namespace dwe::input::touch
