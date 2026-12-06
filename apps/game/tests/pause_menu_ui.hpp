#pragma once

#include <FileSystem.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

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

  // Opens the pause menu on a tab of its options page, as the player does, and lays it out.
  void openOptionsTab(std::string_view tab) {
    ui->setSetting("pause_menu.start_page", std::string{"options"});
    ui->show("pause_menu", true);
    REQUIRE(
        ui->callScript("pause_menu", "show_tab", std::vector<std::string>{"", std::string{tab}}));
    ui->update();
  }
};

} // namespace dwe::app::test
