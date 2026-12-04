#pragma once

#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/platform/events.hpp>
#include <dwe/ui/navigation.hpp>

#include <RmlUi/Core/Context.h>

#include <string>
#include <vector>

#include "document/CommandQueue.hpp"
#include "document/Documents.hpp"

namespace dwe::ui {

// The menus' keyboard and gamepad navigation: each tick's steps go to the open menu, which takes
// them through its on_action handler or as RmlUi's arrow keys; without a menu open, `menu` opens
// the game's menu document. The device in use is the one the prompts show.
struct MenuNavigation {
  Navigation navigation;
  // Steps that came from elsewhere since the last tick (a right click backs out of a menu).
  std::vector<NavCommand> pendingSteps;
  std::string menuDocument;
  bool menuShut = false;
  // The stick walks the partner (the menu is touched): the directions are not the menu's.
  bool directionsFree = false;
  bool capturedThisTick = false;
  const input::InputState* input = nullptr;
  input::DeviceKind device = input::DeviceKind::KeyboardMouse;
  platform::GamepadFamily family = platform::GamepadFamily::Generic;

  void tick(const input::InputState& state, double seconds, Rml::Context& context,
            Documents& documents, CommandQueue& queue);
  void step(NavCommand command, Rml::Context& context, Documents& documents, CommandQueue& queue);
  // The player's controls, or the default ones before the first tick.
  [[nodiscard]] const input::ActionMap& actionMap() const;
};

} // namespace dwe::ui
