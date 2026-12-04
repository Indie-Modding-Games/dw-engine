#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/coop_scaling.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "battle/screen/BattleScreenState.hpp"

namespace dwe::app {

// The battle document's orders (contract battle.yaml: battle_command and the rest) and the bag's
// Use in a fight. The opening takes none that start something (BTL_handleBattleIntro reads no
// buttons) but a Folder battle's stance. In a visitor's battle this player only helps: the strip's
// commands and the finisher's button do nothing.
class BattleOrders {
public:
  explicit BattleOrders(BattleScreenState& state) : state_(&state) {}

  // The strip's command by its number (1 run... 8 to 10 the moves, 11 the finisher).
  void command(const ui::UiValue& number);
  // The finisher's charge, or a cheer for another player's.
  void charge();
  // The tamer's bag (battle_tick.c: tamerTickBattle opens it with its own button): open, close,
  // and throw the item of a slot to the partner. The bag is the field's own (inventory.c:
  // addInventoryUI, the partner menu's items page).
  void openBag();
  void closeBag();
  void throwItem(const ui::UiValue& slot);
  // The bag's Use throws the item while a fight runs.
  void useBag(const ui::UiValue& slot);
  // Closes the end box.
  void close();
  // The end box's count: a point or a bit counted, and the bits all in (the sounds of
  // battle_ui.c).
  void endCount() const;
  void endCounted() const;

private:
  BattleScreenState* state_;
};

// The battle screen's settings from the game's options and the cups.
class BattleOptions {
public:
  explicit BattleOptions(BattleScreenState& state) : state_(&state) {}

  // Enemy life bars (an engine improvement, play/session/PlaySession.hpp: EnemyHpBarsSetting): a
  // bar over every enemy still standing for the whole fight, cups too. Off, the original's: a wild
  // enemy's bar a while after it is hit (Battle::hpBarShown) and none in a cup.
  void setEnemyHpBars(bool always);
  // Quick battle start (an engine improvement, play/session/PlaySession.hpp:
  // QuickBattleStartSetting): a field fight starts on its first frame, without the original's
  // opening (the anger marks, the banner and the player running back); a cup's match keeps its own.
  void setQuickStart(bool quick) { state_->hud.quickStart = quick; }
  // Other players watch or fight it: no quick battle speed-up.
  void setCoopShared(bool shared) { state_->coop.shared = shared; }
  // Another player's game runs the map's NPCs (free roam, a map the host is not on, led by
  // another guest): a battle here takes off its enemies only, the others stay theirs.
  void setNpcsMirrored(bool mirrored) { state_->coop.npcsMirrored = mirrored; }
  // A cup match's end waits while the cup shows what follows the time running out (std_main.c:
  // STD_tickBattleResultScreen runs before STD_deinitializeCombat).
  void holdMatchEnd(bool hold) { state_->victory.matchEndHeld = hold; }
  // A cup match is over and its end (the winner's pose) plays.
  [[nodiscard]] bool matchEnding() const { return state_->victory.matchEndSeconds.has_value(); }

private:
  BattleScreenState* state_;
};

// The debug commands' shortcuts through a running fight.
class BattleDebug {
public:
  explicit BattleDebug(BattleScreenState& state) : state_(&state) {}

  // The battle_win debug command: the enemies fall at once; false when no fight is running.
  bool defeatEnemies();
  // The battle_lose debug command: the partner falls at once; false when no fight is running.
  bool defeatPartner();
  bool defeatAlly(game::coop::PlayerId owner);
  // The battle_time_up debug command: a cup match's clock runs out, `side` ("win", "lose" or ""
  // for a draw) having dealt more damage; false when no fight is running.
  bool runOutClock(std::string_view side);

private:
  BattleScreenState* state_;
};

// Co-op battles (BattleScreenCoop.cpp; apps/docs/architecture/multiplayer.md, §6 decision 3): what
// the other players do in the battle this game runs.
class BattleCoopControls {
public:
  explicit BattleCoopControls(BattleScreenState& state) : state_(&state) {}

  void setCoopAllies(std::vector<BattleCoopAlly> allies) {
    state_->coop.allies = std::move(allies);
  }
  // Co-op: the player whose partner fights the next visitor's battle (PlaySession::
  // startVisitorBattle), and how the next field battle with partners of other players scales its
  // enemies (apps/docs/architecture/coop-difficulty.md; CoopBattles keeps it current: the host's
  // coop_difficulty and the players on the map who help without a partner in it).
  void setVisitorOwner(game::coop::PlayerId owner) { state_->coop.visitorOwner = owner; }
  void setCoopScaling(game::battle::CoopScaling scaling) { state_->coop.scaling = scaling; }
  // A player who left the battle (its link went, or it changed maps): withdrawCoopAlly.
  void withdrawAlly(game::coop::PlayerId owner);
  // A command of another player for its own partner (the visitor's or its ally), as its strip
  // would give it; false when the battle does not take it now.
  bool commandFromPlayer(game::coop::PlayerId owner, game::battle::Command command);
  // The same in a Folder battle: an order (protocol's battleOrderValue) or a stance.
  bool orderFromPlayer(game::coop::PlayerId owner, std::int32_t order);
  bool stanceFromPlayer(game::coop::PlayerId owner, game::battle::Stance stance);
  // Another player's press of the finisher's charge buttons: its own partner's finisher takes it
  // whole, another's as a cheer.
  void cheer(game::coop::PlayerId from);
  // An item from another player's own bag thrown at `target` when that is a partner still in the
  // battle, else at its own partner (the fighting one when it has none in the battle): this game's
  // bag lends it one and throws it, so its own count does not change. False when it is not thrown.
  bool throwLentItem(game::coop::PlayerId from, std::string_view itemId,
                     std::optional<game::battle::FighterId> target = std::nullopt);
  // The other player closes the end box.
  void closeEnd();
  // Player `owner` gives its duel up (it left the session or the map): the other side wins.
  bool concedeDuel(game::coop::PlayerId owner);
  // The allies' results once the battle finished (for the guests' games), once.
  [[nodiscard]] std::vector<game::battle::AllyResult> takeAllyResults() {
    return std::exchange(state_->coop.allyResults, {});
  }
  // A visitor's battle's result once it finished (for the visitor's own game), once.
  [[nodiscard]] std::optional<game::battle::BattleResult> takeVisitorResult() {
    return std::exchange(state_->coop.visitorResult, std::nullopt);
  }
  // The NPC slots the battle took off the map (they stay off until the map loads again), since
  // the last call.
  [[nodiscard]] std::vector<std::int32_t> takeLeftMap() {
    return std::exchange(state_->coop.leftMap, {});
  }
  // How the last battle ended, once, for the other player's screen (the story reads BattleEnded).
  [[nodiscard]] std::optional<game::battle::Outcome> takeCoopOutcome() {
    return std::exchange(state_->coop.outcome, std::nullopt);
  }
  // A friendly duel's result once, after it ended (no end box, nothing applied to the session).
  [[nodiscard]] std::optional<game::battle::BattleResult> takeDuelResult() {
    return std::exchange(state_->coop.duelResult, std::nullopt);
  }

private:
  BattleScreenState* state_;
};

// What the other players' screens read of the battle this game runs.
class BattleCoopView {
public:
  explicit BattleCoopView(const BattleScreenState& state) : state_(&state) {}

  // The running battle's partner is a visitor's (a co-op guest's, session::BattleRequest::visitor):
  // that player commands it from its own game, and this one watches and helps.
  [[nodiscard]] bool visiting() const { return state_->coop.visiting; }
  // The partner player `owner` commands in the running battle, if any.
  [[nodiscard]] std::optional<game::battle::FighterId> fighterOf(game::coop::PlayerId owner) const;
  [[nodiscard]] std::vector<game::coop::BattleThrow> coopThrows() const;
  // What the screen shows, for the other player's screen: the opening, the fight, the victory's
  // poses, the end box, or what follows it.
  [[nodiscard]] game::coop::BattlePhase coopPhase() const;
  [[nodiscard]] const std::optional<game::battle::Outcome>& coopOutcome() const {
    return state_->coop.outcome;
  }
  // A friendly duel (BattleScreenDuel.cpp; session::BattleRequest::duel): the rival's player, while
  // one runs.
  [[nodiscard]] std::optional<game::coop::PlayerId> duelRival() const {
    return state_->coop.duelRival;
  }

private:
  const BattleScreenState* state_;
};

} // namespace dwe::app
