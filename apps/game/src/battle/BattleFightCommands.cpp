#include "battle/BattleFightCommands.hpp"

#include "battle/screen/BattleScreen.hpp"
#include "play/session/PlaySession.hpp"
#include "routes/RouteRun.hpp"

namespace dwe::app {

std::unique_ptr<BattleFightCommands> BattleFightCommands::create(PlayFlow& flow,
                                                                 CommandPort* watched) {
  auto play = std::make_unique<PlayBattleCommands>(flow);
  auto commands = std::make_unique<BattleFightCommands>(*play, watched);
  commands->ownedPlay_ = std::move(play);
  return commands;
}

bool BattleFightCommands::watching(contract::CommandId id) const {
  return watched_ != nullptr && watched_->takes(id);
}

bool BattleFightCommands::takes(contract::CommandId id) const {
  return watching(id) || own_->takes(id);
}

void BattleFightCommands::act(contract::CommandId id, const ui::UiValue& value) {
  if (watching(id)) {
    watched_->act(id, value);
  } else if (own_->takes(id)) {
    own_->act(id, value);
  }
}

bool BattleFightCommands::takesBagUse() const {
  return takes(contract::CommandId::BagUse);
}

void BattleFightCommands::useInBattle(const ui::UiValue& value) {
  act(contract::CommandId::BagUse, value);
}

bool PlayBattleCommands::takes(contract::CommandId id) const {
  const PlaySession* play = flow_->playing();
  if (id == contract::CommandId::BagUse) {
    return play != nullptr && play->battleScreen().fighting();
  }
  return play != nullptr;
}

void PlayBattleCommands::act(contract::CommandId id, const ui::UiValue& value) {
  if (PlaySession* play = flow_->playing(); play != nullptr) {
    BattleScreenController battle = play->battleScreen().controller();
    static_cast<void>(routeCommand(battle, id, value));
  }
}

} // namespace dwe::app
