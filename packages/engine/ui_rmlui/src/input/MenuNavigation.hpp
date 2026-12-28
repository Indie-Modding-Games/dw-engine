#pragma once

#include <UiHostInput.hpp>
#include <UiNavigation.hpp>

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
  // A key may be two steps (W is up and a stance): the cursor sounds once a tick.
  bool movedThisTick = false;
  // The device and the controls of the last tick: a change tells the shown documents (on_device).
  DeviceInUse device;

  void tick(const HostInput& input, double seconds, Rml::Context& context, Documents& documents,
            CommandQueue& queue);
  void step(NavCommand command, Rml::Context& context, Documents& documents, CommandQueue& queue);
  void soundMove(CommandQueue& queue);
};

} // namespace dwe::ui
