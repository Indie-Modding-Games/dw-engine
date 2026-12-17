// Game speed: the whole game at x1, x2 or x4 (apps/docs/modules/apps/game.md, «Game speed»).

#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "GameSpeed.hpp"
#include "battle_speed.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {
namespace {

constexpr GameSpeedMoment SpeedField{.playing = true, .sharedWorld = false, .battle = {}};
constexpr GameSpeedMoment Title{.playing = false, .sharedWorld = false, .battle = {}};
constexpr GameSpeedMoment Coop{.playing = true, .sharedWorld = true, .battle = {}};
constexpr GameSpeedMoment SpeedFighting{.playing = true,
                                        .battle = {.fighting = true, .reacting = false}};
constexpr GameSpeedMoment SpeedReacting{.playing = true,
                                        .battle = {.fighting = true, .reacting = true}};

} // namespace

TEST_CASE("game speed names read back and an unknown one is not a speed") {
  for (const GameSpeed speed : {GameSpeed::X1, GameSpeed::X2, GameSpeed::X4}) {
    CHECK(parseGameSpeed(gameSpeedName(speed)) == speed);
  }
  CHECK_FALSE(parseGameSpeed("x3").has_value());
}

TEST_CASE("x1 is the original's tick and a saved unknown speed is x1") {
  UserSettings settings;
  settings.tweaks.gameSpeed = "x3";
  const BattleSpeedChanger battle{settings, std::nullopt};
  const GameSpeedChanger speed{settings, std::nullopt};
  CHECK(speed.speed() == GameSpeed::X1);
  CHECK(speed.ticksPerTick(SpeedField, battle) == 1);
}

TEST_CASE("x4 runs the field four ticks a frame, never the title nor co-op") {
  UserSettings settings;
  const BattleSpeedChanger battle{settings, std::nullopt};
  GameSpeedChanger speed{settings, std::nullopt};
  speed.change(std::string{GameSpeedX4});
  CHECK(settings.tweaks.gameSpeed == std::optional<std::string>{"x4"});
  CHECK(speed.ticksPerTick(SpeedField, battle) == 4);
  CHECK(speed.ticksPerTick(Title, battle) == 1);
  CHECK(speed.ticksPerTick(Coop, battle) == 1);
}

TEST_CASE("x2 stacks with a quick battle and a reaction moment keeps the original's speed") {
  UserSettings settings;
  settings.tweaks.battleSpeed = "fast";
  settings.tweaks.gameSpeed = "x2";
  const BattleSpeedChanger battle{settings, std::nullopt};
  const GameSpeedChanger speed{settings, std::nullopt};
  CHECK(speed.ticksPerTick(SpeedFighting, battle) == 2 * FastBattleTicks);
  CHECK(speed.ticksPerTick(SpeedReacting, battle) == 1);
}

TEST_CASE("a value that is not a game speed changes nothing") {
  UserSettings settings;
  GameSpeedChanger speed{settings, std::nullopt};
  speed.change(std::string{"x8"});
  speed.change(true);
  CHECK(speed.speed() == GameSpeed::X1);
  CHECK_FALSE(settings.tweaks.gameSpeed.has_value());
}

} // namespace dwe::app
