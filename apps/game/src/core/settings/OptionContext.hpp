#pragma once

#include <dwe/ui/ui.hpp>

#include <functional>
#include <string>
#include <variant>

#include "core/settings/UserConfig.hpp"
#include "flow/PlayFlow.hpp"

namespace dwe::app {

// What every options group changes: the player's settings, the UI that shows them and the game
// being played, if any.
struct OptionContext {
  UserConfig& config;
  ui::Ui& ui;
  PlayFlow& flow;

  // Saves the settings and applies them to the game being played.
  void keep(const std::function<void(PlaySession&)>& applyToGame) const {
    config.save();
    if (PlaySession* play = flow.playing()) {
      applyToGame(*play);
    }
  }
};

[[nodiscard]] inline const std::string* textOf(const ui::UiValue& value) {
  return std::get_if<std::string>(&value);
}

} // namespace dwe::app
