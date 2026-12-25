#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "OptionsMenuFixture.hpp"

namespace dwe::ui::optionstest {

namespace {

struct StyleRow {
  std::string_view setting;
  UiValue classic;
  UiValue retail;
};

const std::vector<StyleRow>& styleRows() {
  static const std::vector<StyleRow> rows{
      {.setting = "map_art", .classic = std::string{"classic"}, .retail = std::string{"retail"}},
      {.setting = "item_art", .classic = std::string{"classic"}, .retail = std::string{"retail"}},
      {.setting = "island_nature", .classic = false, .retail = true},
      {.setting = "weather_effects", .classic = false, .retail = true},
      {.setting = "card_shop", .classic = false, .retail = true},
      {.setting = "boosted_techniques", .classic = false, .retail = true},
      {.setting = "poop_cleanup", .classic = false, .retail = true},
      {.setting = "shop_job_mode",
       .classic = std::string{"original"},
       .retail = std::string{"improved"}},
      {.setting = "battle_bits", .classic = std::string{"x1"}, .retail = std::string{"x3"}},
      {.setting = "roaming_rare_chance",
       .classic = std::string{"original"},
       .retail = std::string{"percent_10"}},
  };
  return rows;
}

void publishSide(Screen& screen, bool retail) {
  for (const StyleRow& row : styleRows()) {
    screen.ui->setSetting(row.setting, retail ? row.retail : row.classic);
  }
}

} // namespace

TEST_CASE("the style row says what its group adds up to and puts it on one side") {
  Screen screen{Menu, "es"};
  screen.skin("pixel");
  publishSide(screen, true);
  openOnOptions(screen);
  CHECK(screen.ui->focusedElementId(Menu) == "style");
  CHECK(screen.ui->elementText(Menu, "style-value") == "Retail");
  screen.ui->setSetting("weather_effects", false);
  CHECK(screen.ui->elementText(Menu, "style-value") == "A mi gusto");
  std::ignore = screen.ui->takeCommands();
  // A mix goes to the side the arrow points at: only the rows that are not there yet are asked.
  adjust(screen, "style", -1);
  const std::vector<UiCommand> commands = screen.ui->takeCommands();
  CHECK_FALSE(sentAny(commands, "weather_effects"));
  for (const StyleRow& row : styleRows()) {
    CAPTURE(row.setting);
    CHECK((row.setting == "weather_effects" || sent(commands, row.setting, row.classic)));
  }
  publishSide(screen, false);
  CHECK(screen.ui->elementText(Menu, "style-value") == "Clásico");
}

TEST_CASE("a row of the style group is there only with something to switch") {
  Screen screen{Menu, "es"};
  screen.skin("pixel");
  publishSide(screen, true);
  screen.ui->setSetting("map_art", std::string{"classic"});
  screen.ui->setSetting("options.available.map_art", false);
  screen.ui->setSetting("options.available.card_shop", false);
  openOnOptions(screen);
  CHECK_FALSE(screen.ui->elementShown(Menu, "map-art"));
  CHECK_FALSE(screen.ui->elementShown(Menu, "card-shop"));
  CHECK(screen.ui->elementShown(Menu, "item-art"));
  // What is not there does not count.
  CHECK(screen.ui->elementText(Menu, "style-value") == "Retail");
}

TEST_CASE("the skin with the original's icons has no row for them") {
  Screen screen{Menu, "es"};
  screen.skin("original");
  openOnOptions(screen);
  CHECK(screen.ui->elementShown(Menu, "map-art"));
  CHECK_FALSE(screen.ui->elementShown(Menu, "item-art"));
}

TEST_CASE("a guest sees the options that follow the host fixed, the looks its own") {
  Screen screen{Menu, "es"};
  screen.skin("pixel");
  publishSide(screen, true);
  screen.ui->setSetting("options.locked.weather_effects", true);
  screen.ui->setSetting("options.host.weather_effects", true);
  screen.ui->setSetting("weather_effects", false);
  openOnOptions(screen);
  // The fixed row does not count for the guest's own style.
  CHECK(screen.ui->elementText(Menu, "style-value") == "Retail");
  focusRow(screen, "weather-effects");
  CHECK(screen.ui->elementText(Menu, "option-tag") == "Lo decide el anfitrión");
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "weather-effects", 1);
  CHECK_FALSE(sentAny(screen.ui->takeCommands(), "weather_effects"));
  adjust(screen, "item-art", 1);
  CHECK(sent(screen.ui->takeCommands(), "item_art", UiValue{std::string{"classic"}}));
}

} // namespace dwe::ui::optionstest
