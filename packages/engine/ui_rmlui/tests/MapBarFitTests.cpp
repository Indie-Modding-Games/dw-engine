// The world map's bottom row stays whole inside the window with a pad, whose buttons have long
// names in some languages: the legend's button was off the right edge.

#include <PlatformEvents.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

#include "LabelFitFixture.hpp"
#include "ScreenChecks.hpp"

namespace dwe::ui::labelfit {

namespace {

using platform::GamepadFamily;

constexpr std::string_view Map = "world_map";

struct MapWindow {
  int width = 0;
  int height = 0;

  friend std::ostream& operator<<(std::ostream& stream, const MapWindow& window) {
    return stream << window.width << "x" << window.height;
  }
};

constexpr std::array MapWindows{
    MapWindow{.width = 1280, .height = 720},
    MapWindow{.width = 1024, .height = 768},
    MapWindow{.width = 1280, .height = 800},
    MapWindow{.width = 2400, .height = 1080},
};

constexpr std::array<std::optional<GamepadFamily>, 4> Pads{
    std::nullopt, GamepadFamily::Xbox, GamepadFamily::PlayStation, GamepadFamily::Nintendo};

void touchDevice(Screen& screen, std::optional<GamepadFamily> family) {
  if (!family) {
    screen.press(input::keys::F1);
    return;
  }
  const auto id = static_cast<platform::GamepadId>(10 + static_cast<int>(*family));
  screen.input.handle(platform::GamepadConnected{.id = id, .family = *family, .name = "pad"});
  for (const bool down : {true, false}) {
    screen.input.handle(platform::GamepadButtonChanged{
        .id = id, .button = platform::GamepadButton::Guide, .down = down});
    screen.frames(1);
  }
}

void checkBar(const UiInspection& ui, const MapWindow& window) {
  const Ui::Rect whole = fixture::windowOf(window.width, window.height);
  std::optional<Ui::Rect> before;
  for (const std::string_view box : {"levels", "hints", "tools"}) {
    CAPTURE(box);
    REQUIRE(ui.elementShown(Map, box));
    const auto drawn = ui.elementDrawnRect(Map, box);
    REQUIRE(drawn.has_value());
    fixture::checkInside(*drawn, whole);
    if (before) {
      CHECK(before->right <= drawn->left);
    }
    before = drawn;
  }
  for (const std::string_view key :
       {"hint-move-key", "hint-enter-key", "hint-goal-key", "hint-back-key"}) {
    if (ui.elementShown(Map, key)) {
      CAPTURE(key);
      CHECK(inside(*ui.elementDrawnRect(Map, key), *ui.elementDrawnRect(Map, "hints")));
    }
  }
  for (const std::string_view key : {"tool-zoom_out-key", "tool-zoom_in-key", "tool-home-key",
                                     "tool-filters-key", "tool-search-key"}) {
    if (ui.elementShown(Map, key)) {
      CAPTURE(key);
      CHECK(inside(*ui.elementDrawnRect(Map, key), *ui.elementDrawnRect(Map, "tools")));
    }
  }
  const auto last = ui.elementDrawnRect(Map, "tool-legend-key");
  REQUIRE(last.has_value());
  CHECK(last->right > last->left);
  CHECK(inside(*last, *ui.elementDrawnRect(Map, "tools")));
}

void checkMapBarIn(std::string_view language) {
  const auto screen = screenIn(Map, language, true);
  screen->ui->setSetting("world_map.level", std::string{"zone"});
  screen->ui->setSetting("world_map.world", true);
  for (const MapWindow& window : MapWindows) {
    screen->ui->resize(window.width, window.height);
    for (const std::string_view skin : Skins) {
      screen->skin(skin);
      for (const std::optional<GamepadFamily>& pad : Pads) {
        CAPTURE(language);
        CAPTURE(window);
        CAPTURE(skin);
        CAPTURE((pad ? static_cast<int>(*pad) : -1));
        screen->ui->show(Map, true);
        touchDevice(*screen, pad);
        screen->frames(20);
        checkBar(*screen->ui, window);
        screen->ui->hide(Map);
        screen->frames(1);
      }
    }
  }
}

struct PadKeys {
  GamepadFamily family;
  std::string_view tilt;
  std::string_view press;
  bool arrow;
  std::string_view zoomOut;
};

} // namespace

TEST_CASE("the world map's bottom row stays inside the window with any pad, in every skin") {
  for (const std::string_view language : Languages) {
    checkMapBarIn(language);
  }
}

TEST_CASE("the map's bottom row tells a stick pushed in from a stick tilted, on every pad") {
  const auto screen = screenIn(Map, "es", true);
  for (const std::string_view skin : Skins) {
    screen->skin(skin);
    for (const PadKeys& pad : {PadKeys{GamepadFamily::Xbox, "LS", "LS", true, "LT"},
                               PadKeys{GamepadFamily::PlayStation, "LS", "L3", false, "L2"},
                               PadKeys{GamepadFamily::Nintendo, "LS", "LS", true, "ZL"}}) {
      CAPTURE(skin);
      CAPTURE(static_cast<int>(pad.family));
      screen->ui->show(Map, true);
      touchDevice(*screen, pad.family);
      screen->frames(5);
      const UiInspection& ui = *screen->ui;
      CHECK(ui.elementText(Map, "hint-move-key") == pad.tilt);
      CHECK_FALSE(ui.elementHasClass(Map, "hint-move-key", "key-press"));
      CHECK(ui.elementText(Map, "tool-home-key") == pad.press);
      CHECK(ui.elementHasClass(Map, "tool-home-key", "key-press") == pad.arrow);
      CHECK(ui.elementText(Map, "tool-zoom_out-key") == pad.zoomOut);
      screen->ui->hide(Map);
      screen->frames(1);
    }
  }
}

TEST_CASE("only the modern look writes the stick's name on a flat key in the battle and the cups") {
  constexpr std::array Documents{std::string_view{"battle"}, std::string_view{"collections"}};
  for (const std::string_view document : Documents) {
    const auto screen = screenIn(document, "es", true);
    for (const std::string_view skin : Skins) {
      screen->skin(skin);
      for (const GamepadFamily family :
           {GamepadFamily::Xbox, GamepadFamily::PlayStation, GamepadFamily::Nintendo}) {
        CAPTURE(document);
        CAPTURE(skin);
        CAPTURE(static_cast<int>(family));
        screen->ui->show(document, true);
        touchDevice(*screen, family);
        screen->frames(5);
        const UiInspection& ui = *screen->ui;
        const bool flat = skin == "modern";
        CHECK(ui.elementHasClass(document, "prompt-left", "key-drawn") != flat);
        CHECK((ui.elementText(document, "prompt-left") == "LS") == flat);
        screen->ui->hide(document);
        screen->frames(1);
      }
    }
  }
}

} // namespace dwe::ui::labelfit
