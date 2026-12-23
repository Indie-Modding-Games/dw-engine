// The battle bits option (apps/docs/modules/game/battle.md, «Battle bits»).

#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "core/settings/BattleRewardOptions.hpp"
#include "core/settings/StyleOptions.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {
namespace {

TEST_CASE("battle bits names read back as their multiplier and an unknown one is x3") {
  CHECK(battleBitsMultiplier(std::string{"x1"}) == 1);
  CHECK(battleBitsMultiplier(std::string{"x2"}) == 2);
  CHECK(battleBitsMultiplier(std::string{"x3"}) == 3);
  CHECK(battleBitsMultiplier(std::string{"x5"}) == 5);
  CHECK(battleBitsMultiplier(std::string{"x4"}) == 3);
  CHECK(battleBitsName(std::string{"lots"}) == DefaultBattleBits);
}

TEST_CASE("settings saved before the battle bits option play at x3, a chosen one round trips") {
  const auto old = parseUserSettings("hd_scenery: false\n");
  REQUIRE(old.has_value());
  CHECK_FALSE(old->rules.battleBits.has_value());
  CHECK(battleBitsMultiplier(old->rules.battleBits) == 3);
  UserSettings chosen;
  chosen.rules.battleBits = "x1";
  const auto text = formatUserSettings(chosen);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE(read.has_value());
  CHECK(battleBitsMultiplier(read->rules.battleBits) == 1);
}

TEST_CASE("what an expansion adds stays closed only while every rule is on its classic side") {
  UserSettings settings;
  CHECK_FALSE(keepsOriginalContent(settings));
  settings.rules.cardShop = false;
  settings.rules.boostedTechniques = false;
  settings.tweaks.poopCleanup = false;
  settings.rules.battleBits = "x1";
  settings.rules.roamingRareChance = "original";
  CHECK(keepsOriginalContent(settings));
  settings.rules.battleBits = "x3";
  CHECK_FALSE(keepsOriginalContent(settings));
}

} // namespace
} // namespace dwe::app
