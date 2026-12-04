#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "battle/screen/BattleScreenCommands.hpp"
#include "battle/screen/BattleScreenController.hpp"
#include "battle/screen/BattleScreenFacets.hpp"
#include "battle/screen/BattleScreenState.hpp"

namespace dwe::app {

// Plays a battle on the battle document: starts it through the session's battle adapter, runs it on
// the game loop's ticks, passes the player's commands to it, publishes its view, and once it ends
// gives the result to the session and shows the end box until the player closes it. The rules are
// the battle's; this only shows and forwards. The parts are free steps over BattleScreenState
// (BattleScreenSteps.hpp); options(), debug(), coop() and coopView() reach the rest.
class BattleScreen {
public:
  using CoopAlly = BattleCoopAlly;
  using EnemyAnchor = BattleEnemyAnchor;

  explicit BattleScreen(BattleScreenDesc desc) { state_.desc = desc; }

  // `enemyNpcs` are the slots of the map's NPCs the enemies are, in their order: each enemy is
  // shown on its NPC (none: the enemies are not shown). A fixed fight cannot be fled
  // (FLEE_DISABLED): its enemies stay on the map after it.
  core::Result<void> start(session::BattleRequest request, std::vector<std::int32_t> enemyNpcs,
                           bool fixedFight = false);
  // The slots of the NPCs on screen that join a battle with no predefined enemies, started by
  // touching the NPC in slot `touched` (btl.c: handleBattleStart); rolls the session's random
  // numbers. The NPCs with the touched one's script id roll as any other.
  [[nodiscard]] std::vector<std::int32_t> joiningNpcs(std::int32_t touched, bool fixedFight);
  // Whether the battle, its end box, the beaten enemies' exit or the command strip going back up
  // is on screen: the field and the game clock wait meanwhile.
  [[nodiscard]] bool active() const;
  // Whether a fight runs (from its start to its end box), the time a quick battle plays at x2.
  [[nodiscard]] bool fighting() const { return state_.fight.battle.has_value(); }
  // Whether the player has to react in time: the finisher's charge (command_menu.c:
  // BTL_tickFinisherChargeup), the fallen partner's countdown (BTL_tickDeathCountdown), the bag
  // open over the fight or an item in the hand or on its way. A quick battle waits at the
  // original's speed meanwhile (battle_speed.hpp).
  [[nodiscard]] bool reacting() const;
  // The outcome of the last battle, once, after its end box is closed: what a story battle reads.
  [[nodiscard]] std::optional<game::battle::Outcome> takeOutcome();
  // The battle on screen until its end box closes, for a bug report and --trace; nothing otherwise.
  [[nodiscard]] const game::battle::Battle* battle() const {
    return state_.fight.battle ? &*state_.fight.battle : nullptr;
  }
  // The slots of the map NPCs the enemies are, in the battle's order.
  [[nodiscard]] std::span<const std::int32_t> enemyNpcs() const { return state_.fight.enemyNpcs; }
  // Whether the running battle is a fixed fight (story trigger 1: no Run).
  [[nodiscard]] bool fixedFight() const { return state_.fight.fixedFight; }
  // The opening's banner is on screen (a cup's camera pulls out meanwhile: std_main.c:
  // STD_combatSetup).
  [[nodiscard]] bool introShowing() const { return state_.opening.intro.has_value(); }

  // One logic tick of the battle and the view of it. The battle runs once its opening is over.
  void tick(double seconds);
  // Once a drawn frame: places the anger marks of the opening over the enemies, while they show,
  // and hands the opening's frame to its document.
  void showIntro(const EnemyAnchor& anchor);
  // The battle document's commands (BattleScreenController::routes). In a visitor's battle this
  // player only helps: the strip's commands and the finisher's button do nothing.
  [[nodiscard]] BattleScreenController controller() { return BattleScreenController{state_}; }
  // The original's square button (battle_tick.c: handleCommands): calls the finisher once its
  // gauge is full, whatever command the strip has.
  void pressFinisher();

  [[nodiscard]] BattleOptions options() { return BattleOptions{state_}; }
  [[nodiscard]] BattleDebug debug() { return BattleDebug{state_}; }
  [[nodiscard]] BattleCoopControls coop() { return BattleCoopControls{state_}; }
  [[nodiscard]] BattleCoopView coopView() const { return BattleCoopView{state_}; }

private:
  BattleScreenState state_;
};

} // namespace dwe::app
