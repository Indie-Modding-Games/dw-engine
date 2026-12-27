// How the duel's cards move (card_motion; ui/card_duel/motion).

#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "core/settings/CardMotionOptions.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {
namespace {

TEST_CASE("the card animations are normal until another pace is saved") {
  CHECK(cardMotionName(std::nullopt) == "normal");
  CHECK(cardMotionName(std::string{"fast"}) == "fast");
  CHECK(cardMotionName(std::string{"off"}) == "off");
  CHECK(cardMotionName(std::string{"slow"}) == "normal");
}

TEST_CASE("the card animations' pace is kept in the settings file") {
  UserSettings chosen;
  chosen.ui.cardMotion = "off";
  const auto text = formatUserSettings(chosen);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE(read.has_value());
  CHECK(cardMotionName(read->ui.cardMotion) == "off");
}

} // namespace
} // namespace dwe::app
