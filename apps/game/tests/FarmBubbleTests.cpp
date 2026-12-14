#include <FieldHudView.hpp>
#include <ScreenSettings.hpp>

#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "care/field/FarmBubble.hpp"

namespace dwe::app {
namespace {

constexpr screens::WindowFraction Farmer{.x = 0.4567, .y = 0.25};

} // namespace

TEST_CASE("farm bubble: a harvest waits a day after the last Meat, or before the first talk") {
  CHECK(harvestWaits({.daysSinceMeat = 0, .talkedBefore = false}));
  CHECK_FALSE(harvestWaits({.daysSinceMeat = 0, .talkedBefore = true}));
  CHECK(harvestWaits({.daysSinceMeat = 1, .talkedBefore = true}));
  CHECK(harvestWaits({.daysSinceMeat = 4, .talkedBefore = true}));
}

TEST_CASE("farm bubble: only the city's layouts with the farm show it") {
  CHECK(isFarmMap("twna01"));
  CHECK(isFarmMap("twna13"));
  CHECK_FALSE(isFarmMap("twna14"));
  CHECK_FALSE(isFarmMap("mgen10"));
}

TEST_CASE("farm bubble: it hangs over the farmer while shown, a harvest waits and he is in view") {
  const FarmHarvest ready{.daysSinceMeat = 1, .talkedBefore = true};
  const FarmBubble bubble = farmBubbleOf(true, ready, Farmer);
  CHECK(bubble.visible);
  CHECK(bubble.x == doctest::Approx(45.7));
  CHECK(bubble.y == doctest::Approx(25.0));
  CHECK_FALSE(farmBubbleOf(false, ready, Farmer).visible);
  CHECK_FALSE(farmBubbleOf(true, {.daysSinceMeat = 0, .talkedBefore = true}, Farmer).visible);
  CHECK_FALSE(farmBubbleOf(true, ready, std::nullopt).visible);
  CHECK_FALSE(farmBubbleOf(true, ready, screens::WindowFraction{.x = 1.2, .y = 0.5}).visible);
}

TEST_CASE("farm bubble: its settings name where it hangs and the Meat's icon") {
  const FarmBubble bubble{
      .visible = true, .x = 12.3, .y = 45.6, .icon = "/item/38", .iconRect = "0 0 16 16"};
  const screens::ScreenSettings settings = settingsOf(bubble);
  CHECK(settings.size() == 5);
  for (const screens::ScreenSetting& setting : settings) {
    if (setting.name == "hud.farm.x") {
      CHECK(setting.value == ui::UiValue{12.3});
    } else if (setting.name == "hud.farm.icon") {
      CHECK(setting.value == ui::UiValue{std::string{"/item/38"}});
    }
  }
}

} // namespace dwe::app
