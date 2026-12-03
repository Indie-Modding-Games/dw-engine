#include "battle/BattleFightCommands.hpp"

#include "battle/screen/BattleScreen.hpp"
#include "play_session.hpp"

namespace dwe::app {

bool BattleFightCommands::watching(contract::CommandId id) const {
  return watched_ != nullptr && watched_->takes(id);
}

bool BattleFightCommands::takes(contract::CommandId id) const {
  return watching(id) || flow_->playing() != nullptr;
}

void BattleFightCommands::act(contract::CommandId id, const ui::UiValue& value) {
  if (watching(id)) {
    watched_->act(id, value);
  } else if (PlaySession* play = flow_->playing(); play != nullptr) {
    static_cast<void>(play->battleScreen().handle(commandOf(id, value)));
  }
}

bool BattleFightCommands::takesBagUse() const {
  const PlaySession* play = flow_->playing();
  return watching(contract::CommandId::BagUse) ||
         (play != nullptr && play->battleScreen().fighting());
}

void BattleFightCommands::useInBattle(const ui::UiValue& value) {
  act(contract::CommandId::BagUse, value);
}

} // namespace dwe::app
