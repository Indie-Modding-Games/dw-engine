#pragma once

#include "TestUi.hpp"

namespace dwe::app::test {

// The game pack's pause menu at 1280x720, in Spanish.
struct MenuUi : test_ui::GamePackUi {
  MenuUi() : GamePackUi({.language = "es", .extra = {}, .testsPack = false}) {
    load("pause_menu", "ui/pause_menu/document");
  }
};

} // namespace dwe::app::test
