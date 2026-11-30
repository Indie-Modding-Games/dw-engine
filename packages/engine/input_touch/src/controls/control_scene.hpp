#pragma once

#include <dwe/input/touch/controls/touch_action.hpp>

#include <cstddef>

namespace dwe::input::touch {

// What decides which controls show.
struct ControlScene {
  bool careShown;
  bool battle;
  bool inPanel;
  bool panelMenu;
  bool fanOpen;
  TouchAction action;
  std::size_t menuActions;
};

} // namespace dwe::input::touch
