#include "battle/BattleController.hpp"

namespace dwe::app {

using contract::CommandId;

void BattleController::bind(BattleOrderPort* own, CommandPort* watched) {
  own_ = modules::OptionalPort<BattleOrderPort>::of(own);
  watched_ = modules::OptionalPort<CommandPort>::of(watched);
}

bool BattleController::toWatched(CommandId id, const ui::UiValue& value) {
  if (!watching(id)) {
    return false;
  }
  watched_->act(id, value);
  return true;
}

void BattleController::command(const ui::UiValue& number) {
  if (!toWatched(CommandId::BattleCommand, number)) {
    own_->command(number);
  }
}

void BattleController::charge() {
  if (!toWatched(CommandId::BattleCharge, {})) {
    own_->charge();
  }
}

void BattleController::openBag() {
  if (!toWatched(CommandId::BattleBagOpen, {})) {
    own_->openBag();
  }
}

void BattleController::closeBag() {
  if (!toWatched(CommandId::BattleBagClose, {})) {
    own_->closeBag();
  }
}

void BattleController::throwItem(const ui::UiValue& slot) {
  if (!toWatched(CommandId::BattleThrow, slot)) {
    own_->throwItem(slot);
  }
}

void BattleController::close() {
  if (!toWatched(CommandId::BattleClose, {})) {
    own_->close();
  }
}

void BattleController::endCount() {
  if (!toWatched(CommandId::BattleEndCount, {})) {
    own_->endCount();
  }
}

void BattleController::endCounted() {
  if (!toWatched(CommandId::BattleEndCounted, {})) {
    own_->endCounted();
  }
}

bool BattleController::takesBagUse() const {
  return watching(CommandId::BagUse) || own_->fighting();
}

void BattleController::useInBattle(const ui::UiValue& value) {
  if (!toWatched(CommandId::BagUse, value) && own_->fighting()) {
    own_->useBag(value);
  }
}

} // namespace dwe::app
