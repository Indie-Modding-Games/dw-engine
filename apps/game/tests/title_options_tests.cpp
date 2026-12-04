// The title screen's options (apps/docs/modules/apps/game.md, «In-game options»): with no game
// running, the options page's on/off rows that only a game applies are kept in the user's settings
// and shown back, so the next game starts with them.

#include <dwe/test_support/temp_folder.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "core/settings/UserSettings.hpp"
#include "danger_alert.hpp"
#include "field_hud.hpp"
#include "flow/title/TitleOptions.hpp"
#include "pause_menu_ui.hpp"

namespace dwe::app {
namespace {

// The developer menu's switch: no tab of the page shows it.
constexpr std::string_view DeveloperSwitch = "free_exploration";

// The page's row of a setting: its name with dashes.
std::string rowOf(std::string_view setting) {
  std::string row{setting};
  std::ranges::replace(row, '_', '-');
  return row;
}

} // namespace

TEST_CASE("the title publishes each game option's saved value, or its default") {
  test::MenuUi menu;
  UserSettings settings;
  publishGameToggles(*menu.ui, settings);
  for (const GameToggle& toggle : gameToggles()) {
    CAPTURE(toggle.setting);
    CHECK(menu.ui->setting(toggle.setting) == ui::UiValue{toggle.fallback});
  }
  settings.freeExploration = true;
  settings.worldMap = false;
  publishGameToggles(*menu.ui, settings);
  CHECK(menu.ui->setting("free_exploration") == ui::UiValue{true});
  CHECK(menu.ui->setting("world_map") == ui::UiValue{false});
}

TEST_CASE("every game option's row on the title's options page changes and saves it") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  UserSettings settings;
  test::MenuUi menu;
  publishGameToggles(*menu.ui, settings);
  menu.ui->setSetting(MenuAtTitleSetting, true);
  menu.ui->setSetting("pause_menu.start_page", std::string{"options"});
  menu.ui->show("pause_menu", true);
  menu.ui->setSetting("pause_menu.start_page", std::string{});
  menu.ui->setSetting(MenuAtTitleSetting, false);
  menu.ui->update();
  std::ignore = menu.ui->takeCommands();

  std::vector<std::string_view> changed;
  for (const std::string_view tab : {"game", "graphics", "sound", "interface"}) {
    REQUIRE(menu.ui->callScript("pause_menu", "show_tab",
                                std::vector<std::string>{"", std::string{tab}}));
    menu.ui->update();
    for (const GameToggle& toggle : gameToggles()) {
      const std::string row = rowOf(toggle.setting);
      if (toggle.setting == DeveloperSwitch) {
        CHECK_FALSE(menu.ui->elementShown("pause_menu", row));
      }
      if (!menu.ui->elementShown("pause_menu", row)) {
        continue;
      }
      CAPTURE(toggle.setting);
      const std::string before = menu.ui->elementText("pause_menu", row + "-value");
      REQUIRE(menu.ui->callScript("pause_menu", "adjust", std::vector<std::string>{"", row, "1"}));
      for (const ui::UiCommand& command : menu.ui->takeCommands()) {
        CHECK(command.name == toggle.setting);
        CHECK(changeGameToggle(command, *menu.ui, settings, file));
      }
      menu.ui->update();
      CHECK(menu.ui->elementText("pause_menu", row + "-value") != before);
      changed.push_back(toggle.setting);
    }
  }
  // Each one but the developer switch is on one of the tabs, and each one is saved flipped.
  CHECK(changed.size() == gameToggles().size() - 1);
  const UserSettings saved = loadUserSettings(file);
  for (const GameToggle& toggle : gameToggles()) {
    if (toggle.setting == DeveloperSwitch) {
      continue;
    }
    CAPTURE(toggle.setting);
    CHECK(saved.*toggle.saved == std::optional<bool>{!toggle.fallback});
  }
}

TEST_CASE("the widescreen pictures are the UI's option: on until the player turns them off") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  test::MenuUi menu;
  UserSettings settings;
  publishGameToggles(*menu.ui, settings);
  CHECK(menu.ui->setting(WidescreenPicturesSetting) == ui::UiValue{WidescreenPicturesDefault});
  CHECK(WidescreenPicturesDefault);
  // Changed at the title and in a game alike, kept in the settings.
  CHECK_FALSE(changeGameToggle(
      ui::UiCommand{.name = std::string{WidescreenPicturesSetting}, .value = false}, *menu.ui,
      settings, file));
  CHECK(
      changeUiToggle(ui::UiCommand{.name = std::string{WidescreenPicturesSetting}, .value = false},
                     *menu.ui, settings, file));
  CHECK(menu.ui->setting(WidescreenPicturesSetting) == ui::UiValue{false});
  CHECK(loadUserSettings(file).widescreenPictures == std::optional<bool>{false});
}

TEST_CASE(
    "the need meters and the danger alert are UI options, on until the player turns them off") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  test::MenuUi menu;
  UserSettings settings;
  publishGameToggles(*menu.ui, settings);
  for (const std::string_view setting : {NeedMetersSetting, DangerAlertSetting}) {
    CAPTURE(setting);
    CHECK(menu.ui->setting(setting) == ui::UiValue{true});
    CHECK(changeUiToggle(ui::UiCommand{.name = std::string{setting}, .value = false}, *menu.ui,
                         settings, file));
    CHECK(menu.ui->setting(setting) == ui::UiValue{false});
  }
  const UserSettings saved = loadUserSettings(file);
  CHECK(saved.needMeters == std::optional<bool>{false});
  CHECK(saved.dangerAlert == std::optional<bool>{false});
}

TEST_CASE("a game option's command keeps a true or false and leaves other commands alone") {
  test::MenuUi menu;
  UserSettings settings;
  CHECK(changeGameToggle(ui::UiCommand{.name = "world_map", .value = false}, *menu.ui, settings,
                         std::nullopt));
  CHECK(settings.worldMap == std::optional<bool>{false});
  CHECK(menu.ui->setting("world_map") == ui::UiValue{false});
  // Not a switch's value: taken, nothing changes.
  CHECK(changeGameToggle(ui::UiCommand{.name = "world_map", .value = std::string{"on"}}, *menu.ui,
                         settings, std::nullopt));
  CHECK(settings.worldMap == std::optional<bool>{false});
  CHECK_FALSE(changeGameToggle(ui::UiCommand{.name = "shadows", .value = 3.0}, *menu.ui, settings,
                               std::nullopt));
  CHECK_FALSE(changeGameToggle(ui::UiCommand{.name = "quit", .value = true}, *menu.ui, settings,
                               std::nullopt));
}

} // namespace dwe::app
