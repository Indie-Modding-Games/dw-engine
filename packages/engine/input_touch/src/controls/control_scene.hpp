#pragma once

#include <TouchAction.hpp>

#include <cstddef>

namespace dwe::input::touch {

// What decides which controls show.
struct ControlScene {
  bool careShown;
  bool battle;
  bool ownButtons;
  bool inPanel;
  bool panelMenu;
  bool fanOpen;
  TouchAction action;
  std::size_t menuActions;
};

} // namespace dwe::input::touch
