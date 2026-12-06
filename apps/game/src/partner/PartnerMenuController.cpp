#include "partner/PartnerMenuController.hpp"

#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {

void PartnerMenuController::open(const ui::UiValue& value) {
  deps_.menu.open(value);
  changed();
}

void PartnerMenuController::toggleTechnique(const ui::UiValue& value) {
  deps_.menu.toggleTechnique(value);
  changed();
}

void PartnerMenuController::use(const ui::UiValue& value) {
  BattleBagPort& battle = deps_.battleBag.get();
  if (battle.takesBagUse()) {
    battle.useInBattle(value);
    return;
  }
  deps_.menu.use(value);
  changed();
}

void PartnerMenuController::move(const ui::UiValue& value) {
  deps_.menu.move(value);
  changed();
}

void PartnerMenuController::drop(const ui::UiValue& value) {
  deps_.menu.drop(value);
  changed();
}

void PartnerMenuController::sort(const ui::UiValue& value) {
  deps_.menu.sort(value);
  changed();
}

void PartnerMenuController::praise() {
  deps_.menu.care(false);
  changed();
}

void PartnerMenuController::scold() {
  deps_.menu.care(true);
  changed();
}

void PartnerMenuController::changed() const {
  if (deps_.changed) {
    deps_.changed();
  }
}

} // namespace dwe::app
