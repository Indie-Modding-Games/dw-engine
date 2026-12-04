#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/ui/ui.hpp>

#include <string>

#include "coop/battles/FollowedBattle.hpp"

namespace dwe::app {

class PlaySession;

// What this player asks of the battle it follows (FollowedBattle::actions, sent on the next tick):
// an order for its partner, a cheer, an item of its bag thrown and the end box closed.
class GuestBattleActions {
public:
  explicit GuestBattleActions(FollowedBattle& followed) : followed_{&followed} {}

  // This tick's game, whose bag pays for the throws.
  void bind(PlaySession* play) { play_ = play; }
  // An action of `kind` with the document's value: a number (an order's command) or an item's id.
  void act(game::coop::BattleActionKind kind, const ui::UiValue& value);

private:
  [[nodiscard]] bool mayThrow(const std::string& item) const;

  FollowedBattle* followed_;
  PlaySession* play_ = nullptr;
};

} // namespace dwe::app
