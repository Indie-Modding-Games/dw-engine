#include <InputKeys.hpp>
#include <UiMinimap.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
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
#include "ShippedLanguages.hpp"

namespace dwe::ui::optionstest {

namespace {

// The values of a tab's toggles and lists share one column. A number's cell is as wide as its
// value, whatever column the tab before it had, so its label and its bar keep their room.
void checkValueColumn(const UiInspection& ui, const Tab& tab) {
  std::optional<float> column;
  for (const std::string_view row : tab.rows) {
    const std::string id{row};
    if (!ui.elementShown(Menu, id)) {
      continue;
    }
    CAPTURE(row);
    const Ui::Rect value = rectOf(ui, id + "-value");
    if (ui.elementHasClass(Menu, id, "kind-range")) {
      const Ui::Rect cell = rectOf(ui, id + "-cell");
      CHECK(cell.right - cell.left <= value.right - value.left + 2.0F);
      continue;
    }
    if (!ui.elementHasClass(Menu, id, "kind-toggle") &&
        !ui.elementHasClass(Menu, id, "kind-list")) {
      continue;
    }
    const float centre = (value.left + value.right) / 2.0F;
    if (!column) {
      column = centre;
    }
    CAPTURE(centre);
    CAPTURE(*column);
    CHECK(std::abs(centre - *column) <= 2.0F);
  }
}

} // namespace

TEST_CASE("the options page fits the window at 4:3, 16:9 and wider, small and large") {
  struct Size {
    int width;
    int height;
  };
  constexpr std::array<Size, 8> Sizes{{{640, 480},
                                       {800, 600},
                                       {960, 720},
                                       {1440, 1080},
                                       {1280, 720},
                                       {1920, 1080},
                                       {2560, 1080},
                                       {1280, 1024}}};
  for (const std::string_view language : {"es", "en"}) {
    for (const std::string_view skin : {"original", "modern"}) {
      for (const Size size : Sizes) {
        CAPTURE(language);
        CAPTURE(skin);
        CAPTURE(size.width);
        CAPTURE(size.height);
        Screen screen{"pause_menu", language};
        screen.skin(skin);
        screen.ui->resize(size.width, size.height);
        openAtTitle(screen);
        for (const Tab& tab : Tabs) {
          CAPTURE(tab.id);
          showTab(screen, tab.id);
          checkNoOverflow(*screen.ui);
          // The box, its tabs and the tab keys stay inside the window.
          for (const std::string_view id :
               {"panel", "menu-tabs", "tabs-previous-key", "tabs-next-key", "option-help"}) {
            CAPTURE(id);
            const auto rect = screen.ui->elementRect(Menu, id);
            REQUIRE(rect.has_value());
            fixture::checkInside(rect.value_or(Ui::Rect{}),
                                 fixture::windowOf(size.width, size.height));
          }
        }
      }
    }
  }
}

TEST_CASE("the options page fits the window at large UI scales, over the title and in a game") {
  // The tester's 16:10 window at 115 %, a 16:9 one at 130 %: both leave the page less than the
  // 720dp it is designed at.
  struct Window {
    int width;
    int height;
    float scale;
  };
  constexpr std::array<Window, 3> Windows{{{.width = 1680, .height = 1050, .scale = 1.15F},
                                           {.width = 1920, .height = 1080, .scale = 1.3F},
                                           {.width = 1280, .height = 720, .scale = 1.3F}}};
  for (const std::string_view skin : {"original", "modern"}) {
    for (const bool atTitle : {true, false}) {
      for (const Window window : Windows) {
        CAPTURE(skin);
        CAPTURE(atTitle);
        CAPTURE(window.width);
        CAPTURE(window.height);
        CAPTURE(window.scale);
        Screen screen{"pause_menu", "es"};
        screen.skin(skin);
        screen.ui->resize(window.width, window.height);
        screen.ui->setScale(window.scale);
        if (atTitle) {
          openAtTitle(screen);
        } else {
          openOnOptions(screen);
        }
        for (const Tab& tab : Tabs) {
          CAPTURE(tab.id);
          showTab(screen, tab.id);
          checkNoOverflow(*screen.ui);
          for (const std::string_view id : {"panel", "menu-tabs", "options-quick", "option-list",
                                            "option-help", "option-foot", "options-hints"}) {
            CAPTURE(id);
            const auto rect = screen.ui->elementDrawnRect(Menu, id);
            REQUIRE(rect.has_value());
            fixture::checkInside(rect.value_or(Ui::Rect{}),
                                 fixture::windowOf(window.width, window.height));
          }
        }
      }
    }
  }
}

namespace {

// The tester's report (#453): the list values sat centred between their arrows and the yes/no boxes
// further right, so the two kinds of rows did not line up.
void checkValueColumns(std::size_t part) {
  forEachLook(testlang::shippedLanguagesPart(part, 2), [](Screen& screen) {
    openOnOptions(screen);
    for (const Tab& tab : Tabs) {
      showTab(screen, tab.id);
      screen.frames(3);
      checkValueColumn(*screen.ui, tab);
    }
  });
}

} // namespace

TEST_CASE(
    "toggles and lists show their values in one column, in every skin and language (#453, part 1)") {
  checkValueColumns(0);
}

TEST_CASE(
    "toggles and lists show their values in one column, in every skin and language (#453, part 2)") {
  checkValueColumns(1);
}

} // namespace dwe::ui::optionstest
