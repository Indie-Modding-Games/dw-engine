#pragma once

// The game pack's battle and partner menu documents in a windowless UI, as a guest's battle HUD
// shows them.

#include <dwe/input/input_state.hpp>
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "GamePackUi.hpp"
#include "battle/screen/BattleScreenCommands.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app::test::guest_battle {

using dwe::screens::BattleView;

struct BattleUi : GamePackUi {
  dwe::input::InputState input{dwe::input::defaultActionMap()};

  BattleUi() : GamePackUi{"en"} {
    for (const std::string_view name : {dwe::app::BattleDocument, dwe::app::PartnerMenuDocument}) {
      load(name, "ui/" + std::string{name} + "/document");
    }
  }

  void frames(int count) {
    for (int frame = 0; frame < count; ++frame) {
      ui->tick(input, 1.0 / 60.0);
      ui->update();
      input.endTick();
    }
  }

  // The guest's HUD as GuestBattleHud::publish shows it.
  void showHud(const BattleView& view) {
    dwe::screens::publish(*ui, dwe::screens::settingsOf(view), dwe::screens::BattleRevisionSetting);
    ui->setSetting(dwe::app::BattlePhaseSetting, std::string{dwe::app::FightPhase});
    if (!ui->isVisible(dwe::app::BattleDocument)) {
      ui->setSetting(dwe::app::BattleActiveSetting, true);
      ui->show(dwe::app::BattleDocument, true);
    }
  }
};

inline dwe::screens::ScreenSettings bagOfMeat(std::int32_t count) {
  dwe::screens::BagView bag;
  bag.slots.push_back({.empty = false,
                       .item = "meat",
                       .nameKey = "meat",
                       .descriptionKey = "meat",
                       .descriptionSpeciesKey = {},
                       .count = count,
                       .dimmed = false,
                       .usable = true,
                       .discardable = false,
                       .itemColor = 1,
                       .icon = {},
                       .iconRect = {},
                       .favorite = false});
  return dwe::screens::settingsOf(bag);
}

} // namespace dwe::app::test::guest_battle
