// Quick battles: two logic ticks a frame while a fight runs at x2 (apps/docs/modules/apps/game.md,
// «In-game options»).

#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "battle_speed.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {
namespace {

constexpr BattleSpeedMoment BattleSpeedFighting{.fighting = true, .reacting = false};
constexpr BattleSpeedMoment BattleSpeedReacting{.fighting = true, .reacting = true};
constexpr BattleSpeedMoment BattleSpeedField{.fighting = false, .reacting = false};

} // namespace

TEST_CASE("battle speed names read back and an unknown one is not a speed") {
  for (const BattleSpeed speed : {BattleSpeed::Normal, BattleSpeed::Key, BattleSpeed::Fast}) {
    CHECK(parseBattleSpeed(battleSpeedName(speed)) == speed);
  }
  CHECK_FALSE(parseBattleSpeed("turbo").has_value());
}

TEST_CASE("at the original's speed a fight runs one tick a frame and the key does nothing") {
  UserSettings settings;
  BattleSpeedChanger speed{settings, std::nullopt};
  CHECK(speed.speed() == BattleSpeed::Normal);
  CHECK(speed.ticksPerTick(BattleSpeedFighting) == 1);
  speed.press();
  CHECK_FALSE(speed.fastSwitched());
  CHECK(speed.ticksPerTick(BattleSpeedFighting) == 1);
}

TEST_CASE("fast runs a fight at two ticks a frame, never the field, and the key switches it off") {
  UserSettings settings;
  settings.tweaks.battleSpeed = "fast";
  BattleSpeedChanger speed{settings, std::nullopt};
  CHECK(speed.ticksPerTick(BattleSpeedFighting) == FastBattleTicks);
  CHECK(speed.ticksPerTick(BattleSpeedField) == 1);
  speed.press();
  CHECK(speed.ticksPerTick(BattleSpeedFighting) == 1);
  speed.press();
  CHECK(speed.ticksPerTick(BattleSpeedFighting) == FastBattleTicks);
}

TEST_CASE("with the key a fight starts at its speed and the key switches x2 on") {
  UserSettings settings;
  BattleSpeedChanger speed{settings, std::nullopt};
  speed.change(std::string{BattleSpeedKey});
  CHECK(settings.tweaks.battleSpeed == std::optional<std::string>{"key"});
  CHECK(speed.ticksPerTick(BattleSpeedFighting) == 1);
  speed.press();
  CHECK(speed.fastSwitched());
  CHECK(speed.ticksPerTick(BattleSpeedFighting) == FastBattleTicks);
}

TEST_CASE("a fight waits at the original's speed while the player has to react") {
  UserSettings settings;
  settings.tweaks.battleSpeed = "fast";
  const BattleSpeedChanger speed{settings, std::nullopt};
  CHECK(speed.ticksPerTick(BattleSpeedReacting) == 1);
}

TEST_CASE("a value that is not a battle speed changes nothing, and a saved unknown one is normal") {
  UserSettings settings;
  settings.tweaks.battleSpeed = "turbo";
  BattleSpeedChanger speed{settings, std::nullopt};
  CHECK(speed.speed() == BattleSpeed::Normal);
  speed.change(std::string{"turbo"});
  speed.change(true);
  CHECK(speed.speed() == BattleSpeed::Normal);
  CHECK(settings.tweaks.battleSpeed == std::optional<std::string>{"turbo"});
}

} // namespace dwe::app
