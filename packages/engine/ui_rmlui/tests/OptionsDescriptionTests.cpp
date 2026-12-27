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

TEST_CASE("the description panel says what the focused row does, tagged improvement or original") {
  Screen screen{"pause_menu", "es"};
  screen.skin("modern");
  screen.ui->setSetting("extra_toilets", false);
  openOnOptions(screen);
  focusRow(screen, "extra-toilets");
  CHECK(screen.ui->elementText(Menu, "option-help").contains("casetas"));
  // Off, the extra toilets play as the original.
  CHECK(screen.ui->elementText(Menu, "option-tag") == "Como el original");
  CHECK(screen.ui->elementHasClass(Menu, "option-tag", "original"));
  screen.ui->setSetting("extra_toilets", true);
  CHECK(screen.ui->elementText(Menu, "option-tag") == "Mejora");
  CHECK(screen.ui->elementHasClass(Menu, "option-tag", "improvement"));
  focusRow(screen, "walk-control");
  CHECK(screen.ui->elementText(Menu, "option-help").contains("ratón"));
  // The volumes have no counterpart in the original: always an improvement.
  showTab(screen, "sound");
  CHECK(screen.ui->elementText(Menu, "option-tag") == "Mejora");
  // The display rows change no game: no tag.
  showTab(screen, "graphics");
  CHECK(screen.ui->elementHasClass(Menu, "option-tag", "hidden"));
  CHECK_FALSE(screen.ui->elementText(Menu, "option-help").empty());
}

TEST_CASE("Reduce motion holds the card animations' row at off and says so") {
  Screen screen{"pause_menu", "en"};
  screen.ui->setSetting("card_motion", std::string{"fast"});
  openOnOptions(screen);
  showTab(screen, "interface");
  focusRow(screen, "card-motion");
  CHECK_FALSE(screen.ui->elementHasClass(Menu, "card-motion", "locked"));
  CHECK(screen.ui->elementText(Menu, "option-help").contains("Fast takes half"));
  screen.ui->setSetting("reduced_motion", true);
  CHECK(screen.ui->elementHasClass(Menu, "card-motion", "locked"));
  CHECK(screen.ui->elementText(Menu, "option-help").contains("Reduce motion is on"));
}

TEST_CASE("every row's description stays inside its panel, in every skin and both languages") {
  // The tester's report: in the original look a third line of some descriptions ran into the
  // separator and the Reset/Back row under the panel.
  constexpr std::array<std::string_view, 2> Languages{"es", "en"};
  forEachLook(Languages, [](Screen& screen) {
    openOnOptions(screen);
    for (const Tab& tab : Tabs) {
      showTab(screen, tab.id);
      for (const std::string_view row : tab.rows) {
        CAPTURE(row);
        focusSettled(screen, row, 2);
        const Ui::Rect panel = rectOf(*screen.ui, "option-info");
        const Ui::Rect text = rectOf(*screen.ui, "option-help");
        const Ui::Rect foot = rectOf(*screen.ui, "option-foot");
        CAPTURE(screen.ui->elementText(Menu, "option-help"));
        CHECK(text.bottom <= panel.bottom + 0.5F);
        CHECK(panel.bottom <= foot.top + 0.5F);
      }
    }
  });
}

namespace {

void checkFootAndHints(std::span<const std::string_view> languages) {
  forEachLook(languages, [](Screen& screen) {
    screen.ui->setSetting("options.variant", std::string{"modes.classic_name"});
    screen.ui->setSetting("options.locked.rare_items", true);
    openOnOptions(screen);
    for (const Tab& tab : Tabs) {
      showTab(screen, tab.id);
      for (const std::string_view row : tab.rows) {
        CAPTURE(row);
        focusSettled(screen, row, 4);
        const auto foot = screen.ui->elementDrawnRect(Menu, "option-foot");
        const auto hints = screen.ui->elementDrawnRect(Menu, "options-hints");
        const auto keys = screen.ui->elementDrawnRect(Menu, "options-hints-row");
        REQUIRE(foot.has_value());
        REQUIRE(hints.has_value());
        REQUIRE(keys.has_value());
        CHECK(foot->bottom <= 720.5F);
        CHECK(keys->left >= hints->left - 0.5F);
        CHECK(keys->right <= hints->right + 0.5F);
        CHECK(keys->bottom <= 720.5F);
      }
    }
  });
}

} // namespace

// Two cases of two languages each, so ctest's slices run them side by side.
TEST_CASE(
    "the options' foot and key hints stay in the window in every skin, in Spanish and German") {
  constexpr std::array<std::string_view, 2> Languages{"es", "de"};
  checkFootAndHints(Languages);
}

TEST_CASE(
    "the options' foot and key hints stay in the window in every skin, in Russian and Japanese") {
  constexpr std::array<std::string_view, 2> Languages{"ru", "ja"};
  checkFootAndHints(Languages);
}

} // namespace dwe::ui::optionstest
