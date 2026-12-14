// The reduce flashes option's setting (apps/docs/modules/apps/game.md, «Reduce flashes»).

#include <doctest/doctest.h>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {
namespace {

TEST_CASE("reduce flashes is off for old settings and keeps its choice through a save") {
  const auto old = parseUserSettings("hd_scenery: false\n");
  REQUIRE(old.has_value());
  CHECK_FALSE(old->ui.reduceFlashes.value_or(false));

  UserSettings settings;
  settings.ui.reduceFlashes = true;
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE(read.has_value());
  CHECK(read->ui.reduceFlashes == true);
}

} // namespace
} // namespace dwe::app
