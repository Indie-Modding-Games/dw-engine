#include <InputKeys.hpp>
#include <UiMinimap.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include "OptionsMenuFixture.hpp"

namespace dwe::ui::optionstest {

TEST_CASE("left and right change a row both ways; a number stops at its ends") {
  Screen screen{"pause_menu", "es"};
  screen.skin("modern");
  openOnOptions(screen);
  showTab(screen, "graphics");
  focusRow(screen, "shadows");
  std::ignore = screen.ui->takeCommands();
  // The sun's shadows by default: right goes on to round, left back round to none.
  screen.press(input::keys::Right);
  CHECK(sent(screen.ui->takeCommands(), "shadows", UiValue{std::string{"round"}}));
  screen.press(input::keys::Left);
  CHECK(sent(screen.ui->takeCommands(), "shadows", UiValue{std::string{"off"}}));
  // A switch flips either way.
  screen.press(input::keys::Up);
  screen.press(input::keys::Left);
  CHECK(sent(screen.ui->takeCommands(), "vivid_colors", UiValue{false}));

  showTab(screen, "sound");
  screen.ui->setSetting("music_volume", 10.0);
  CHECK(screen.ui->elementHasClass(Menu, "music-volume", "kind-range"));
  CHECK(screen.ui->elementHasClass(Menu, "music-volume-more", "at-end"));
  screen.press(input::keys::Right);
  CHECK_FALSE(sentAny(screen.ui->takeCommands(), "music_volume"));
  screen.press(input::keys::Left);
  CHECK(sent(screen.ui->takeCommands(), "music_volume", UiValue{9.0}));
  // Confirming (or clicking the row) goes up and from 10 starts again from 0.
  screen.press(input::keys::Space);
  CHECK(sent(screen.ui->takeCommands(), "music_volume", UiValue{0.0}));
  // The small arrows step one way each and stop at the ends too.
  screen.ui->setSetting("music_volume", 4.0);
  screen.frames(2);
  click(screen, "music-volume-more");
  click(screen, "music-volume-less");
  std::vector<UiCommand> commands = screen.ui->takeCommands();
  CHECK(sent(commands, "music_volume", UiValue{5.0}));
  CHECK(sent(commands, "music_volume", UiValue{3.0}));
  screen.ui->setSetting("music_volume", 0.0);
  screen.frames(2);
  CHECK(screen.ui->elementHasClass(Menu, "music-volume-less", "at-end"));
  click(screen, "music-volume-less");
  CHECK_FALSE(sentAny(screen.ui->takeCommands(), "music_volume"));
}

TEST_CASE("down goes through a tab's rows, Reset, Back and the game's actions, and round") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"pause_menu", "es"};
    screen.skin(skin);
    openOnOptions(screen);
    for (const Tab& tab : tabsIn(skin)) {
      CAPTURE(tab.id);
      showTab(screen, tab.id);
      for (std::size_t row = 1; row < tab.rows.size(); ++row) {
        screen.press(input::keys::Down);
      }
      CHECK(screen.ui->focusedElementId(Menu) == tab.rows.back());
      expectFocusAfter(screen, input::keys::Down, "options-reset");
      expectFocusAfter(screen, input::keys::Down, "options-back");
      expectFocusAfter(screen, input::keys::Down, "options-save");
      // Left and right step through the game's actions, stopping at their ends.
      expectFocusAfter(screen, input::keys::Left, "options-save");
      expectFocusAfter(screen, input::keys::Right, "options-to-title");
      expectFocusAfter(screen, input::keys::Right, "options-quit");
      expectFocusAfter(screen, input::keys::Right, "options-quit");
      CHECK(screen.ui->elementText(Menu, "option-help").contains("guardar"));
      expectFocusAfter(screen, input::keys::Down, tab.rows.front());
      // And back up: Save, Back, Reset, then the tab's last row.
      expectFocusAfter(screen, input::keys::Up, "options-save");
      expectFocusAfter(screen, input::keys::Up, "options-back");
      expectFocusAfter(screen, input::keys::Up, "options-reset");
      expectFocusAfter(screen, input::keys::Up, tab.rows.back());
    }
  }
}

TEST_CASE("over the title the options page keeps its tabs and rows, without the game's actions") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"pause_menu", "es"};
    screen.skin(skin);
    openAtTitle(screen);
    REQUIRE(screen.ui->isVisible(Menu));
    CHECK(screen.ui->elementShown(Menu, "menu-tabs"));
    CHECK(screen.ui->focusedElementId(Menu) == "walk-control");
    // No game to save or leave: only quit stays, and it closes the game.
    CHECK_FALSE(screen.ui->elementShown(Menu, "options-save"));
    CHECK_FALSE(screen.ui->elementShown(Menu, "options-to-title"));
    CHECK(screen.ui->elementShown(Menu, "options-quit"));
    for (const Tab& tab : tabsIn(skin)) {
      CAPTURE(tab.id);
      showTab(screen, tab.id);
      for (const std::string_view id : tab.rows) {
        CHECK_MESSAGE(screen.ui->elementShown(Menu, id), id);
      }
      focusRow(screen, tab.rows.back());
      expectFocusAfter(screen, input::keys::Down, "options-reset");
      expectFocusAfter(screen, input::keys::Down, "options-back");
      expectFocusAfter(screen, input::keys::Down, "options-quit");
      expectFocusAfter(screen, input::keys::Left, "options-quit");
      expectFocusAfter(screen, input::keys::Right, "options-quit");
      CHECK(screen.ui->elementText(Menu, "option-help").contains("Cierra el juego"));
      expectFocusAfter(screen, input::keys::Down, tab.rows.front());
      expectFocusAfter(screen, input::keys::Up, "options-quit");
      expectFocusAfter(screen, input::keys::Up, "options-back");
    }
    std::ignore = screen.ui->takeCommands();
    click(screen, "options-quit");
    CHECK(sentAny(screen.ui->takeCommands(), "quit"));

    // Back (cancel, the Back row or the pad's B) closes the page and gives the title its menu.
    screen.press(input::keys::LeftCtrl);
    screen.frames();
    CHECK_FALSE(screen.ui->isVisible(Menu));
    CHECK(sentAny(screen.ui->takeCommands(), "title_options_back"));
    openAtTitle(screen);
    screen.input.handle(platform::GamepadConnected{
        .id = 1, .family = platform::GamepadFamily::Xbox, .name = "pad"});
    pad(screen, platform::GamepadButton::East);
    screen.frames();
    CHECK_FALSE(screen.ui->isVisible(Menu));
    CHECK(sentAny(screen.ui->takeCommands(), "title_options_back"));
    openAtTitle(screen);
    click(screen, "options-back");
    screen.frames();
    CHECK_FALSE(screen.ui->isVisible(Menu));
    CHECK(sentAny(screen.ui->takeCommands(), "title_options_back"));

    // Opened in a game afterwards, the game's actions are back and back sends nothing to the
    // title.
    openOnOptions(screen);
    CHECK(screen.ui->elementShown(Menu, "options-save"));
    CHECK(screen.ui->elementShown(Menu, "options-to-title"));
    screen.press(input::keys::LeftCtrl);
    screen.frames();
    CHECK_FALSE(sentAny(screen.ui->takeCommands(), "title_options_back"));
  }
}

} // namespace dwe::ui::optionstest
