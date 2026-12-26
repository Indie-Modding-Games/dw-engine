// The title screen's options (apps/docs/modules/apps/game.md, «In-game options»): with no game
// running, the options page's on/off rows that only a game applies are kept in the user's settings
// and shown back, so the next game starts with them.

#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <OptionId.hpp>
#include <TempFolder.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "care/field/CareMenu.hpp"
#include "core/settings/UserConfig.hpp"
#include "danger_alert.hpp"
#include "field_hud.hpp"
#include "flow/title/TitleOptions.hpp"
#include "pause_menu_ui.hpp"
#include "player_commands.hpp"

namespace dwe::app {
namespace {

// No tab of the page shows them: the developer menu's switch, and the prices Classic Enhanced sets.
constexpr std::array Rowless{contract::OptionId::FreeExploration, contract::OptionId::FairTrades};
// Nor these, on for everyone, which only the developer menu lists (game_options.developer).
constexpr std::array DeveloperMenus{contract::OptionId::WorldMap,
                                    contract::OptionId::BulkTrades,
                                    contract::OptionId::LongNames,
                                    contract::OptionId::OptionalPartnerName,
                                    contract::OptionId::HoldToCancelEvolution,
                                    contract::OptionId::GenerousTalk,
                                    contract::OptionId::AngemonEventZone,
                                    contract::OptionId::WhamonInWater,
                                    contract::OptionId::ModelCharacters,
                                    contract::OptionId::ContinuousMusic,
                                    contract::OptionId::SaveNotice,
                                    contract::OptionId::NeedBubbleStack,
                                    contract::OptionId::ShopJobBar,
                                    contract::OptionId::NameSpacing};

bool onNoTab(contract::OptionId option) {
  return std::ranges::contains(Rowless, option) || std::ranges::contains(DeveloperMenus, option);
}

// The page's row of a setting: its name with dashes.
std::string rowOf(contract::OptionId option) {
  std::string row{contract::optionName(option)};
  std::ranges::replace(row, '_', '-');
  return row;
}

// The title's toggles and the UI's own on an option router, as the app adds them.
struct ToggleRouter {
  explicit ToggleRouter(ui::Ui& ui, std::optional<std::filesystem::path> file = std::nullopt)
      : title{ui, config}, own{ui, config} {
    config.file = std::move(file);
    REQUIRE(options.add(title));
    REQUIRE(options.add(own));
  }

  routing::RouteOutcome change(std::string_view option, ui::UiValue value) {
    return options.dispatch({.name = std::string{option}, .value = std::move(value)});
  }

  UserConfig config;
  routing::CommandRouter options{contract::OptionNames};
  TitleToggleOptions title;
  UiToggleOptions own;
};

// A title with both routed and published, saving to a settings file of its own.
struct SavingTitle {
  SavingTitle() : router{*menu.ui, file} { publishGameToggles(*menu.ui, router.config.settings); }

  test_support::TempFolder folder;
  std::filesystem::path file = folder.path() / "settings.yaml";
  test::MenuUi menu;
  ToggleRouter router;
};

} // namespace

TEST_CASE("the title publishes each game option's saved value, or its default") {
  test::MenuUi menu;
  UserSettings settings;
  publishGameToggles(*menu.ui, settings);
  for (const GameToggle& toggle : GameToggles) {
    CAPTURE(contract::optionName(toggle.option));
    CHECK(menu.ui->setting(contract::optionName(toggle.option)) == ui::UiValue{toggle.fallback});
  }
  settings.app.freeExploration = true;
  settings.hud.worldMap = false;
  publishGameToggles(*menu.ui, settings);
  CHECK(menu.ui->setting("free_exploration") == ui::UiValue{true});
  CHECK(menu.ui->setting("world_map") == ui::UiValue{false});
}

TEST_CASE("every game option's row on the title's options page changes and saves it") {
  SavingTitle title;
  title.menu.ui->setSetting(MenuAtTitleSetting, true);
  title.menu.ui->setSetting("pause_menu.start_page", std::string{"options"});
  title.menu.ui->show("pause_menu", true);
  title.menu.ui->setSetting("pause_menu.start_page", std::string{});
  title.menu.ui->setSetting(MenuAtTitleSetting, false);
  title.menu.ui->update();
  std::ignore = title.menu.ui->takeCommands();

  std::vector<contract::OptionId> changed;
  for (const std::string_view tab : {"game", "graphics", "sound", "interface"}) {
    REQUIRE(title.menu.ui->callScript("pause_menu", "show_tab",
                                      std::vector<std::string>{"", std::string{tab}}));
    title.menu.ui->update();
    for (const GameToggle& toggle : GameToggles) {
      const std::string row = rowOf(toggle.option);
      if (onNoTab(toggle.option)) {
        CHECK_FALSE(title.menu.ui->elementShown("pause_menu", row));
      }
      if (!title.menu.ui->elementShown("pause_menu", row)) {
        continue;
      }
      CAPTURE(contract::optionName(toggle.option));
      const std::string before = title.menu.ui->elementText("pause_menu", row + "-value");
      REQUIRE(title.menu.ui->callScript("pause_menu", "adjust",
                                        std::vector<std::string>{"", row, "1"}));
      for (const ui::UiCommand& command : title.menu.ui->takeCommands()) {
        CHECK(contract::optionIdOf(command.name) == toggle.option);
        CHECK(title.router.options.handlerOf(static_cast<std::size_t>(toggle.option)) ==
              TitleToggleOptions::Name);
        CHECK(title.router.options.dispatch(command) == routing::RouteOutcome::Handled);
      }
      title.menu.ui->update();
      CHECK(title.menu.ui->elementText("pause_menu", row + "-value") != before);
      changed.push_back(toggle.option);
    }
  }
  // Each one with a row is on one of the tabs, and each one is saved flipped.
  CHECK(changed.size() == GameToggles.size() - Rowless.size() - DeveloperMenus.size());
  const UserSettings saved = loadUserSettings(title.file);
  for (const GameToggle& toggle : GameToggles) {
    if (onNoTab(toggle.option)) {
      continue;
    }
    CAPTURE(contract::optionName(toggle.option));
    CHECK(settingIn(saved, toggle.saved) == std::optional<bool>{!toggle.fallback});
  }
}

TEST_CASE("the widescreen pictures are the UI's option: on until the player turns them off") {
  SavingTitle title;
  CHECK(title.menu.ui->setting(WidescreenPicturesSetting) ==
        ui::UiValue{WidescreenPicturesDefault});
  CHECK(WidescreenPicturesDefault);
  // Changed at the title and in a game alike, kept in the settings.
  CHECK(title.router.options.handlerOf(static_cast<std::size_t>(
            contract::OptionId::WidescreenPictures)) == UiToggleOptions::Name);
  CHECK(title.router.change(WidescreenPicturesSetting, false) == routing::RouteOutcome::Handled);
  CHECK(title.menu.ui->setting(WidescreenPicturesSetting) == ui::UiValue{false});
  CHECK(loadUserSettings(title.file).graphics.widescreenPictures == std::optional<bool>{false});
}

TEST_CASE("the need meters, the danger alert and the quality of life options are UI options, on "
          "until the player turns them off") {
  SavingTitle title;
  for (const std::string_view setting :
       {NeedMetersSetting, DangerAlertSetting, CareMenuSetting, std::string_view{"care_bubbles"},
        SprintSetting, std::string_view{"battle_bag_filter"}, std::string_view{"menu_vitals"},
        std::string_view{"farm_bubble"}}) {
    CAPTURE(setting);
    CHECK(title.menu.ui->setting(setting) == ui::UiValue{true});
    CHECK(title.router.change(setting, false) == routing::RouteOutcome::Handled);
    CHECK(title.menu.ui->setting(setting) == ui::UiValue{false});
  }
  const UserSettings saved = loadUserSettings(title.file);
  CHECK(saved.hud.needMeters == std::optional<bool>{false});
  CHECK(saved.hud.dangerAlert == std::optional<bool>{false});
  CHECK(saved.qol.careMenu == std::optional<bool>{false});
  CHECK(saved.qol.careBubbles == std::optional<bool>{false});
  CHECK(saved.qol.sprint == std::optional<bool>{false});
  CHECK(saved.qol.battleBagFilter == std::optional<bool>{false});
  CHECK(saved.qol.menuVitals == std::optional<bool>{false});
  CHECK(saved.qol.farmBubble == std::optional<bool>{false});
}

TEST_CASE("the options that became everyone's are on, and stay off for who had turned them off") {
  static constexpr std::array<std::string_view, 5> Options{"optional_partner_name", "generous_talk",
                                                           "shop_extras", "remember_chart_place",
                                                           "animated_icons"};
  const auto published = [](std::string_view file) {
    const auto settings = parseUserSettings(file);
    REQUIRE_MESSAGE(settings.has_value(), settings.error().message);
    test::MenuUi menu;
    publishGameToggles(*menu.ui, *settings);
    std::vector<ui::UiValue> values;
    for (const std::string_view option : Options) {
      values.push_back(menu.ui->setting(option));
    }
    return values;
  };
  const std::vector<ui::UiValue> on(Options.size(), ui::UiValue{true});
  const std::vector<ui::UiValue> off(Options.size(), ui::UiValue{false});
  CHECK(published("language: es\n") == on);
  std::string turnedOff;
  for (const std::string_view option : Options) {
    turnedOff += std::string{option} + ": false\n";
  }
  CHECK(published(turnedOff) == off);
}

TEST_CASE("the care key opens the care menu only on a running field with the option on") {
  CHECK(careMenuOpens({.canOpen = true, .enabled = true, .playing = true}));
  CHECK_FALSE(careMenuOpens({.canOpen = true, .enabled = false, .playing = true}));
  CHECK_FALSE(careMenuOpens({.canOpen = false, .enabled = true, .playing = true}));
  CHECK_FALSE(careMenuOpens({.canOpen = true, .enabled = true, .playing = false}));
}

TEST_CASE("a game option's route keeps a true or false and leaves other options alone") {
  test::MenuUi menu;
  ToggleRouter router{*menu.ui};
  CHECK(router.change("world_map", false) == routing::RouteOutcome::Handled);
  CHECK(router.config.settings.hud.worldMap == std::optional<bool>{false});
  CHECK(menu.ui->setting("world_map") == ui::UiValue{false});
  // Not a switch's value: taken, nothing changes.
  CHECK(router.change("world_map", std::string{"on"}) == routing::RouteOutcome::Handled);
  CHECK(router.config.settings.hud.worldMap == std::optional<bool>{false});
  CHECK(router.change("shadows", 3.0) == routing::RouteOutcome::Unrouted);
  CHECK(router.change(contract::commandName(contract::CommandId::Quit), true) ==
        routing::RouteOutcome::Unrouted);
}

TEST_CASE("the title keeps the minimap items for the next game, on until turned off") {
  test::MenuUi menu;
  ToggleRouter router{*menu.ui};
  publishGameToggles(*menu.ui, router.config.settings);
  CHECK(menu.ui->setting("minimap_items") == ui::UiValue{true});
  CHECK(router.change("minimap_items", false) == routing::RouteOutcome::Handled);
  CHECK(router.config.settings.hud.minimapItems == std::optional<bool>{false});
  CHECK(menu.ui->setting("minimap_items") == ui::UiValue{false});
}

} // namespace dwe::app
