#pragma once

// The game's options while playing (docs/modules/apps/game.md, «In-game options»): the pad's
// Select opens the pause menu on its options page. The page has four tabs (Game, Graphics, Sound,
// Interface); each lists its display rows and the options of ui/common/game_options.lua that name
// it, without a row of its own in the document. Q and E (the pad's shoulders, a click) switch tabs,
// left and right change a row's value both ways, a panel under the list says what the focused row
// does and «Reset to defaults» puts a tab's options back after a question.

#include <InputKeys.hpp>
#include <PlatformEvents.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ScreenChecks.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui::optionstest {

using fixture::checkNoOverflow;
using fixture::Screen;

inline constexpr std::string_view Menu = "pause_menu";

// The rows of each tab, in order: the display rows first, then the game's options.
struct Tab {
  std::string_view id;
  std::span<const std::string_view> rows;
};
// The item icons' row (item-art) comes third in the skins that have them drawn twice (tabsIn).
inline constexpr std::array<std::string_view, 39> GameRows{"style",
                                                           "map-art",
                                                           "island-nature",
                                                           "weather-effects",
                                                           "card-shop",
                                                           "boosted-techniques",
                                                           "poop-cleanup",
                                                           "shop-job-mode",
                                                           "battle-bits",
                                                           "roaming-rare-chance",
                                                           "walk-control",
                                                           "autosave",
                                                           "minimap-items",
                                                           "evolution-requirements",
                                                           "canonical-stages",
                                                           "status-extras",
                                                           "rare-items",
                                                           "battle-speed",
                                                           "game-speed",
                                                           "auto-pause",
                                                           "enemy-hp-bars",
                                                           "gym-sessions",
                                                           "quick-battle-start",
                                                           "difficulty",
                                                           "battle-system",
                                                           "battle-start-stance",
                                                           "skip-evolution",
                                                           "fast-tallies",
                                                           "frame-tall-partner",
                                                           "walk-as-rookie",
                                                           "stream-effects",
                                                           "random-eligible-evolution",
                                                           "evolution-timer-info",
                                                           "choose-egg-after-lives-lost",
                                                           "extra-toilets",
                                                           "wild-evolution",
                                                           "coop-difficulty",
                                                           "coop-open-to-join",
                                                           "coop-roam"};
inline constexpr std::array<std::string_view, 18> GraphicsRows{
    "display-mode",    "vsync",         "graphics-preset", "auto-quality",      "render-scale",
    "frame-limit",     "smooth-motion", "hd-scenery",      "living-maps",       "camera-depth",
    "scenery-quality", "antialiasing",  "texture-filter",  "enhanced-lighting", "vivid-colors",
    "shadows",         "weather",       "seasons"};
inline constexpr std::array<std::string_view, 3> SoundRows{"music-volume", "effects-volume",
                                                           "nature-volume"};
inline constexpr std::array<std::string_view, 17> InterfaceRows{
    "ui-skin",          "controls",     "ui-scale",        "language",      "text-font",
    "translated-signs", "show-minimap", "minimap-enemies", "digital-time",  "need-bubble-style",
    "need-meters",      "danger-alert", "damage-arrows",   "favorite-food", "reduce-flashes",
    "reduced-motion",   "card-motion"};
inline const std::array<Tab, 4> Tabs{{{.id = "game", .rows = GameRows},
                                      {.id = "graphics", .rows = GraphicsRows},
                                      {.id = "sound", .rows = SoundRows},
                                      {.id = "interface", .rows = InterfaceRows}}};
// The original skin adds its font row after the original-look text's.
inline constexpr std::array<std::string_view, 18> OriginalInterfaceRows{
    "ui-skin",           "controls",         "ui-scale",     "language",        "text-font",
    "original-font",     "translated-signs", "show-minimap", "minimap-enemies", "digital-time",
    "need-bubble-style", "need-meters",      "danger-alert", "damage-arrows",   "favorite-food",
    "reduce-flashes",    "reduced-motion",   "card-motion"};
// The game's rows with the item icons' one in its place.
inline constexpr auto RenewedIconGameRows = [] {
  constexpr std::size_t Place = 2;
  std::array<std::string_view, GameRows.size() + 1> rows{};
  std::ranges::copy(GameRows, rows.begin());
  std::ranges::copy_backward(GameRows.begin() + Place, GameRows.end(), rows.end());
  rows.at(Place) = "item-art";
  return rows;
}();
inline std::array<Tab, 4> tabsIn(std::string_view skin) {
  std::array<Tab, 4> tabs = Tabs;
  if (skin == "original") {
    tabs.back().rows = OriginalInterfaceRows;
  } else {
    tabs.front().rows = RenewedIconGameRows;
  }
  return tabs;
}

// In the original look the menu's box grows in for 5 frames at 20 a second and ignores the keys
// until it is in place (ui/common/original_box.lua): wait those 0.25 s before pressing anything.
inline void openOnOptions(Screen& screen) {
  screen.ui->setSetting("pause_menu.start_page", std::string{"options"});
  screen.ui->show(Menu, true);
  screen.ui->setSetting("pause_menu.start_page", std::string{});
  screen.frames(20);
}

// As the title screen's Options entry opens it (apps/game/src/flow/title/TitleOptions.hpp): over
// the title, with no game.
inline void openAtTitle(Screen& screen) {
  screen.ui->setSetting("pause_menu.at_title", true);
  screen.ui->setSetting("pause_menu.start_page", std::string{"options"});
  screen.ui->show(Menu, true);
  screen.ui->setSetting("pause_menu.start_page", std::string{});
  screen.ui->setSetting("pause_menu.at_title", false);
  screen.frames(20);
}

inline void showTab(Screen& screen, std::string_view tab) {
  REQUIRE(screen.ui->callScript(Menu, "show_tab", std::vector<std::string>{"", std::string{tab}}));
  screen.frames(2);
}

// A row of the shown tab, by its option, confirmed (step 1) or moved left and right.
inline void adjust(Screen& screen, std::string_view id, int step) {
  REQUIRE(screen.ui->callScript(
      Menu, "adjust", std::vector<std::string>{"", std::string{id}, std::to_string(step)}));
}

inline bool sent(const std::vector<UiCommand>& commands, std::string_view name,
                 const UiValue& value) {
  return std::ranges::any_of(commands, [&](const UiCommand& command) {
    return command.name == name && command.value == value;
  });
}

inline bool sentAny(const std::vector<UiCommand>& commands, std::string_view name) {
  return std::ranges::any_of(commands,
                             [&](const UiCommand& command) { return command.name == name; });
}

// Down from the tab's first row until the row is focused.
inline void focusRow(Screen& screen, std::string_view id) {
  for (int step = 0; step < 60 && screen.ui->focusedElementId(Menu) != id; ++step) {
    screen.press(input::keys::Down);
  }
  REQUIRE(screen.ui->focusedElementId(Menu) == id);
}

// The pointer moved onto an element and clicked, as the platform reports it.
inline void click(Screen& screen, std::string_view id) {
  const auto center = screen.ui->elementCenter(Menu, id);
  REQUIRE_MESSAGE(center.has_value(), id);
  fixture::clickAt(screen, center.value_or(Ui::Point{}));
}

// The pause menu in each language under each skin the player can pick, handed to `check`.
template <class Check>
void forEachLook(std::span<const std::string_view> languages, const Check& check) {
  for (const std::string_view language : languages) {
    for (const std::string_view skin : {"original", "ribbon", "modern", "pixel", "devvago"}) {
      CAPTURE(language);
      CAPTURE(skin);
      Screen screen{Menu, language};
      screen.skin(skin);
      check(screen);
    }
  }
}

// A key pressed, then where the focus is.
inline void expectFocusAfter(Screen& screen, platform::KeyCode key, std::string_view focused) {
  screen.press(key);
  CHECK(screen.ui->focusedElementId(Menu) == focused);
}

// The row focused, then a few frames for its description to show.
inline void focusSettled(Screen& screen, std::string_view row, int frames) {
  focusRow(screen, row);
  screen.frames(frames);
}

// A box of the page, which must be there.
inline UiInspection::Rect rectOf(const UiInspection& ui, std::string_view id) {
  const auto rect = ui.elementRect(Menu, id);
  REQUIRE_MESSAGE(rect.has_value(), id);
  return rect.value_or(UiInspection::Rect{});
}

inline void pad(Screen& screen, platform::GamepadButton button) {
  screen.input.handle(platform::GamepadButtonChanged{.id = 1, .button = button, .down = true});
  screen.frames(1);
  screen.input.handle(platform::GamepadButtonChanged{.id = 1, .button = button, .down = false});
  screen.frames(1);
}

} // namespace dwe::ui::optionstest
