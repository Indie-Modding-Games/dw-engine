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

TEST_CASE("the options key's start page opens the pause menu on its options, and back closes it") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"pause_menu"};
    screen.skin(skin);
    openOnOptions(screen);
    CHECK(screen.ui->isVisible(Menu));
    // The box opens with its page (217f77d0): a closed box would hide the options.
    CHECK_FALSE(screen.ui->elementHasClass(Menu, "panel", "box-closed"));
    CHECK_FALSE(screen.ui->elementHasClass(Menu, "page-options", "hidden"));
    CHECK(screen.ui->elementHasClass(Menu, "page-main", "hidden"));
    // On its first tab, its first row: confirming at once changes no option.
    CHECK(screen.ui->elementHasClass(Menu, "tab-game", "selected"));
    CHECK(screen.ui->focusedElementId(Menu) == "walk-control");
    CHECK(screen.ui->elementShown(Menu, "menu-tabs"));
    std::ignore = screen.ui->takeCommands();
    for (const platform::KeyCode confirm : {input::keys::Return, input::keys::Space}) {
      screen.press(confirm);
      screen.frames();
    }
    CHECK_FALSE(sentAny(screen.ui->takeCommands(), "extra_toilets"));
    screen.press(input::keys::LeftCtrl);
    screen.frames();
    CHECK_FALSE(screen.ui->isVisible(Menu));

    // Opened as usual, it starts on its main page.
    screen.ui->show(Menu, true);
    screen.frames();
    CHECK(screen.ui->elementHasClass(Menu, "page-options", "hidden"));
    // Its tabs are hidden with the page, though they keep the box they had (the autotest asks).
    CHECK_FALSE(screen.ui->elementShown(Menu, "menu-tabs"));
    CHECK_FALSE(screen.ui->elementShown(Menu, "no-such-element"));
  }
}

TEST_CASE("Q and E do nothing on a page without tabs: the menu stays open") {
  Screen screen{"pause_menu"};
  screen.skin("modern");
  screen.ui->show(Menu, true);
  screen.frames(20);
  const std::string focused = screen.ui->focusedElementId(Menu);
  screen.press(input::keys::Q);
  screen.press(input::keys::E);
  CHECK(screen.ui->isVisible(Menu));
  CHECK(screen.ui->focusedElementId(Menu) == focused);
  CHECK(screen.ui->elementHasClass(Menu, "page-options", "hidden"));
}

TEST_CASE("each tab of the options page lists its rows, and only those, fitting the window") {
  for (const std::string_view language : {"es", "en"}) {
    for (const std::string_view skin : {"original", "modern"}) {
      CAPTURE(language);
      CAPTURE(skin);
      Screen screen{"pause_menu", language};
      screen.skin(skin);
      openOnOptions(screen);
      for (const Tab& tab : tabsIn(skin)) {
        CAPTURE(tab.id);
        showTab(screen, tab.id);
        CHECK(screen.ui->elementHasClass(Menu, "tab-" + std::string{tab.id}, "selected"));
        CHECK(screen.ui->focusedElementId(Menu) == tab.rows.front());
        for (const std::string_view id : tab.rows) {
          CAPTURE(id);
          CHECK_FALSE(screen.ui->elementHasClass(Menu, id, "hidden"));
          CHECK_FALSE(screen.ui->elementText(Menu, std::string{id} + "-label").empty());
          CHECK_FALSE(screen.ui->elementText(Menu, std::string{id} + "-value").empty());
        }
        // The rows the tab does not fill stay hidden, and the other tabs' rows are not there.
        const std::string spare = "row-" + std::to_string(tab.rows.size() + 1);
        CHECK(screen.ui->elementHasClass(Menu, spare, "hidden"));
        CHECK_FALSE(screen.ui->elementShown(Menu, spare));
        CHECK(screen.ui->elementShown(Menu, tab.rows.back()));
        for (const Tab& other : Tabs) {
          if (other.id != tab.id) {
            CHECK_FALSE(screen.ui->elementCenter(Menu, other.rows.front()).has_value());
          }
        }
        // Every row, the description and the keys fit the box at 1280x720; a tab longer than the
        // list (the game tab's twelve rows) scrolls to its last row when the focus gets there.
        checkNoOverflow(*screen.ui);
        focusRow(screen, tab.rows.back());
        const auto last = screen.ui->elementRect(Menu, tab.rows.back());
        const auto list = screen.ui->elementRect(Menu, "option-list");
        REQUIRE(last.has_value());
        REQUIRE(list.has_value());
        CHECK(last.value_or(Ui::Rect{}).top >= list.value_or(Ui::Rect{}).top - 0.5F);
        CHECK(last.value_or(Ui::Rect{}).bottom <= list.value_or(Ui::Rect{}).bottom + 0.5F);
      }
    }
  }
}

TEST_CASE("the options page shows each row's value and sends its setting") {
  Screen screen{"pause_menu", "es"};
  screen.skin("modern");
  screen.ui->setSetting("extra_toilets", false);
  screen.ui->setSetting("long_names", true);
  openOnOptions(screen);
  CHECK(screen.ui->elementText(Menu, "extra-toilets-label") == "Baños extra");
  CHECK(screen.ui->elementText(Menu, "extra-toilets-value") == "No");
  CHECK(screen.ui->elementText(Menu, "long-names-value") == "Sí");
  // A switch is a Yes/No pill, lit while on.
  CHECK(screen.ui->elementHasClass(Menu, "extra-toilets", "kind-toggle"));
  CHECK_FALSE(screen.ui->elementHasClass(Menu, "extra-toilets-value", "on"));
  CHECK(screen.ui->elementHasClass(Menu, "long-names-value", "on"));
  // A choice has its arrows.
  CHECK(screen.ui->elementHasClass(Menu, "walk-control", "kind-list"));
  showTab(screen, "graphics");
  // The chibi style has two values: by default the models from outside the original game.
  CHECK(screen.ui->elementText(Menu, "chibi-style-value") == "Externos");
  // The sharpness options start on their best: the upscaled scenery and textures, antialiasing on.
  CHECK(screen.ui->elementText(Menu, "scenery-quality-label") == "Calidad de escenarios");
  CHECK(screen.ui->elementText(Menu, "scenery-quality-value") == "Ampliada");
  CHECK(screen.ui->elementText(Menu, "antialiasing-value") == "Sí");
  CHECK(screen.ui->elementText(Menu, "texture-filter-value") == "Ampliadas");
  CHECK(screen.ui->elementHasClass(Menu, "texture-filter", "kind-list"));
  showTab(screen, "interface");
  // The language and the original-looking text, as on the title.
  CHECK(screen.ui->elementText(Menu, "language-value") == "Español");
  CHECK_FALSE(screen.ui->elementText(Menu, "text-font-value").empty());

  // A row sends its setting; the menu never changes it itself.
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "extra-toilets", 1);
  adjust(screen, "chibi-style", 1);
  adjust(screen, "text-font", 1);
  const std::vector<UiCommand> commands = screen.ui->takeCommands();
  CHECK(sent(commands, "extra_toilets", UiValue{true}));
  CHECK(sent(commands, "chibi_style", UiValue{std::string{"off"}}));
  CHECK(sent(commands, "text_font", UiValue{std::string{"original"}}));
}

TEST_CASE("Q and E, the pad's shoulders and a click switch the options' tabs, wrapping round") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"pause_menu", "es"};
    screen.skin(skin);
    openOnOptions(screen);
    screen.press(input::keys::E);
    CHECK(screen.ui->elementHasClass(Menu, "tab-graphics", "selected"));
    CHECK_FALSE(screen.ui->elementHasClass(Menu, "tab-game", "selected"));
    CHECK(screen.ui->focusedElementId(Menu) == "display-mode");
    screen.press(input::keys::E);
    expectFocusAfter(screen, input::keys::E, "ui-skin");
    screen.press(input::keys::E);
    CHECK(screen.ui->elementHasClass(Menu, "tab-game", "selected"));
    screen.press(input::keys::Q);
    CHECK(screen.ui->elementHasClass(Menu, "tab-interface", "selected"));
    // The menu stays open and no setting changes.
    CHECK(screen.ui->isVisible(Menu));
    CHECK(screen.ui->takeCommands().empty());

    screen.input.handle(platform::GamepadConnected{
        .id = 1, .family = platform::GamepadFamily::Xbox, .name = "pad"});
    pad(screen, platform::GamepadButton::RightShoulder);
    CHECK(screen.ui->elementHasClass(Menu, "tab-game", "selected"));
    pad(screen, platform::GamepadButton::LeftShoulder);
    CHECK(screen.ui->elementHasClass(Menu, "tab-interface", "selected"));

    click(screen, "tab-sound");
    CHECK(screen.ui->elementHasClass(Menu, "tab-sound", "selected"));
    CHECK(screen.ui->focusedElementId(Menu) == "music-volume");
  }
}

TEST_CASE("a list scrolled down starts the next tab and the next opening at its first row") {
  // At 115 % on a 16:10 window the list scrolls; going down to Back scrolls it to its end.
  Screen screen{"pause_menu", "es"};
  screen.skin("original");
  screen.ui->resize(1680, 1050);
  screen.ui->setScale(1.15F);
  openAtTitle(screen);
  focusRow(screen, "status-extras");
  const auto firstRowShown = [&](std::string_view first) {
    CHECK(screen.ui->focusedElementId(Menu) == first);
    const auto row = screen.ui->elementRect(Menu, first);
    const auto list = screen.ui->elementRect(Menu, "option-list");
    REQUIRE(row.has_value());
    REQUIRE(list.has_value());
    CHECK(row->top >= list->top - 0.5F);
    CHECK(row->bottom <= list->bottom + 0.5F);
  };
  showTab(screen, "graphics");
  firstRowShown("display-mode");
  focusRow(screen, "seasons");
  screen.ui->hide(Menu);
  screen.frames(2);
  openOnOptions(screen);
  firstRowShown("walk-control");
}

} // namespace dwe::ui::optionstest
