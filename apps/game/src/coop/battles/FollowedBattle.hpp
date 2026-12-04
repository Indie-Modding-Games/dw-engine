#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/coop/battle.hpp>
#include <dwe/game/coop/protocol.hpp>

#include <optional>
#include <vector>

#include "coop/battle_view/CoopBattleView.hpp"

namespace dwe::app {

// The battle a guest follows, as its field (GuestBattleScene) and its documents
// (GuestBattleDocument) show it: the host's frames as the mirror keeps them, and this player's
// picks and actions on it.
struct FollowedBattle {
  game::coop::BattleMirror mirror;
  // The fighters as the last frame with them showed them (the end's frames have none).
  std::vector<game::coop::BattleFighterState> fighters;
  // Whether this player watches the battle (it runs on this player's map), and whether that one is
  // a fixed fight (its enemies stay where it left them) or a folder battle.
  bool watching = false;
  bool fixedFight = false;
  bool folder = false;
  // This player's partner as the HUD shows it while it commands it.
  std::optional<game::battle::Fighter> partner;
  CoopThrowPick target;
  CoopThrowPurse purse;
  // The actions from the documents and the buttons, sent on the next tick.
  std::vector<game::coop::BattleAction> actions;
};

} // namespace dwe::app
