#include "core/settings/ChibiModeChanger.hpp"

#include <string>
#include <utility>
#include <variant>

namespace dwe::app {

ChibiModeChanger::ChibiModeChanger(UserSettings& settings,
                                   std::optional<std::filesystem::path> settingsFile)
    : settings_{&settings}, settingsFile_{std::move(settingsFile)},
      mode_{startChibiMode(settings.graphics.chibiStyle)} {}

ChibiMode ChibiModeChanger::change(const ui::UiValue& value) {
  const std::string* name = std::get_if<std::string>(&value);
  const auto mode = name == nullptr ? std::nullopt : parseChibiMode(*name);
  if (!mode) {
    return mode_;
  }
  mode_ = *mode;
  settings_->graphics.chibiStyle = std::string{chibiModeName(mode_)};
  if (settingsFile_) {
    saveUserSettings(*settingsFile_, *settings_);
  }
  return mode_;
}

} // namespace dwe::app
