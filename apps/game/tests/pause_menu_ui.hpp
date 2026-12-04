#pragma once

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "GamePackUi.hpp"

namespace dwe::app::test {

// The game pack's pause menu at 1280x720, in Spanish.
struct MenuUi : GamePackUi {
  MenuUi() : GamePackUi{"es"} { load("pause_menu", "ui/pause_menu/document"); }
};

} // namespace dwe::app::test
