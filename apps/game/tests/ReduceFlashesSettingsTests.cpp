// The accessibility options' settings (docs/modules/apps/game.md, «Reduce flashes»).

#include <doctest/doctest.h>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {
namespace {

TEST_CASE(
    "reduce flashes and reduced motion are off for old settings and keep their choice through a save") {
  const auto old = parseUserSettings("hd_scenery: false\n");
  REQUIRE(old.has_value());
  CHECK_FALSE(old->ui.reduceFlashes.value_or(false));
  CHECK_FALSE(old->ui.reducedMotion.value_or(false));

  UserSettings settings;
  settings.ui.reduceFlashes = true;
  settings.ui.reducedMotion = true;
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE(read.has_value());
  CHECK(read->ui.reduceFlashes == true);
  CHECK(read->ui.reducedMotion == true);
}

} // namespace
} // namespace dwe::app
