#pragma once

#include <ChibiStyle.hpp>
#include <Ui.hpp>

#include <filesystem>
#include <optional>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// Keeps the mode in the user's settings: the command's value, when it is a mode, becomes the mode
// and is saved.
class ChibiModeChanger {
public:
  // settingsFile is where the choice is saved; nothing for runs that must not touch the user's
  // settings (autotests). The settings must outlive the changer.
  ChibiModeChanger(UserSettings& settings, std::optional<std::filesystem::path> settingsFile);

  [[nodiscard]] ChibiMode mode() const { return mode_; }
  ChibiMode change(const ui::UiValue& value);

private:
  UserSettings* settings_;
  std::optional<std::filesystem::path> settingsFile_;
  ChibiMode mode_;
};

} // namespace dwe::app
