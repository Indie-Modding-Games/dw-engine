#include "GameSpeed.hpp"

#include <CoreLog.hpp>

#include <string>
#include <utility>
#include <variant>

#include "core/ui/Messages.hpp"

namespace dwe::app {

namespace {

GameSpeed startGameSpeed(const std::optional<std::string>& saved) {
  if (!saved) {
    return GameSpeed::X1;
  }
  const auto speed = parseGameSpeed(*saved);
  if (!speed) {
    core::logWarning(messages::UnknownSavedGameSpeed, *saved);
  }
  return speed.value_or(GameSpeed::X1);
}

} // namespace

std::optional<GameSpeed> parseGameSpeed(std::string_view name) {
  if (name == GameSpeedX1) {
    return GameSpeed::X1;
  }
  if (name == GameSpeedX2) {
    return GameSpeed::X2;
  }
  if (name == GameSpeedX4) {
    return GameSpeed::X4;
  }
  return std::nullopt;
}

std::string_view gameSpeedName(GameSpeed speed) {
  switch (speed) {
  case GameSpeed::X2:
    return GameSpeedX2;
  case GameSpeed::X4:
    return GameSpeedX4;
  case GameSpeed::X1:
    break;
  }
  return GameSpeedX1;
}

GameSpeedChanger::GameSpeedChanger(UserSettings& settings,
                                   std::optional<std::filesystem::path> settingsFile)
    : settings_{&settings}, settingsFile_{std::move(settingsFile)},
      speed_{startGameSpeed(settings.tweaks.gameSpeed)} {}

GameSpeed GameSpeedChanger::change(const ui::UiValue& value) {
  const std::string* name = std::get_if<std::string>(&value);
  const auto speed = name == nullptr ? std::nullopt : parseGameSpeed(*name);
  if (!speed) {
    return speed_;
  }
  speed_ = *speed;
  settings_->tweaks.gameSpeed = std::string{gameSpeedName(speed_)};
  if (settingsFile_) {
    saveUserSettings(*settingsFile_, *settings_);
  }
  return speed_;
}

int GameSpeedChanger::ticksPerTick(const GameSpeedMoment& moment,
                                   const BattleSpeedChanger& battle) const {
  if (!moment.playing) {
    return 1;
  }
  const int battleTicks = battle.ticksPerTick(moment.battle);
  if (moment.sharedWorld || moment.battle.reacting) {
    return battleTicks;
  }
  return static_cast<int>(speed_) * battleTicks;
}

} // namespace dwe::app
