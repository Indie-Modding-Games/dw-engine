#pragma once

#include <OptionId.hpp>
#include <dwe/ui/ui.hpp>

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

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

// Runs the owner's handler of the command's option in its route table; false when no route has it.
template <class Owner, class Table>
bool runRoute(Owner& owner, const Table& table, const ui::UiCommand& command) {
  using Route = typename Table::value_type;
  const std::optional<contract::OptionId> option = contract::optionIdOf(command.name);
  if (!option) {
    return false;
  }
  const auto route = std::ranges::find(table, *option, &Route::option);
  if (route == table.end()) {
    return false;
  }
  (owner.*(route->handler))(command.value);
  return true;
}

[[nodiscard]] inline const std::string* textOf(const ui::UiValue& value) {
  return std::get_if<std::string>(&value);
}

} // namespace dwe::app
