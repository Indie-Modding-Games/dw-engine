#pragma once

#include <dwe/input/input_state.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/script/script_vm.hpp>

#include <expected>
#include <memory>

#include "play/session/PlaySession.hpp"
#include "player_registry.hpp"

namespace dwe::app {

// The players' input and the scripts that read it: the actions, the players (this one and the
// co-op guests), the console's script VM and the commands it queues on the game being played.
class InputShell {
public:
  // With the touch controls the prompts are theirs (or a gamepad's), never the keyboard's.
  [[nodiscard]] std::expected<void, int> open(bool touchScreen, const localization::Catalog& texts);

  [[nodiscard]] input::InputState& input() { return input_; }
  [[nodiscard]] PlayerRegistry& players() { return players_; }
  [[nodiscard]] script::ScriptVm& scripts() { return *scripts_; }
  [[nodiscard]] SessionCommands& commands() { return commands_; }
  // The partner's status for the autotest's checks, refreshed every frame of a run.
  [[nodiscard]] screens::ScreenSettings& partnerStatus() { return partnerStatus_; }
  void closeScripts() { scripts_.reset(); }

private:
  input::InputState input_{input::defaultActionMap()};
  PlayerRegistry players_;
  std::unique_ptr<script::ScriptVm> scripts_;
  SessionCommands commands_;
  screens::ScreenSettings partnerStatus_;
};

} // namespace dwe::app
