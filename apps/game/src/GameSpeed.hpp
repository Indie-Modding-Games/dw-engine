#pragma once

#include <Ui.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

#include "battle_speed.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// Game speed, an engine improvement (apps/docs/modules/apps/game.md, «Game speed»): the whole game
// runs one, two or four logic ticks for each of the clock's, as an emulator's fast-forward. Each
// tick is the original's; the sound and the play time keep the real clock. A UI setting and the
// pause menu's command with the same name.
inline constexpr std::string_view GameSpeedSetting = "game_speed";
inline constexpr std::string_view GameSpeedX1 = "x1";
inline constexpr std::string_view GameSpeedX2 = "x2";
inline constexpr std::string_view GameSpeedX4 = "x4";

enum class GameSpeed : std::uint8_t { X1 = 1, X2 = 2, X4 = 4 };

[[nodiscard]] std::optional<GameSpeed> parseGameSpeed(std::string_view name);
[[nodiscard]] std::string_view gameSpeedName(GameSpeed speed);

// What the game asks of the speed this frame.
struct GameSpeedMoment {
  // A game runs: the title, its menus and the loading stay at the original's speed.
  bool playing = false;
  // Co-op shares the world's clock with the room, so every player keeps the original's speed.
  bool sharedWorld = false;
  // The fight on screen (battle_speed.hpp): a reaction moment runs at the original's speed.
  BattleSpeedMoment battle;
};

class GameSpeedChanger {
public:
  // settingsFile is where the choice is saved; nothing for runs that must not touch the user's
  // settings (autotests). The settings must outlive the changer.
  GameSpeedChanger(UserSettings& settings, std::optional<std::filesystem::path> settingsFile);

  [[nodiscard]] GameSpeed speed() const { return speed_; }
  // Takes the value of a game_speed command; a value that is not a speed changes nothing.
  GameSpeed change(const ui::UiValue& value);
  // The logic ticks for each of the clock's, quick battles' included (at most 8).
  [[nodiscard]] int ticksPerTick(const GameSpeedMoment& moment,
                                 const BattleSpeedChanger& battle) const;

private:
  UserSettings* settings_;
  std::optional<std::filesystem::path> settingsFile_;
  GameSpeed speed_;
};

} // namespace dwe::app
