#include "controls/TouchPresses.hpp"

#include <TouchFanCommands.hpp>
#include <TouchPad.hpp>

#include <algorithm>
#include <ranges>

namespace dwe::input::touch {
namespace {

void sendButton(platform::GamepadButton button, bool down, std::vector<platform::Event>& out) {
  out.emplace_back(
      platform::GamepadButtonChanged{.id = TouchPadId, .button = button, .down = down});
}

void pressMenuAction(Control& control, bool down, const TouchScene& game,
                     std::vector<platform::Event>& out) {
  if (down && control.slot < game.menuActions.size()) {
    control.menuButtonHeld = game.menuActions[control.slot];
    sendButton(*control.menuButtonHeld, true, out);
  } else if (!down && control.menuButtonHeld) {
    sendButton(*control.menuButtonHeld, false, out);
    control.menuButtonHeld.reset();
  }
}

void pressBack(HubFan& fan, bool down, bool careShown, std::vector<platform::Event>& out) {
  const bool closesFan = down ? fan.pressBack(careShown) : fan.releaseBack();
  if (!closesFan) {
    sendButton(platform::GamepadButton::East, down, out);
  }
}

} // namespace

void TouchPresses::refresh(const Scene& scene, std::vector<platform::Event>& out) {
  for (std::size_t i = 0; i < scene.controls.size(); ++i) {
    const bool held = std::ranges::contains(fingers_ | std::views::values, i);
    setPressed(scene.controls[i], held, scene, out);
  }
}

void TouchPresses::buzz() const {
  if (haptic_) {
    haptic_();
  }
}

void TouchPresses::setPressed(Control& control, bool down, const Scene& scene,
                              std::vector<platform::Event>& out) {
  if (control.pressed == down) {
    return;
  }
  control.pressed = down;
  if (down) {
    buzz();
  }
  switch (control.kind) {
  case ControlKind::MenuAction:
    pressMenuAction(control, down, scene.game, out);
    return;
  case ControlKind::Hub:
    pressHub(down, scene, out);
    return;
  case ControlKind::Back:
    pressBack(fan_, down, scene.game.careShown, out);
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

void TouchPresses::pressHub(bool down, const Scene& scene, std::vector<platform::Event>& out) {
  const bool confirms =
      down ? fan_.pressHub(!scene.game.careShown || scene.inPanel) : fan_.releaseHub();
  if (confirms) {
    sendButton(platform::GamepadButton::South, down, out);
  }
}

} // namespace dwe::input::touch
