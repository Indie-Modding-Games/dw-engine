#pragma once

#include <Ui.hpp>

#include <string>

namespace dwe::ui::fixture {

// A battle the player gives orders in: two of them, the second focused.
inline void showBattle(Ui& ui, int orders = 2) {
  ui.setSetting("battle.phase", std::string{"fight"});
  ui.setSetting("battle.menu.count", static_cast<double>(orders));
  for (int index = 0; index < orders; ++index) {
    const std::string prefix = "battle.menu." + std::to_string(index) + ".";
    ui.setSetting(prefix + "command", index == 0 ? 1.0 : 3.0);
    ui.setSetting(prefix + "label", std::string{"battle.command.flee"});
    ui.setSetting(prefix + "icon", std::string{index == 0 ? "command-1" : "command-3"});
    ui.setSetting(prefix + "available", true);
    ui.setSetting(prefix + "current", index == 1);
    ui.setSetting(prefix + "mp_cost", 0.0);
  }
  ui.show("battle", true);
}

} // namespace dwe::ui::fixture
