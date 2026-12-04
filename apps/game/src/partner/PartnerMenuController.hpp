#pragma once

#include <CommandId.hpp>
#include <OptionalPort.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <functional>
#include <string_view>
#include <utility>

#include "battle/BattleBagPort.hpp"

namespace dwe::app {

class PartnerMenu;

// The partner menu's commands: the pause menu's entry to it, the tech page's toggles, the bag's
// use, move, drop and sort, and the care commands. A bag use belongs to the battle on screen when
// the battle's port takes it; otherwise it is a use from the field's bag.
class PartnerMenuController {
public:
  static constexpr std::string_view Name = "partner_menu";

  struct Deps {
    PartnerMenu& menu;
    const modules::OptionalPort<BattleBagPort>& battleBag;
    // What the partner or the bag changed, for the facts the game's guards read; may be empty.
    std::function<void()> changed;
  };

  explicit PartnerMenuController(Deps deps) : deps_(std::move(deps)) {}

  static constexpr auto routes() {
    using contract::CommandId;
    using C = PartnerMenuController;
    return routing::commands(
        routing::on<CommandId::OpenPartnerMenu>(&C::open),
        routing::on<CommandId::PartnerToggleTechnique>(&C::toggleTechnique),
        routing::on<CommandId::BagUse>(&C::use), routing::on<CommandId::BagMove>(&C::move),
        routing::on<CommandId::BagDrop>(&C::drop), routing::on<CommandId::BagSort>(&C::sort),
        routing::on<CommandId::PartnerPraise>(&C::praise),
        routing::on<CommandId::PartnerScold>(&C::scold));
  }

  void open(const ui::UiValue& value);
  void toggleTechnique(const ui::UiValue& value);
  void use(const ui::UiValue& value);
  void move(const ui::UiValue& value);
  void drop(const ui::UiValue& value);
  void sort(const ui::UiValue& value);
  void praise();
  void scold();

private:
  void changed() const;

  Deps deps_;
};

} // namespace dwe::app
